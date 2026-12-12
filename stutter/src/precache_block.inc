// ------------------------------------------------------------------------------------------
// Shader precache (new in 1.4)
//
// Two hitch-trace sessions showed what the remaining in-game hitches (30-170 ms, mostly when a new area,
// encounter or effect appears) are: Halo 2 creating shaders on demand the first time a material is
// drawn. The render-prep jobs on all of Halo 2's worker threads ask its shader cache (halo2+0x116130) for
// the shaders they need; the cache loads one shader at a time under a single lock (halo2+0x118CDD) -
// unpack it from the .sdc files, then create it on the device Halo 2 holds (ReShade + its add-ons +
// the driver) - and the frame can't finish until every worker has its shaders. A burst of 30-80 new
// shaders kept all workers queued behind that lock for 30-130 ms.
//
// 1.4 learns which shaders the game had to create during gameplay (H2AStutterFix_shaderlist.txt,
// kept across sessions) and creates them ahead of time while a level loads - through the same device and
// under the same lock as the game, so ReShade and its add-ons see exactly what they would have seen.
// When the game asks for one of them later, it gets the ready-made object back at once.
// ShaderPrecache=0 turns it off (nothing is learned or precached).

static uint8_t* volatile g_h2base = nullptr;          // current halo2.dll
static uint64_t g_h2size = 0;
static inline uint32_t h2rva(const void* p)
{
    uint64_t a = (uint64_t)p, b = (uint64_t)g_h2base;
    return (b && a >= b && a < b + g_h2size) ? (uint32_t)(a - b) : 0xFFFFFFFFu;
}
static bool safe_read(const void* p, void* out, size_t n)   // no fault if halo2.dll has just gone away
{
    SIZE_T got = 0;
    return p && ReadProcessMemory(GetCurrentProcess(), p, out, n, &got) && got == n;
}
static bool readable(const void* p, size_t n)
{
    MEMORY_BASIC_INFORMATION m;
    if (!p || !VirtualQuery(p, &m, sizeof(m)) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    return (const uint8_t*)p + n <= (const uint8_t*)m.BaseAddress + m.RegionSize;
}

namespace rva_sc {
    constexpr uint32_t renderer_ptr = 0x1e8d4e8;   // renderer; +0x7510 = device the game creates shaders with (halo2+0x10F84F)
    constexpr uint32_t renderer_dev = 0x7510;
    constexpr uint32_t shader_mgr   = 0x1e8d510;   // shader manager (halo2+0x11607E)
    constexpr uint32_t mgr_cache_cs = 0x646c8 + 0xac024;   // its shader-load lock (halo2+0x118CB7: cache + 0xAC024), init flag right after it
}

static void* volatile g_h2_dev = nullptr;                  // the device Halo 2 creates its shaders with
static void** g_gd_vt = nullptr;                           // its vtable (hooked once)
static void* g_gd_orig[20];
static std::atomic<uint32_t> sc_hits{0}, sc_learned_new{0};

// learned list: DXBC key -> shader type
static std::unordered_map<uint64_t, uint8_t>* g_sc_list = nullptr;
static SRWLOCK g_sc_list_lock = SRWLOCK_INIT;
static FILE* g_sc_list_f = nullptr;
static std::atomic<size_t> g_sc_list_n{0};
constexpr size_t SC_LIST_MAX = 20000;

// ready-made shaders for the current device
struct ScObj { IUnknown* obj; uint32_t size; uint8_t type; };
static std::unordered_map<uint64_t, ScObj>* g_sc_cache = nullptr;
static SRWLOCK g_sc_lock = SRWLOCK_INIT;
static void* volatile g_sc_dev = nullptr;
static std::atomic<bool> g_sc_abort{false}, g_sc_running{false};
static void* sc_started_for = nullptr;                     // device the precache last ran for (watcher thread)

static int sc_type_of_slot(int slot) { switch (slot) { case 15: return 0; case 12: return 1; case 13: return 2; case 16: return 3; case 17: return 4; case 18: return 5; } return -1; }
static int sc_slot_of_type(int t) { static const int s[6] = {15, 12, 13, 16, 17, 18}; return t >= 0 && t < 6 ? s[t] : -1; }

static void sc_load_list()
{
    g_sc_list = new std::unordered_map<uint64_t, uint8_t>();
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls\\H2AStutterFix_shaderlist.txt", g_dir);
    if (FILE* f = _wfopen(p, L"r")) {
        char line[128];
        while (fgets(line, sizeof(line), f)) {
            unsigned long long k = 0; unsigned t = 0;
            if (sscanf(line, "%llx %u", &k, &t) == 2 && t < 6 && g_sc_list->size() < SC_LIST_MAX) (*g_sc_list)[k] = (uint8_t)t;
        }
        fclose(f);
    }
    g_sc_list_n = g_sc_list->size();
}
static std::vector<std::pair<uint64_t, uint8_t>>* g_sc_pending = nullptr;   // learned, not yet written to the file
static void sc_learn(uint64_t key, int type)          // game threads (inside Halo 2's shader lock): no file I/O here
{
    AcquireSRWLockExclusive(&g_sc_list_lock);
    if (g_sc_list->size() < SC_LIST_MAX && g_sc_list->emplace(key, (uint8_t)type).second) {
        if (!g_sc_pending) g_sc_pending = new std::vector<std::pair<uint64_t, uint8_t>>();
        g_sc_pending->push_back({key, (uint8_t)type});
        sc_learned_new++; g_sc_list_n = g_sc_list->size();
    }
    ReleaseSRWLockExclusive(&g_sc_list_lock);
}
static void sc_flush_learned()                        // watcher thread
{
    std::vector<std::pair<uint64_t, uint8_t>> v;
    AcquireSRWLockExclusive(&g_sc_list_lock); if (g_sc_pending) v.swap(*g_sc_pending); ReleaseSRWLockExclusive(&g_sc_list_lock);
    if (v.empty()) return;
    if (!g_sc_list_f) {
        wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls\\H2AStutterFix_shaderlist.txt", g_dir);
        g_sc_list_f = _wfopen(p, L"a");
    }
    if (!g_sc_list_f) return;
    for (auto& e : v) fprintf(g_sc_list_f, "%016llx %d\n", (unsigned long long)e.first, e.second);
    fflush(g_sc_list_f);
}

static void ht_note_shader_game(uint64_t t0, uint64_t t1, size_t n, int slot);   // hitch tracer accounting

// Halo 2's shader creates, on the device it holds
template <int SLOT>
static HRESULT STDMETHODCALLTYPE hk_gd_sh(ID3D11Device* d, const void* bc, SIZE_T n, ID3D11ClassLinkage* l, void** out)
{
    dev_sh_t o = (dev_sh_t)g_gd_orig[SLOT];
    if ((void*)d != g_h2_dev || t_warming) return o(d, bc, n, l, out);
    uint64_t key = (bc && n >= 32 && !memcmp(bc, "DXBC", 4)) ? dxbc_key((const uint8_t*)bc) : 0;
    const int type = sc_type_of_slot(SLOT);
    if (key && !l && out && g_sc_cfg && (void*)d == g_sc_dev) {
        IUnknown* obj = nullptr;
        AcquireSRWLockShared(&g_sc_lock);
        if (g_sc_cache) {
            auto it = g_sc_cache->find(key);
            if (it != g_sc_cache->end() && it->second.size == (uint32_t)n && it->second.type == type) { obj = it->second.obj; obj->AddRef(); }
        }
        ReleaseSRWLockShared(&g_sc_lock);
        if (obj) { *out = obj; sc_hits++; return S_OK; }
    }
    uint64_t t0 = qpc();
    HRESULT hr = o(d, bc, n, l, out);
    uint64_t t1 = qpc();
    if (g_hitch_cfg) ht_note_shader_game(t0, t1, n, SLOT);
    if (key && g_sc_cfg && SUCCEEDED(hr) && in_gameplay()) {
        bool known = false;
        AcquireSRWLockShared(&g_wseen_lock); known = g_wloc && g_wloc->count(key); ReleaseSRWLockShared(&g_wseen_lock);
        if (known) sc_learn(key, type);
    }
    return hr;
}

// find the device Halo 2 creates shaders with and hook its shader-create methods (watcher thread)
static bool sc_find_device()
{
    uint8_t* b = g_h2base;
    if (!b || g_h2_dev) return g_h2_dev != nullptr;
    uint8_t* r = nullptr; void* dev = nullptr; void** vt = nullptr; void* probe[20];
    if (!safe_read(b + rva_sc::renderer_ptr, &r, 8) || !r || !safe_read(r + rva_sc::renderer_dev, &dev, 8) || !dev ||
        !safe_read(dev, &vt, 8) || !vt || !safe_read(vt, probe, sizeof(probe))) return false;
    if (vt != g_gd_vt) {
        if (g_gd_vt) { logf("shader precache: the game's device changed type - not hooked again"); g_h2_dev = dev; return true; }
        // must look like a D3D11 device: QueryInterface/AddRef/Release/CreateVertexShader/CreatePixelShader in one
        // module that is d3d11.dll itself or exports D3D11CreateDevice (ReShade)
        HMODULE vm = nullptr, m2 = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)vt[15], &vm) || !vm) return false;
        static const int chk[] = {0, 1, 2, 12, 13, 16, 17, 18};
        for (int s : chk)
            if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)vt[s], &m2) || m2 != vm) {
                // the real device's slots may already point at our own warm-up statistics hooks - that's fine
                HMODULE me = nullptr;
                GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&sc_find_device, &me);
                if (m2 != me) return false;
            }
        if (vm != GetModuleHandleW(L"d3d11.dll") && !GetProcAddress(vm, "D3D11CreateDevice")) return false;
        for (int s = 0; s < 20; s++) g_gd_orig[s] = vt[s];
        void* dummy;
        patch_vtable_slot(vt, 12, (void*)&hk_gd_sh<12>, &dummy); patch_vtable_slot(vt, 13, (void*)&hk_gd_sh<13>, &dummy);
        patch_vtable_slot(vt, 15, (void*)&hk_gd_sh<15>, &dummy); patch_vtable_slot(vt, 16, (void*)&hk_gd_sh<16>, &dummy);
        patch_vtable_slot(vt, 17, (void*)&hk_gd_sh<17>, &dummy); patch_vtable_slot(vt, 18, (void*)&hk_gd_sh<18>, &dummy);
        g_gd_vt = vt;
        char path[MAX_PATH] = "?";
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)g_gd_orig[15], &vm)) GetModuleFileNameA(vm, path, MAX_PATH);
        const char* nm = strrchr(path, '\\');
        logf("shader precache: hooked the game's shader creates (device in %s)", nm ? nm + 1 : path);
    }
    g_h2_dev = dev;
    return true;
}

