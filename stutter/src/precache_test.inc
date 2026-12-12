// Wine self-test for the 1.4 shader precache: fake device + fake halo2 shader manager, real .sdc files.
#ifdef HT_TEST2
extern "C" __declspec(dllexport) HRESULT WINAPI D3D11CreateDevice(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**) { return E_NOTIMPL; }   // so the fake device's module passes the check

struct FakeObj { void** vt; std::atomic<long> ref; int type; uint64_t key; };
static std::atomic<long> fk_live{0}, fk_creates{0};
static HRESULT STDMETHODCALLTYPE fo_qi(FakeObj*, REFIID, void** o) { if (o) *o = nullptr; return E_NOINTERFACE; }
static ULONG STDMETHODCALLTYPE fo_addref(FakeObj* o) { return (ULONG)++o->ref; }
static ULONG STDMETHODCALLTYPE fo_release(FakeObj* o) { long r = --o->ref; if (!r) { fk_live--; delete o; } return (ULONG)r; }
static void* fo_vt[3] = {(void*)&fo_qi, (void*)&fo_addref, (void*)&fo_release};

static std::atomic<int> fk_in_create{0}, fk_overlap{0};
template <int SLOT>
static HRESULT STDMETHODCALLTYPE fd_create(void* dev, const void* bc, SIZE_T n, void* l, void** out)
{
    if (fk_in_create.fetch_add(1) != 0) fk_overlap++;          // like the game: never two creates at once (we hold its lock)
    Sleep(1);                                                    // ~1 ms per create, like ReShade + Luma + driver here
    fk_in_create--;
    if (!bc || n < 32 || !out) return E_INVALIDARG;
    FakeObj* o = new FakeObj{fo_vt, {1}, SLOT, dxbc_key((const uint8_t*)bc)};
    fk_live++; fk_creates++;
    *out = o; return S_OK;
}
static HRESULT STDMETHODCALLTYPE fd_qi(void*, REFIID, void** o) { if (o) *o = nullptr; return E_NOINTERFACE; }
static ULONG STDMETHODCALLTYPE fd_ref(void*) { return 1; }
static void* fd_vt[40];
struct FakeDev { void** vt; };

extern "C" __declspec(dllexport) int sc_selftest(const wchar_t* sdc_dir)
{
    for (int i = 0; i < 40; i++) fd_vt[i] = (void*)&fd_ref;
    fd_vt[0] = (void*)&fd_qi;
    fd_vt[12] = (void*)&fd_create<12>; fd_vt[13] = (void*)&fd_create<13>; fd_vt[15] = (void*)&fd_create<15>;
    fd_vt[16] = (void*)&fd_create<16>; fd_vt[17] = (void*)&fd_create<17>; fd_vt[18] = (void*)&fd_create<18>;
    static FakeDev dev = {fd_vt};

    // index the real .sdc files (indexing only, like a warm driver cache)
    wcscpy(g_shader_dir, sdc_dir);
    g_real_dev = (ID3D11Device*)&dev;
    g_warm_cfg_ini = 0; g_warm_create = false; g_sc_cfg = 1;
    if (!g_sc_list) sc_load_list();
    g_warm_state = 1; warm_run(); g_real_dev = nullptr;
    printf("index: %zu shaders, %zu chunks\n", g_wloc->size(), g_wchunks ? g_wchunks->size() : 0);
    if (g_wloc->size() < 1000) return 1;

    // "learn" 400 shaders (as if the game had created them while playing)
    std::vector<std::pair<uint64_t, ShLoc>> all(g_wloc->begin(), g_wloc->end());
    std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.first < b.first; });
    for (size_t i = 0; i < all.size() && i < 4000; i += 10) sc_learn(all[i].first, all[i].second.type);
    sc_flush_learned();
    printf("learned list: %zu\n", g_sc_list_n.load());

    // fake halo2: renderer -> device, shader manager -> its load lock (initialised + flag)
    const size_t size = 0x2000000;
    uint8_t* b = (uint8_t*)VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    uint8_t* renderer = (uint8_t*)calloc(1, 0x8000); *(void**)(renderer + rva_sc::renderer_dev) = &dev;
    uint8_t* mgr = (uint8_t*)calloc(1, rva_sc::mgr_cache_cs + 0x100);
    InitializeCriticalSection((CRITICAL_SECTION*)(mgr + rva_sc::mgr_cache_cs)); mgr[rva_sc::mgr_cache_cs + sizeof(CRITICAL_SECTION)] = 1;
    *(void**)(b + rva_sc::renderer_ptr) = renderer; *(void**)(b + rva_sc::shader_mgr) = mgr;
    g_h2size = size; g_h2base = b; g_h2_dev = nullptr; sc_started_for = nullptr;
    g_last_game_frame = 0;                                       // loading, not playing

    // a "game worker" that keeps creating shaders through the hooked device while the precache runs
    static volatile bool stop = false;
    static std::vector<std::pair<uint64_t, ShLoc>>* pall = &all;
    auto worker = [](void*) -> DWORD {
        std::vector<uint8_t> buf; uint32_t cur = ~0u; size_t i = 5; long made = 0;
        while (!stop) {
            auto& e = (*pall)[i % pall->size()]; i += 37;
            const WarmChunk& c = (*g_wchunks)[e.second.chunk];
            if (e.second.chunk != cur) { buf.resize(c.usize); uLongf on = c.usize; uncompress(buf.data(), &on, c.comp, c.csize); cur = e.second.chunk; }
            CRITICAL_SECTION* cs = (CRITICAL_SECTION*)(*(uint8_t**)(g_h2base + rva_sc::shader_mgr) + rva_sc::mgr_cache_cs);
            EnterCriticalSection(cs);
            IUnknown* o = nullptr;
            ((dev_sh_t)(*(void***)g_h2_dev)[sc_slot_of_type(e.second.type)])((ID3D11Device*)g_h2_dev, buf.data() + e.second.off, e.second.size, nullptr, (void**)&o);
            LeaveCriticalSection(cs);
            if (o) { o->Release(); made++; }
            Sleep(2);
        }
        return (DWORD)made;
    };
    for (int i = 0; i < 20 && !g_h2_dev; i++) { sc_tick(); Sleep(300); }
    if (!g_h2_dev) { printf("device not found\n"); return 2; }
    HANDLE w = CreateThread(nullptr, 0, worker, nullptr, 0, nullptr);
    uint64_t t0 = qpc();
    sc_tick();                                                   // starts the precache
    Sleep(50);
    while (g_sc_running && qpc() - t0 < ms2tk(60000)) Sleep(20);
    stop = true; WaitForSingleObject(w, 5000);
    size_t cached; AcquireSRWLockShared(&g_sc_lock); cached = g_sc_cache ? g_sc_cache->size() : 0; ReleaseSRWLockShared(&g_sc_lock);
    printf("precache: cache %zu, fake creates %ld, overlapping creates %d, live objects %ld\n", cached, fk_creates.load(), fk_overlap.load(), fk_live.load());

    // the game asks for a learned shader -> ready-made; for an unknown one -> real create, learned while playing
    g_last_game_frame = qpc();
    auto ask = [&](size_t idx) -> IUnknown* {
        auto& e = all[idx];
        const WarmChunk& c = (*g_wchunks)[e.second.chunk];
        std::vector<uint8_t> buf(c.usize); uLongf on = c.usize; uncompress(buf.data(), &on, c.comp, c.csize);
        IUnknown* o = nullptr;
        ((dev_sh_t)fd_vt[sc_slot_of_type(e.second.type)])((ID3D11Device*)&dev, buf.data() + e.second.off, e.second.size, nullptr, (void**)&o);
        return o;
    };
    long c0 = fk_creates; uint32_t h0 = sc_hits;
    IUnknown* a = ask(0); IUnknown* a2 = ask(0);                 // learned (index 0 is in the list)
    printf("learned shader: served=%u, same object twice=%d, creates=%ld, refs=%ld\n", sc_hits - h0, a == a2, fk_creates - c0, ((FakeObj*)a)->ref.load());
    c0 = fk_creates; size_t n0 = g_sc_list_n;
    IUnknown* u = ask(3);                                        // not learned
    printf("unknown shader: creates=%ld, learned now=%zu\n", fk_creates - c0, g_sc_list_n - n0);
    a->Release(); a2->Release(); u->Release();
    sc_on_unload();
    printf("after unload: live objects %ld (should be 0)\n", fk_live.load());
    return (cached >= 390 && fk_overlap == 0 && fk_live == 0) ? 0 : 3;
}
#endif