static void sc_release_cache()                     // not while the precache thread runs
{
    AcquireSRWLockExclusive(&g_sc_lock);
    std::unordered_map<uint64_t, ScObj>* c = g_sc_cache; g_sc_cache = nullptr; g_sc_dev = nullptr;
    ReleaseSRWLockExclusive(&g_sc_lock);
    if (!c) return;
    for (auto& e : *c) e.second.obj->Release();
    delete c;
}

static DWORD WINAPI sc_precache_thread(void*)
{
    t_warming = true;                               // our real-device statistics hooks ignore this thread
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    uint8_t* base = g_h2base;
    void* dev = g_h2_dev;
    auto alive = [&]() { return !g_sc_abort && g_h2base == base && g_h2_dev == dev && base; };
    // the shader index (built by the warm-up pass) and the game's shader-load lock must be ready
    uint64_t t_wait = qpc();
    while (alive() && g_warm_state != 2 && qpc() - t_wait < ms2tk(180000)) Sleep(100);
    CRITICAL_SECTION* cs = nullptr;
    while (alive() && qpc() - t_wait < ms2tk(180000)) {
        uint8_t* mgr = nullptr; uint8_t inited = 0;
        if (safe_read(base + rva_sc::shader_mgr, &mgr, 8) && mgr &&
            safe_read(mgr + rva_sc::mgr_cache_cs + sizeof(CRITICAL_SECTION), &inited, 1) && inited == 1) { cs = (CRITICAL_SECTION*)(mgr + rva_sc::mgr_cache_cs); break; }
        Sleep(50);
    }
    if (!alive() || !cs || !g_wloc || !g_wchunks) {
        if (alive()) logf("shader precache: %s - skipped this level", !cs ? "the game's shader cache didn't come up" : "no shader index");
        g_sc_running = false; return 0;
    }
    // what to make: learned shaders we have the bytecode for and haven't made yet, in file order
    struct Job { uint64_t key; ShLoc loc; };
    std::vector<Job> jobs;
    {
        AcquireSRWLockShared(&g_sc_list_lock); std::vector<std::pair<uint64_t, uint8_t>> list(g_sc_list->begin(), g_sc_list->end()); ReleaseSRWLockShared(&g_sc_list_lock);
        AcquireSRWLockShared(&g_wseen_lock);
        for (auto& e : list) { auto it = g_wloc->find(e.first); if (it != g_wloc->end() && it->second.type == e.second) jobs.push_back({e.first, it->second}); }
        ReleaseSRWLockShared(&g_wseen_lock);
    }
    std::unordered_map<uint64_t, ScObj>* stale = nullptr;
    AcquireSRWLockExclusive(&g_sc_lock);
    if (g_sc_cache && g_sc_dev != dev) { stale = g_sc_cache; g_sc_cache = nullptr; }    // made for another device
    if (!g_sc_cache) g_sc_cache = new std::unordered_map<uint64_t, ScObj>();
    g_sc_dev = dev;
    size_t have = g_sc_cache->size();
    jobs.erase(std::remove_if(jobs.begin(), jobs.end(), [](const Job& j) { return g_sc_cache->count(j.key) != 0; }), jobs.end());
    ReleaseSRWLockExclusive(&g_sc_lock);
    if (stale) { for (auto& e : *stale) e.second.obj->Release(); delete stale; }
    std::sort(jobs.begin(), jobs.end(), [](const Job& a, const Job& b) { return a.loc.chunk != b.loc.chunk ? a.loc.chunk < b.loc.chunk : a.loc.off < b.loc.off; });
    if (jobs.empty()) { if (have) logf("shader precache: %zu shaders already ready", have); g_sc_running = false; return 0; }
    logf("shader precache: creating %zu learned shaders%s", jobs.size(), in_gameplay() ? " (level already running)" : " while the level loads");
    uint64_t t0 = qpc(), held = 0; uint32_t made = 0, fail = 0;
    std::vector<uint8_t> buf; uint32_t cur = 0xFFFFFFFFu;
    for (auto& j : jobs) {
        if (!alive()) break;
        if (j.loc.chunk != cur) {
            const WarmChunk& c = (*g_wchunks)[j.loc.chunk];
            buf.resize(c.usize ? c.usize : 1);
            uLongf outn = c.usize;
            cur = (uncompress(buf.data(), &outn, c.comp, c.csize) == Z_OK && outn == c.usize) ? j.loc.chunk : 0xFFFFFFFEu;
        }
        if (cur != j.loc.chunk || (uint64_t)j.loc.off + j.loc.size > buf.size()) { fail++; continue; }
        const uint8_t* v = buf.data() + j.loc.off;
        if (dxbc_key(v) != j.key) { fail++; continue; }
        IUnknown* obj = nullptr;
        dev_sh_t create = (dev_sh_t)g_gd_orig[sc_slot_of_type(j.loc.type)];
        uint64_t a = qpc();
        EnterCriticalSection(cs);                   // one at a time with the game's own shader loads, like the game does
        if (!alive()) { LeaveCriticalSection(cs); break; }
        HRESULT hr = create((ID3D11Device*)dev, v, j.loc.size, nullptr, (void**)&obj);
        LeaveCriticalSection(cs);
        held += qpc() - a;
        if (FAILED(hr) || !obj) { fail++; continue; }
        AcquireSRWLockExclusive(&g_sc_lock);
        bool ok = g_sc_cache && g_sc_dev == dev && g_sc_cache->emplace(j.key, ScObj{obj, j.loc.size, j.loc.type}).second;
        ReleaseSRWLockExclusive(&g_sc_lock);
        if (!ok) { obj->Release(); continue; }
        made++;
        if (in_gameplay()) Sleep(0);                // already playing: leave the lock free between shaders
    }
    logf("shader precache: %u shaders ready in %.1f s (%.2f ms each%s)%s", made, tk2ms(qpc() - t0) / 1000.0, made ? tk2ms(held) / made : 0.0,
         fail ? ", some failed" : "", alive() ? "" : " - stopped, the level was left");
    g_sc_running = false;
    return 0;
}

// watcher thread: a (new) halo2.dll was patched
static void sc_on_install(uint8_t* base)
{
    auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    g_h2size = nt->OptionalHeader.SizeOfImage;
    g_h2base = base;
    g_h2_dev = nullptr;
    sc_started_for = nullptr;                      // precache again for this level
}
// watcher thread: halo2.dll went away
static void sc_on_unload()
{
    g_h2base = nullptr; g_h2_dev = nullptr;
    sc_flush_learned();
    g_sc_abort = true;
    for (int i = 0; i < 200 && g_sc_running; i++) Sleep(10);
    if (!g_sc_running) sc_release_cache();          // otherwise it is cleaned up at the next level
    g_sc_abort = false;
}
// watcher thread, every 50 ms while a halo2.dll is patched
static void sc_tick()
{
    static uint64_t last = 0, last_flush = 0;
    if (qpc() - last_flush > ms2tk(1000)) { sc_flush_learned(); last_flush = qpc(); }
    void*& started_for = sc_started_for;
    if (!g_h2base || g_h2_dev || qpc() - last < ms2tk(250)) {
        if (g_h2_dev && g_sc_cfg && started_for != g_h2_dev && !g_sc_running && g_sc_list_n > 0 && g_shader_dir[0]) {
            started_for = g_h2_dev;
            if (g_sc_dev && g_sc_dev != g_h2_dev) sc_release_cache();    // different device: start over
            g_sc_running = true;
            if (HANDLE t = CreateThread(nullptr, 0, sc_precache_thread, nullptr, 0, nullptr)) CloseHandle(t); else g_sc_running = false;
        }
        return;
    }
    last = qpc();
    sc_find_device();
}
