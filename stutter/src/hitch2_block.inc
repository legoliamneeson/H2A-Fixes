// ------------------------------------------------------------------------------------------
// Hitch tracer 2 (diagnostic build, HitchTrace=1)
//
// Round 1 showed the in-game hitches are Halo 2's game thread waiting for its own worker threads -
// not disk reads, not GPU shader compiles - but it only sampled the game and render threads, so the
// workers it was waiting for were never seen. This round adds:
//   * every thread started by halo2.dll: CPU time used inside each hitch, and stack samples whenever
//     it is running (not just when it is one of the known game / render threads);
//   * every job Halo 2's job system executes (call site halo2+0xA8124) and every task of its per-frame
//     task list (halo2+0x2B6A30): start, duration, thread, job pool, job type (RVA of its execute
//     function), plus running totals per job type in H2AStutterFix_jobs.csv;
//   * the engine lock (halo2+0x1AB18A8): how long each holder keeps it (by acquiring call site) and who
//     waits for it how long; long waits on any other critical section;
//   * Halo 2's CRT fopen / fread (round 1 only saw ReadFile), and shader creates as Halo 2 sees them
//     (through ReShade / its add-ons) as well as on the real device.
// Output: H2AStutterFix_hitches.csv (per hitch: H, F, C, J, E, S rows), H2AStutterFix_events.csv,
// H2AStutterFix_jobs.csv.

enum { R_GAME = 1, R_RENDER = 2, R_IO = 4, R_TEX = 8, R_LOCK = 16, R_RUN = 32 };
constexpr int HT_MAXT = 24;
static std::atomic<DWORD> ht_tids[HT_MAXT];
static std::atomic<uint32_t> ht_troles[HT_MAXT];
static std::atomic<int> ht_nt{0};
static SRWLOCK ht_treg = SRWLOCK_INIT;
static thread_local uint32_t t_ht_roles = 0;
static uint64_t ht_t0 = 0;
static inline double ht_s(uint64_t t) { return double(int64_t(t - ht_t0)) / double(s_qpf.QuadPart); }

static void ht_register(DWORD tid, uint32_t role)
{
    AcquireSRWLockExclusive(&ht_treg);
    int n = ht_nt.load(); bool found = false;
    for (int i = 0; i < n; i++) if (ht_tids[i].load() == tid) { ht_troles[i].fetch_or(role); found = true; break; }
    if (!found && n < HT_MAXT) { ht_tids[n] = tid; ht_troles[n] = role; ht_nt.store(n + 1); }
    ReleaseSRWLockExclusive(&ht_treg);
}
static void ht_mark(uint32_t role) { if (g_hitch_cfg && !(t_ht_roles & role)) { t_ht_roles |= role; ht_register(GetCurrentThreadId(), role); } }

// ---- per-frame accounting (game thread frames) ----
struct HtFrame { uint64_t start, pres0, pres1; uint32_t game_wait_us, lock_wait_us, io_us, tex_us, sh_n, sh_us, shp_n, shp_us, io_kb, events; };
constexpr int HT_FR = 512;
static HtFrame ht_fr[HT_FR];
static std::atomic<uint32_t> ht_fi{0};
static std::atomic<uint64_t> fa_game_wait{0}, fa_lock_wait{0}, fa_io{0}, fa_tex{0}, fa_io_bytes{0}, fa_sh_us{0}, fa_shp_us{0};
static std::atomic<uint32_t> fa_events{0}, fa_sh_n{0}, fa_shp_n{0};

static void ht_frame_start(uint64_t t)
{
    if (!g_hitch_cfg) return;
    HtFrame& f = ht_fr[ht_fi.load() % HT_FR];
    f.start = t; f.pres0 = f.pres1 = 0;
}
static inline uint64_t us_of(uint64_t t) { return t * 1000000ull / (uint64_t)s_qpf.QuadPart; }
static void ht_note_shader(uint64_t t0, uint64_t t1) { fa_sh_n++; fa_sh_us += us_of(t1 - t0); }

// ---- slow-call events ----
struct HtEvent { uint64_t t0, t1; DWORD tid; uint32_t roles; uint64_t bytes; char api[24]; char what[104]; };
constexpr int HT_EVR = 16384;
static HtEvent* ht_evr = nullptr;                      // ring of recent events, for hitch dumps
static uint64_t ht_evr_n = 0;
static std::vector<HtEvent>* ht_events = nullptr;      // pending, flushed to H2AStutterFix_events.csv
static SRWLOCK ht_ev_lock = SRWLOCK_INIT;
static std::atomic<uint32_t> st_hitches{0}; static std::atomic<uint64_t> st_hitch_max_us{0};

static void ht_event(const char* api, uint64_t t0, uint64_t t1, uint64_t bytes, const char* what)
{
    if (!ht_evr) return;
    HtEvent e; e.t0 = t0; e.t1 = t1; e.tid = GetCurrentThreadId(); e.roles = t_ht_roles; e.bytes = bytes;
    snprintf(e.api, sizeof(e.api), "%s", api); snprintf(e.what, sizeof(e.what), "%s", what ? what : "");
    fa_events++;
    AcquireSRWLockExclusive(&ht_ev_lock);
    if (ht_events->size() < 400000) ht_events->push_back(e);
    ht_evr[ht_evr_n % HT_EVR] = e; ht_evr_n++;
    ReleaseSRWLockExclusive(&ht_ev_lock);
}

// ---- totals per job type / lock site (lock-free hash) ----
enum { K_JOB = 0, K_TASK = 1, K_LOCKHOLD = 2, K_LOCKWAIT = 3, K_CSWAIT = 4 };
static const char* const ht_kind_name[] = {"job", "task", "lock-hold", "lock-wait", "cs-wait"};
static const char* ht_pool_name(int p)
{
    static const char* const n[] = {"main", "misc", "render_m", "render", "worker"};
    return p >= 0 && p < 5 ? n[p] : "-";
}
struct HtAgg { std::atomic<uint64_t> key, n, us, max_us, n4, n16; };
constexpr int HT_AGG = 4096;
static HtAgg* ht_agg = nullptr;
static void agg_add(int kind, int pool, uint32_t rva, uint64_t us)
{
    if (!ht_agg) return;
    uint64_t key = (1ull << 63) | ((uint64_t)(kind & 0xff) << 40) | ((uint64_t)(pool & 0xff) << 32) | rva;
    uint32_t i = (uint32_t)((key * 0x9E3779B97F4A7C15ull) >> 52) & (HT_AGG - 1);
    for (int probe = 0; probe < 64; probe++, i = (i + 1) & (HT_AGG - 1)) {
        uint64_t k = ht_agg[i].key.load(std::memory_order_relaxed);
        if (k == 0) { uint64_t z = 0; if (ht_agg[i].key.compare_exchange_strong(z, key) || z == key) k = key; else continue; }
        if (k != key) continue;
        HtAgg& a = ht_agg[i];
        a.n.fetch_add(1, std::memory_order_relaxed); a.us.fetch_add(us, std::memory_order_relaxed);
        if (us > a.max_us.load(std::memory_order_relaxed)) atomic_max(a.max_us, us);
        if (us >= 4000) a.n4.fetch_add(1, std::memory_order_relaxed);
        if (us >= 16000) a.n16.fetch_add(1, std::memory_order_relaxed);
        return;
    }
}

// ---- job / task records ----
struct HtJob { uint64_t t0, t1; uint32_t rva, tid; uint8_t kind, pool; uint8_t pad[2]; volatile uint32_t seq; };
constexpr uint32_t HT_JR = 1u << 17;
static HtJob* ht_jr = nullptr;
static std::atomic<uint64_t> ht_jr_head{0};
static void ht_job_record(int kind, int pool, uint32_t rva, uint64_t t0, uint64_t t1)
{
    uint64_t us = us_of(t1 - t0);
    agg_add(kind, pool, rva, us);
    if (us < 250 || !ht_jr) return;
    uint64_t i = ht_jr_head.fetch_add(1, std::memory_order_relaxed);
    HtJob& j = ht_jr[i % HT_JR];
    j.seq = 0;
    j.t0 = t0; j.t1 = t1; j.rva = rva; j.tid = GetCurrentThreadId(); j.kind = (uint8_t)kind; j.pool = (uint8_t)pool;
    __atomic_store_n(&j.seq, (uint32_t)(i + 1), __ATOMIC_RELEASE);
}

static const uint32_t ht_pool_rva[5] = {0x1a6e558, 0x1a6e560, 0x1a6e568, 0x1a6e570, 0x1a24fe8};   // main misc render_m render worker
static int ht_pool_of(void* sys)
{
    uint8_t* b = g_h2base;
    if (!b || !sys) return 255;
    for (int p = 0; p < 5; p++) if (*(void* volatile*)(b + ht_pool_rva[p]) == sys) return p;
    return 255;
}

// halo2+0xA8124 (job executor, "mov rcx,rdx; call [rax+8]") -> call stub -> here
typedef void (*jobfn_t)(void*, void*, void*, void*);
static void hk_jobexec(void* sys, void* job, void* a3, void* a4)
{
    jobfn_t fn = (jobfn_t)(*(void***)job)[1];
    uint64_t t0 = qpc();
    fn(job, job, a3, a4);
    uint64_t t1 = qpc();
    ht_job_record(K_JOB, ht_pool_of(sys), h2rva((void*)fn), t0, t1);
}
// halo2+0x2B6A30 (per-frame task list, "mov rax,[rcx]; call [rax+0x10]") -> call stub -> here
static void hk_task(void* obj, void* a2, void* a3, void* a4)
{
    jobfn_t fn = (jobfn_t)(*(void***)obj)[2];
    uint64_t t0 = qpc();
    fn(obj, a2, a3, a4);
    uint64_t t1 = qpc();
    ht_job_record(K_TASK, 255, h2rva((void*)fn), t0, t1);
}

// ---- engine lock ----
static thread_local uint64_t t_lock_t0 = 0;
static thread_local uint32_t t_lock_site = 0;
static volatile uint32_t g_lock_site = 0;                 // acquiring call site of the current holder
static std::atomic<uint64_t> st_lockwait_us{0}, st_lockwait_max_us{0};

static void ht_lock_acquired(CRITICAL_SECTION* cs, uint32_t site, uint64_t t0, uint64_t t1, DWORD prev_tid, uint32_t prev_site)
{
    if (cs->RecursionCount != 1) return;                    // nested - keep the outermost acquire
    uint64_t now = t1 ? t1 : qpc();
    t_lock_t0 = now; t_lock_site = site; g_lock_site = site;
    if (!t1) return;
    uint64_t us = us_of(t1 - t0);
    agg_add(K_LOCKWAIT, 255, site, us);
    if (t_ht_roles & R_GAME) fa_lock_wait += us;
    st_lockwait_us += us; atomic_max(st_lockwait_max_us, us);
    if (us >= 1000) {
        char w[104]; snprintf(w, sizeof(w), "at halo2+0x%x; holder tid %lu from halo2+0x%x", site, (unsigned long)prev_tid, prev_site);
        ht_event("EngineLockWait", t0, t1, 0, w);
    }
}
static void ht_lock_releasing(CRITICAL_SECTION* cs)
{
    if (cs->RecursionCount != 1 || (DWORD)(uintptr_t)cs->OwningThread != GetCurrentThreadId() || !t_lock_t0) return;
    uint64_t t1 = qpc(), t0 = t_lock_t0; t_lock_t0 = 0;
    uint64_t us = us_of(t1 - t0);
    agg_add(K_LOCKHOLD, 255, t_lock_site, us);
    if (us >= 3000) { char w[104]; snprintf(w, sizeof(w), "from halo2+0x%x", t_lock_site); ht_event("EngineLockHold", t0, t1, 0, w); }
}

// ---- halo2.dll import hooks ----
typedef BOOL (WINAPI* ReadFile_t)(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
typedef BOOL (WINAPI* GetOverlappedResult_t)(HANDLE, LPOVERLAPPED, LPDWORD, BOOL);
typedef HANDLE (WINAPI* CreateFileW_t)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef DWORD (WINAPI* WaitForSingleObject_t)(HANDLE, DWORD);
typedef DWORD (WINAPI* WaitForSingleObjectEx_t)(HANDLE, DWORD, BOOL);
typedef DWORD (WINAPI* WaitForMultipleObjects_t)(DWORD, const HANDLE*, BOOL, DWORD);
typedef BOOL (WINAPI* SleepConditionVariableCS_t)(PCONDITION_VARIABLE, PCRITICAL_SECTION, DWORD);
typedef void (WINAPI* Sleep_t)(DWORD);
typedef void (WINAPI* EnterCriticalSection_t)(LPCRITICAL_SECTION);
typedef void (WINAPI* LeaveCriticalSection_t)(LPCRITICAL_SECTION);
typedef FILE* (__cdecl* fopen_t)(const char*, const char*);
typedef size_t (__cdecl* fread_t)(void*, size_t, size_t, FILE*);
typedef HRESULT (WINAPI* D3DX11CreateTextureFromMemory_t)(ID3D11Device*, LPCVOID, SIZE_T, void*, void*, ID3D11Resource**, HRESULT*);
static ReadFile_t o_ReadFile; static GetOverlappedResult_t o_GetOverlappedResult; static CreateFileW_t o_CreateFileW;
static WaitForSingleObject_t o_WaitForSingleObject; static WaitForSingleObjectEx_t o_WaitForSingleObjectEx;
static WaitForMultipleObjects_t o_WaitForMultipleObjects; static SleepConditionVariableCS_t o_SleepConditionVariableCS;
static Sleep_t o_Sleep; static EnterCriticalSection_t o_EnterCriticalSection; static LeaveCriticalSection_t o_LeaveCriticalSection;
static fopen_t o_fopen; static fread_t o_fread;
static D3DX11CreateTextureFromMemory_t o_D3DX11CreateTextureFromMemory; static void* o_D3DX_thunk = nullptr;

// file handle -> short name (from our CreateFileW / fopen hooks)
struct HtFile { const void* h; char name[80]; };
static HtFile ht_files[2048];
static SRWLOCK ht_file_lock = SRWLOCK_INIT;
static void ht_file_add(const void* h, const char* nm)
{
    AcquireSRWLockExclusive(&ht_file_lock);
    HtFile* slot = nullptr;
    for (auto& e : ht_files) if (e.h == h || !e.h) { slot = &e; break; }
    if (!slot) slot = &ht_files[(uintptr_t)h / 16 % 2048];
    slot->h = h; snprintf(slot->name, sizeof(slot->name), "%s", nm);
    ReleaseSRWLockExclusive(&ht_file_lock);
}
static void ht_file_name(const void* h, char* out, size_t n)
{
    out[0] = 0;
    AcquireSRWLockShared(&ht_file_lock);
    for (auto& f : ht_files) if (f.h == h) { snprintf(out, n, "%s", f.name); break; }
    ReleaseSRWLockShared(&ht_file_lock);
}
static inline void ht_account_wait(uint64_t dt) { if (t_ht_roles & R_GAME) fa_game_wait += us_of(dt); }
static inline void ht_account_io(uint64_t dt, uint64_t bytes) { fa_io += us_of(dt); fa_io_bytes += bytes; }
static inline void ht_io_role() { if (!(t_ht_roles & R_IO)) { t_ht_roles |= R_IO; ht_register(GetCurrentThreadId(), R_IO); } }

static BOOL WINAPI hk_ReadFile(HANDLE h, LPVOID b, DWORD n, LPDWORD rd, LPOVERLAPPED ov)
{
    uint64_t t0 = qpc(); BOOL r = o_ReadFile(h, b, n, rd, ov); uint64_t t1 = qpc();
    ht_account_io(t1 - t0, n);
    if (t1 - t0 > ms2tk(2) || (!ov && n >= (1u << 20))) {
        ht_io_role();
        char nm[80]; ht_file_name(h, nm, sizeof(nm)); ht_event(ov ? "ReadFile(async)" : "ReadFile", t0, t1, n, nm);
    }
    return r;
}
static BOOL WINAPI hk_GetOverlappedResult(HANDLE h, LPOVERLAPPED ov, LPDWORD n, BOOL wait)
{
    uint64_t t0 = qpc(); BOOL r = o_GetOverlappedResult(h, ov, n, wait); uint64_t t1 = qpc();
    if (wait) ht_account_io(t1 - t0, 0);
    if (t1 - t0 > ms2tk(2)) { ht_io_role(); char nm[80]; ht_file_name(h, nm, sizeof(nm)); ht_event("GetOverlappedResult", t0, t1, n ? *n : 0, nm); }
    return r;
}
static HANDLE WINAPI hk_CreateFileW(LPCWSTR p, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t)
{
    uint64_t t0 = qpc(); HANDLE h = o_CreateFileW(p, a, s, sa, c, f, t); uint64_t t1 = qpc();
    char nm[80] = "";
    if (p) { const wchar_t* b = wcsrchr(p, L'\\'); snprintf(nm, sizeof(nm), "%ls", b ? b + 1 : p); }
    if (h != INVALID_HANDLE_VALUE) ht_file_add(h, nm);
    if (t1 - t0 > ms2tk(2)) ht_event("CreateFileW", t0, t1, 0, nm);
    return h;
}
static FILE* __cdecl hk_fopen(const char* p, const char* m)
{
    uint64_t t0 = qpc(); FILE* f = o_fopen(p, m); uint64_t t1 = qpc();
    char nm[80] = "";
    if (p) { const char* b = strrchr(p, '\\'); const char* b2 = strrchr(p, '/'); if (b2 > b) b = b2; snprintf(nm, sizeof(nm), "%s", b ? b + 1 : p); }
    if (f) ht_file_add(f, nm);
    ht_account_io(t1 - t0, 0);
    if (t1 - t0 > ms2tk(2)) ht_event("fopen", t0, t1, 0, nm);
    return f;
}
static size_t __cdecl hk_fread(void* b, size_t sz, size_t cnt, FILE* f)
{
    uint64_t t0 = qpc(); size_t r = o_fread(b, sz, cnt, f); uint64_t t1 = qpc();
    ht_account_io(t1 - t0, (uint64_t)sz * cnt);
    if (t1 - t0 > ms2tk(2) || (uint64_t)sz * cnt >= (1u << 20)) { ht_io_role(); char nm[80]; ht_file_name(f, nm, sizeof(nm)); ht_event("fread", t0, t1, (uint64_t)sz * cnt, nm); }
    return r;
}
static DWORD WINAPI hk_WaitForSingleObject(HANDLE h, DWORD ms)
{
    uint64_t t0 = qpc(); DWORD r = o_WaitForSingleObject(h, ms); uint64_t t1 = qpc();
    ht_account_wait(t1 - t0);
    if ((t_ht_roles & (R_GAME | R_RENDER)) && t1 - t0 > ms2tk(4)) {
        char w[40]; snprintf(w, sizeof(w), "at halo2+0x%x", h2rva(__builtin_return_address(0)));
        ht_event("WaitForSingleObject", t0, t1, ms, w);
    }
    return r;
}
static DWORD WINAPI hk_WaitForSingleObjectEx(HANDLE h, DWORD ms, BOOL al)
{
    uint64_t t0 = qpc(); DWORD r = o_WaitForSingleObjectEx(h, ms, al); uint64_t t1 = qpc();
    ht_account_wait(t1 - t0);
    if ((t_ht_roles & (R_GAME | R_RENDER)) && t1 - t0 > ms2tk(4)) ht_event("WaitForSingleObjectEx", t0, t1, ms, "");
    return r;
}
static DWORD WINAPI hk_WaitForMultipleObjects(DWORD n, const HANDLE* hs, BOOL all, DWORD ms)
{
    uint64_t t0 = qpc(); DWORD r = o_WaitForMultipleObjects(n, hs, all, ms); uint64_t t1 = qpc();
    ht_account_wait(t1 - t0);
    if ((t_ht_roles & (R_GAME | R_RENDER)) && t1 - t0 > ms2tk(4)) ht_event("WaitForMultipleObjects", t0, t1, n, "");
    return r;
}
static BOOL WINAPI hk_SleepConditionVariableCS(PCONDITION_VARIABLE cv, PCRITICAL_SECTION cs, DWORD ms)
{
    bool eng = cs && cs == g_lock_cs && cs->RecursionCount == 1;
    uint32_t site = t_lock_site;
    if (eng) ht_lock_releasing(cs);
    uint64_t t0 = qpc(); BOOL r = o_SleepConditionVariableCS(cv, cs, ms); uint64_t t1 = qpc();
    if (eng && cs->RecursionCount == 1) { t_lock_t0 = t1; t_lock_site = site; g_lock_site = site; }
    ht_account_wait(t1 - t0);
    if ((t_ht_roles & (R_GAME | R_RENDER)) && t1 - t0 > ms2tk(4)) ht_event("SleepConditionVariableCS", t0, t1, 0, eng ? "engine lock" : "");
    return r;
}
static void WINAPI hk_Sleep(DWORD ms)
{
    uint64_t t0 = qpc(); o_Sleep(ms); uint64_t t1 = qpc();
    ht_account_wait(t1 - t0);
    if ((t_ht_roles & (R_GAME | R_RENDER)) && t1 - t0 > ms2tk(4)) ht_event("Sleep", t0, t1, ms, "");
}
static void WINAPI hk_EnterCriticalSection(LPCRITICAL_SECTION cs)
{
    CRITICAL_SECTION* eng = g_lock_cs;
    if (TryEnterCriticalSection(cs)) {
        if (cs == eng) ht_lock_acquired(cs, h2rva(__builtin_return_address(0)), 0, 0, 0, 0);
        return;
    }
    DWORD prev_tid = cs == eng ? (DWORD)(uintptr_t)cs->OwningThread : 0;
    uint32_t prev_site = cs == eng ? g_lock_site : 0;
    uint64_t t0 = qpc(); o_EnterCriticalSection(cs); uint64_t t1 = qpc();
    uint32_t site = h2rva(__builtin_return_address(0));
    if (cs == eng) ht_lock_acquired(cs, site, t0, t1, prev_tid, prev_site);
    else if (t1 - t0 > ms2tk(2)) {
        agg_add(K_CSWAIT, 255, site, us_of(t1 - t0));
        char w[104]; snprintf(w, sizeof(w), "cs halo2+0x%x at halo2+0x%x", h2rva(cs), site);
        ht_event("CriticalSectionWait", t0, t1, 0, w);
    }
}
static void WINAPI hk_LeaveCriticalSection(LPCRITICAL_SECTION cs)
{
    if (cs == g_lock_cs) ht_lock_releasing(cs);
    o_LeaveCriticalSection(cs);
}
static HRESULT WINAPI hk_D3DX11CreateTextureFromMemory(ID3D11Device* d, LPCVOID src, SIZE_T n, void* li, void* pump, ID3D11Resource** out, HRESULT* phr)
{
    if (!o_D3DX11CreateTextureFromMemory) {
        HMODULE m = LoadLibraryW(L"d3dx11_43.dll");
        o_D3DX11CreateTextureFromMemory = m ? (D3DX11CreateTextureFromMemory_t)GetProcAddress(m, "D3DX11CreateTextureFromMemory") : nullptr;
        if (!o_D3DX11CreateTextureFromMemory) o_D3DX11CreateTextureFromMemory = (D3DX11CreateTextureFromMemory_t)o_D3DX_thunk;
    }
    uint64_t t0 = qpc(); HRESULT r = o_D3DX11CreateTextureFromMemory(d, src, n, li, pump, out, phr); uint64_t t1 = qpc();
    fa_tex += us_of(t1 - t0);
    if (t1 - t0 > ms2tk(1)) {
        if (!(t_ht_roles & R_TEX)) { t_ht_roles |= R_TEX; ht_register(GetCurrentThreadId(), R_TEX); }
        ht_event("D3DX11CreateTexture", t0, t1, n, "");
    }
    return r;
}

static void* iat_hook(uint8_t* base, const char* dll, const char* fn, void* hook)
{
    auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto& dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dd.VirtualAddress) return nullptr;
    for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dd.VirtualAddress); d->Name; d++) {
        if (_stricmp((const char*)(base + d->Name), dll)) continue;
        auto* names = (IMAGE_THUNK_DATA*)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        auto* iat = (IMAGE_THUNK_DATA*)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, iat++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            auto* ibn = (IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData);
            if (strcmp((const char*)ibn->Name, fn)) continue;
            void** slot = (void**)&iat->u1.Function;
            DWORD old;
            if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return nullptr;
            void* orig = InterlockedExchangePointer(slot, hook);
            VirtualProtect(slot, sizeof(void*), old, &old);
            return orig;
        }
    }
    return nullptr;
}

static void* delay_iat_hook(uint8_t* base, const char* dll, const char* fn, void* hook)
{
    auto* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto& dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT];
    if (!dd.VirtualAddress) return nullptr;
    for (auto* d = (IMAGE_DELAYLOAD_DESCRIPTOR*)(base + dd.VirtualAddress); d->DllNameRVA; d++) {
        if (_stricmp((const char*)(base + d->DllNameRVA), dll)) continue;
        auto* names = (IMAGE_THUNK_DATA*)(base + d->ImportNameTableRVA);
        auto* iat = (IMAGE_THUNK_DATA*)(base + d->ImportAddressTableRVA);
        for (; names->u1.AddressOfData; names++, iat++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            auto* ibn = (IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData);
            if (strcmp((const char*)ibn->Name, fn)) continue;
            void** slot = (void**)&iat->u1.Function;
            DWORD old;
            if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old)) return nullptr;
            void* orig = InterlockedExchangePointer(slot, hook);
            VirtualProtect(slot, sizeof(void*), old, &old);
            return orig;
        }
    }
    return nullptr;
}

// texture / buffer creates on the real device (slots 3, 5, 6)
typedef HRESULT (STDMETHODCALLTYPE* ctex2_t)(ID3D11Device*, const D3D11_TEXTURE2D_DESC*, const D3D11_SUBRESOURCE_DATA*, ID3D11Texture2D**);
typedef HRESULT (STDMETHODCALLTYPE* ctex3_t)(ID3D11Device*, const D3D11_TEXTURE3D_DESC*, const D3D11_SUBRESOURCE_DATA*, ID3D11Texture3D**);
typedef HRESULT (STDMETHODCALLTYPE* cbuf_t)(ID3D11Device*, const D3D11_BUFFER_DESC*, const D3D11_SUBRESOURCE_DATA*, ID3D11Buffer**);
static void* g_dev_orig_res[8];
static HRESULT STDMETHODCALLTYPE hk_ctex2(ID3D11Device* d, const D3D11_TEXTURE2D_DESC* ds, const D3D11_SUBRESOURCE_DATA* in, ID3D11Texture2D** out)
{
    uint64_t t0 = qpc(); HRESULT r = ((ctex2_t)g_dev_orig_res[5])(d, ds, in, out); uint64_t t1 = qpc();
    if (!t_warming) {
        fa_tex += us_of(t1 - t0);
        if (t1 - t0 > ms2tk(1) && ds) {
            char w[100]; snprintf(w, sizeof(w), "%ux%u mips %u arr %u fmt %u%s", ds->Width, ds->Height, ds->MipLevels, ds->ArraySize, ds->Format, in ? " +data" : "");
            ht_event("CreateTexture2D", t0, t1, 0, w);
        }
    }
    return r;
}
static HRESULT STDMETHODCALLTYPE hk_ctex3(ID3D11Device* d, const D3D11_TEXTURE3D_DESC* ds, const D3D11_SUBRESOURCE_DATA* in, ID3D11Texture3D** out)
{
    uint64_t t0 = qpc(); HRESULT r = ((ctex3_t)g_dev_orig_res[6])(d, ds, in, out); uint64_t t1 = qpc();
    fa_tex += us_of(t1 - t0);
    if (t1 - t0 > ms2tk(1) && ds) { char w[100]; snprintf(w, sizeof(w), "%ux%ux%u fmt %u", ds->Width, ds->Height, ds->Depth, ds->Format); ht_event("CreateTexture3D", t0, t1, 0, w); }
    return r;
}
static HRESULT STDMETHODCALLTYPE hk_cbuf(ID3D11Device* d, const D3D11_BUFFER_DESC* ds, const D3D11_SUBRESOURCE_DATA* in, ID3D11Buffer** out)
{
    uint64_t t0 = qpc(); HRESULT r = ((cbuf_t)g_dev_orig_res[3])(d, ds, in, out); uint64_t t1 = qpc();
    fa_tex += us_of(t1 - t0);
    if (t1 - t0 > ms2tk(1) && ds) { char w[100]; snprintf(w, sizeof(w), "%u bytes bind %u usage %u", ds->ByteWidth, ds->BindFlags, ds->Usage); ht_event("CreateBuffer", t0, t1, ds->ByteWidth, w); }
    return r;
}
static void hook_real_device_resources(void** vt)
{
    static bool done = false;
    if (done || !g_hitch_cfg) return;
    done = true;
    for (int s = 0; s < 8; s++) g_dev_orig_res[s] = vt[s];
    void* dummy;
    patch_vtable_slot(vt, 3, (void*)&hk_cbuf, &dummy);
    patch_vtable_slot(vt, 5, (void*)&hk_ctex2, &dummy);
    patch_vtable_slot(vt, 6, (void*)&hk_ctex3, &dummy);
}

// shader creates as Halo 2 makes them, through the device it holds (ReShade's wrapper when ReShade is installed,
// so this includes ReShade / add-on work) - called from the 1.4 precache hook
static void ht_note_shader_game(uint64_t t0, uint64_t t1, size_t n, int slot)
{
    fa_shp_n++; fa_shp_us += us_of(t1 - t0);
    if (t1 - t0 > ms2tk(2)) { char w[40]; snprintf(w, sizeof(w), "slot %d", slot); ht_event("CreateShader(game)", t0, t1, n, w); }
}

// ---- job / task call-site patches (Detours-style: other threads suspended and moved off the patched bytes) ----
static bool ht_patch_jobs(uint8_t* base)
{
    struct Site { uint32_t rva; uint8_t pre[3]; uint8_t b[6]; void* hook; };
    const Site sites[2] = {
        {0xa8124, {0x48, 0x8b, 0xf9}, {0x48, 0x8b, 0xca, 0xff, 0x50, 0x08}, (void*)&hk_jobexec},   // mov rdi,rcx | mov rcx,rdx; call [rax+8]
        {0x2b6a30, {0x0c, 0xe0, 0x00}, {0x48, 0x8b, 0x01, 0xff, 0x50, 0x10}, (void*)&hk_task},    // ...[rax+r12*8] | mov rax,[rcx]; call [rax+0x10]
    };
    for (auto& s : sites) {
        if (memcmp(base + s.rva, s.b, 6) || (((uintptr_t)(base + s.rva) & 15) + 6 > 16)) return false;
        if (s.rva == 0xa8124 ? memcmp(base + s.rva - 3, s.pre, 3) : memcmp(base + s.rva - 2, s.pre, 2)) return false;
    }
    uint8_t* mem = alloc_near(base);
    if (!mem) return false;
    alignas(16) uint8_t cur[2][16], want[2][16]; uint8_t* blk[2]; DWORD old[2];
    for (int i = 0; i < 2; i++) {
        uint8_t* stub = mem + 16 * i;
        stub[0] = 0xFF; stub[1] = 0x25; *(uint32_t*)(stub + 2) = 0; *(void**)(stub + 6) = sites[i].hook;
        uint8_t* site = base + sites[i].rva;
        int64_t rel = (int64_t)(stub - (site + 5));
        if (rel < INT32_MIN || rel > INT32_MAX) return false;
        blk[i] = (uint8_t*)((uintptr_t)site & ~(uintptr_t)15);
        memcpy(cur[i], blk[i], 16); memcpy(want[i], cur[i], 16);
        size_t o = site - blk[i]; int32_t r32 = (int32_t)rel;
        want[i][o] = 0xE8; memcpy(want[i] + o + 1, &r32, 4); want[i][o + 5] = 0x90;
    }
    FlushInstructionCache(GetCurrentProcess(), mem, 64);
    for (int i = 0; i < 2; i++) VirtualProtect(blk[i], 16, PAGE_EXECUTE_READWRITE, &old[i]);

    static DWORD tids[4096]; static HANDLE ths[4096]; int nt = 0;
    DWORD me = GetCurrentThreadId(), pid = GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        THREADENTRY32 te; te.dwSize = sizeof(te);
        for (BOOL ok = Thread32First(snap, &te); ok && nt < 4096; ok = Thread32Next(snap, &te))
            if (te.th32OwnerProcessID == pid && te.th32ThreadID != me) tids[nt++] = te.th32ThreadID;
        CloseHandle(snap);
    }
    int no = 0;
    for (int i = 0; i < nt; i++) if (HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT, FALSE, tids[i])) ths[no++] = h;
    int ns = 0;
    for (int i = 0; i < no; i++) { if (SuspendThread(ths[i]) != (DWORD)-1) ths[ns++] = ths[i]; else CloseHandle(ths[i]); }
    for (int i = 0; i < ns; i++) {
        CONTEXT c; memset(&c, 0, sizeof(c)); c.ContextFlags = CONTEXT_CONTROL;
        if (!GetThreadContext(ths[i], &c)) continue;
        for (auto& s : sites)
            if (c.Rip == (DWORD64)(base + s.rva + 3)) { c.Rip = (DWORD64)(base + s.rva); SetThreadContext(ths[i], &c); }   // between the two instructions: redo from the patched call
    }
    bool ok = true;
    for (int i = 0; i < 2; i++) {
        unsigned __int128 ev, wv; memcpy(&ev, cur[i], 16); memcpy(&wv, want[i], 16);
        ok &= __sync_bool_compare_and_swap((volatile unsigned __int128*)blk[i], ev, wv);
        FlushInstructionCache(GetCurrentProcess(), blk[i], 16);
    }
    for (int i = 0; i < ns; i++) { ResumeThread(ths[i]); CloseHandle(ths[i]); }
    for (int i = 0; i < 2; i++) VirtualProtect(blk[i], 16, old[i], &old[i]);
    return ok;
}

// ---- symbolization ----
struct ModExports { uint64_t base = 0, end = 0; char name[64] = {}; std::vector<std::pair<uint32_t, const char*>> ex; };
static std::vector<ModExports>* g_mods = nullptr;
static const ModExports* mod_for(uint64_t a)
{
    for (auto& m : *g_mods) if (a >= m.base && a < m.end) return &m;
    HMODULE h = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)a, &h)) return nullptr;
    ModExports m; m.base = (uint64_t)h;
    auto* nt = (IMAGE_NT_HEADERS*)((uint8_t*)h + ((IMAGE_DOS_HEADER*)h)->e_lfanew);
    m.end = m.base + nt->OptionalHeader.SizeOfImage;
    char path[MAX_PATH]; GetModuleFileNameA(h, path, MAX_PATH);
    const char* b = strrchr(path, '\\'); snprintf(m.name, sizeof(m.name), "%s", b ? b + 1 : path);
    auto& dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (dd.VirtualAddress && dd.Size) {
        auto* ed = (IMAGE_EXPORT_DIRECTORY*)((uint8_t*)h + dd.VirtualAddress);
        auto* names = (uint32_t*)((uint8_t*)h + ed->AddressOfNames);
        auto* ords = (uint16_t*)((uint8_t*)h + ed->AddressOfNameOrdinals);
        auto* funcs = (uint32_t*)((uint8_t*)h + ed->AddressOfFunctions);
        for (uint32_t i = 0; i < ed->NumberOfNames; i++) {
            uint32_t r = funcs[ords[i]];
            if (r >= dd.VirtualAddress && r < dd.VirtualAddress + dd.Size) continue;
            m.ex.push_back({r, (const char*)h + names[i]});
        }
        std::sort(m.ex.begin(), m.ex.end());
    }
    g_mods->push_back(m);
    return &g_mods->back();
}
static void symbolize(uint64_t a, char* out, size_t n)          // sampler thread only
{
    const ModExports* m = mod_for(a);
    if (!m) { snprintf(out, n, "0x%llx", (unsigned long long)a); return; }
    uint32_t r = (uint32_t)(a - m->base);
    const char* best = nullptr; uint32_t brva = 0;
    if (!strstr(m->name, "halo2") && !strstr(m->name, "MCC-Win64")) {
        auto it = std::upper_bound(m->ex.begin(), m->ex.end(), std::make_pair(r, (const char*)nullptr),
                                   [](const std::pair<uint32_t, const char*>& x, const std::pair<uint32_t, const char*>& y) { return x.first < y.first; });
        if (it != m->ex.begin()) { --it; best = it->second; brva = it->first; }
    }
    if (best && r - brva < 0x10000) snprintf(out, n, "%s!%s+0x%x", m->name, best, r - brva);
    else snprintf(out, n, "%s+0x%x", m->name, r);
}

// ---- sampler ----
constexpr int HT_RING = 65536, HT_SD = 32;
struct HtSample { uint64_t t; uint32_t tid; uint16_t depth; uint16_t roles; uint64_t rip[HT_SD]; };
static HtSample* ht_ring = nullptr;
static uint64_t ht_ring_n = 0;                                   // sampler thread only
constexpr size_t HT_COPY = 32 * 1024, HT_COPYPAD = 64 * 1024;
static uint8_t* ht_copy = nullptr;

// Would RtlVirtualUnwind stay inside our stack copy for this frame? Walks the function's unwind codes
// (and chained ones) to find how far above RSP / the frame register it will read.
static bool ht_frame_ok(DWORD64 ib, PRUNTIME_FUNCTION fn, const CONTEXT& c, uint64_t blo, uint64_t bhi)
{
    const uint64_t lim = bhi + HT_COPYPAD - 256;
    for (int depth = 0; depth < 8 && fn; depth++) {
        if (fn->UnwindData & 1) { fn = (PRUNTIME_FUNCTION)(ib + (fn->UnwindData & ~1u)); continue; }
        const uint8_t* ui = (const uint8_t*)(ib + fn->UnwindData);
        uint8_t ver = ui[0] & 7, flags = ui[0] >> 3, ncodes = ui[2], freg = ui[3] & 15, foff = ui[3] >> 4;
        if (ver < 1 || ver > 2) return false;
        uint64_t size = 0, maxsave = 0;
        const uint16_t* codes = (const uint16_t*)(ui + 4);
        for (int i = 0; i < ncodes;) {
            uint8_t op = (codes[i] >> 8) & 15, info = codes[i] >> 12;
            switch (op) {
                case 0: size += 8; i += 1; break;                                               // PUSH_NONVOL
                case 1: if (i + 1 >= ncodes) return false;                                      // ALLOC_LARGE
                        if (info == 0) { size += codes[i + 1] * 8ull; i += 2; }
                        else { if (i + 2 >= ncodes) return false; size += codes[i + 1] | ((uint64_t)codes[i + 2] << 16); i += 3; } break;
                case 2: size += info * 8ull + 8; i += 1; break;                                 // ALLOC_SMALL
                case 3: i += 1; break;                                                          // SET_FPREG
                case 4: if (i + 1 >= ncodes) return false; maxsave = std::max<uint64_t>(maxsave, codes[i + 1] * 8ull + 8); i += 2; break;
                case 5: if (i + 2 >= ncodes) return false; maxsave = std::max<uint64_t>(maxsave, (codes[i + 1] | ((uint64_t)codes[i + 2] << 16)) + 8); i += 3; break;
                case 6: i += 2; break;                                                          // EPILOG (v2)
                case 8: if (i + 1 >= ncodes) return false; maxsave = std::max<uint64_t>(maxsave, codes[i + 1] * 16ull + 16); i += 2; break;
                case 9: if (i + 2 >= ncodes) return false; maxsave = std::max<uint64_t>(maxsave, (codes[i + 1] | ((uint64_t)codes[i + 2] << 16)) + 16); i += 3; break;
                case 10: size += info ? 48 : 40; i += 1; break;                                 // PUSH_MACHFRAME
                default: return false;
            }
        }
        uint64_t base = c.Rsp;
        if (freg) {
            DWORD64 fr = (&c.Rax)[freg];                                    // CONTEXT keeps Rax..R15 in encoding order
            if (fr < blo || fr > bhi) return false;                         // frame register must point into our copy
            base = std::min<uint64_t>(base, fr - foff * 16ull);
        }
        if (base < blo || base + std::max(size + 8, maxsave) > lim) return false;
        if (!(flags & UNW_FLAG_CHAININFO)) break;
        fn = (PRUNTIME_FUNCTION)(codes + ((ncodes + 1) & ~1));             // chained RUNTIME_FUNCTION follows the codes
    }
    return true;
}

// Safety net: if unwinding a foreign stack still faults, jump back out instead of crashing the game.
static void* ht_jmp[5];
static volatile LONG ht_in_unwind = 0;
static DWORD ht_sampler_tid = 0;
static volatile int ht_unwind_n = 0;
static std::atomic<uint32_t> st_unwind_faults{0};
__attribute__((noinline)) static void ht_recover() { __builtin_longjmp(ht_jmp, 1); }
static LONG CALLBACK ht_veh(EXCEPTION_POINTERS* ep)
{
    if (ht_in_unwind && GetCurrentThreadId() == ht_sampler_tid && ep->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) {
        ep->ContextRecord->Rip = (DWORD64)&ht_recover;
        ep->ContextRecord->Rsp = (ep->ContextRecord->Rsp & ~15ull) - 8;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

__attribute__((noinline)) static void ht_unwind_inner(CONTEXT* cp, uint64_t lo, size_t len, uint64_t* out, int maxd)
{
    CONTEXT& c = *cp;
    uint64_t blo = (uint64_t)ht_copy, bhi = blo + len;
    int64_t d = (int64_t)(blo - lo);
    auto reb = [&](DWORD64& r) { if (r >= lo && r < lo + len) r += d; };
    reb(c.Rsp); reb(c.Rbp);
    while (ht_unwind_n < maxd && c.Rip) {
        out[ht_unwind_n] = c.Rip; ht_unwind_n = ht_unwind_n + 1;
        DWORD64 ib = 0;
        PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(c.Rip, &ib, nullptr);
        if (!fn) {
            if (c.Rsp < blo || c.Rsp + 8 > bhi) break;
            c.Rip = *(uint64_t*)c.Rsp; c.Rsp += 8;
        } else {
            if (!ht_frame_ok(ib, fn, c, blo, bhi)) break;
            PVOID hd = nullptr; DWORD64 ef = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, ib, c.Rip, fn, &c, &hd, &ef, nullptr);
        }
        reb(c.Rsp); reb(c.Rbp);
        if (c.Rsp < blo || c.Rsp > bhi) break;
    }
}

static int ht_unwind(CONTEXT& c, uint64_t lo, size_t len, uint64_t* out, int maxd)
{
    ht_unwind_n = 0;
    ht_in_unwind = 1;
    if (__builtin_setjmp(ht_jmp) == 0) ht_unwind_inner(&c, lo, len, out, maxd);
    else st_unwind_faults++;
    ht_in_unwind = 0;
    return ht_unwind_n;
}

struct HtTH { DWORD tid; HANDLE h; };
static HtTH ht_th[64]; static int ht_nth = 0;
static HANDLE ht_handle(DWORD tid)
{
    for (int i = 0; i < ht_nth; i++) if (ht_th[i].tid == tid) return ht_th[i].h;
    HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, tid);
    if (ht_nth < 64) ht_th[ht_nth++] = {tid, h};
    return h;
}

static void ht_sample_h(HANDLE h, DWORD tid, uint16_t roles)
{
    if (!h || tid == GetCurrentThreadId()) return;
    CONTEXT c; memset(&c, 0, sizeof(c)); c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
    if (SuspendThread(h) == (DWORD)-1) return;
    uint64_t t = qpc();
    size_t len = 0; uint64_t lo = 0;
    if (GetThreadContext(h, &c)) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery((void*)c.Rsp, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            uint64_t hi = (uint64_t)mbi.BaseAddress + mbi.RegionSize;
            lo = c.Rsp;
            len = (size_t)std::min<uint64_t>(HT_COPY, hi - lo);
            memcpy(ht_copy, (void*)lo, len);
        }
    } else c.Rip = 0;
    ResumeThread(h);
    if (!c.Rip) return;
    HtSample& s = ht_ring[ht_ring_n % HT_RING];
    s.t = t; s.tid = tid; s.roles = roles;
    if (len) s.depth = (uint16_t)ht_unwind(c, lo, len, s.rip, HT_SD);
    else { s.rip[0] = c.Rip; s.depth = 1; }
    ht_ring_n++;
}
static void ht_sample(DWORD tid, uint16_t roles) { ht_sample_h(ht_handle(tid), tid, roles); }

// ---- every thread halo2.dll started: CPU time per sampler tick ----
struct HtThr { DWORD tid; HANDLE h; uint32_t start; ULONG64 last_cyc; };
constexpr int HT_ALL = 96;
static HtThr ht_all[HT_ALL]; static int ht_nall = 0;
static DWORD ht_skip[4096]; static int ht_nskip = 0;           // threads that aren't halo2's
static std::atomic<bool> ht_reset_req{false};
typedef LONG (NTAPI* NtQIT_t)(HANDLE, ULONG, PVOID, ULONG, PULONG);
static NtQIT_t p_NtQIT = nullptr;
struct HtTick { uint64_t t; uint16_t d[HT_ALL]; };             // CPU cycles >> 14 used by each thread since the previous tick
constexpr int HT_TICKS = 16384;
static HtTick* ht_ticks = nullptr;
static uint64_t ht_tick_n = 0;
static uint64_t ht_tsc0 = 0, ht_q0 = 0;
static int ht_cpu_mode = 0;                                    // 0 = QueryThreadCycleTime, 1 = GetThreadTimes (fallback)
static ULONG64 ht_thread_cpu(HANDLE h, ULONG64 prev)          // in TSC cycles
{
    if (ht_cpu_mode == 0) { ULONG64 c = prev; QueryThreadCycleTime(h, &c); return c; }
    FILETIME a, b, k, u;
    if (!GetThreadTimes(h, &a, &b, &k, &u)) return prev;
    uint64_t t100 = (((uint64_t)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((uint64_t)u.dwHighDateTime << 32) | u.dwLowDateTime);
    extern double ht_tsc_per_ms_fixed;
    return (ULONG64)(double(t100) * ht_tsc_per_ms_fixed / 10000.0);
}
double ht_tsc_per_ms_fixed = 4.0e6;
static double ht_tsc_per_ms()
{
    double ms = tk2ms(qpc() - ht_q0);
    return ms > 200 ? double(__rdtsc() - ht_tsc0) / ms : 4.0e6;
}

static void ht_reset_threads()
{
    for (int i = 0; i < ht_nall; i++) CloseHandle(ht_all[i].h);
    ht_nall = 0; ht_nskip = 0;
}
static void ht_scan_threads()
{
    if (!g_h2base || !p_NtQIT) return;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    DWORD pid = GetCurrentProcessId(), me = GetCurrentThreadId();
    THREADENTRY32 te; te.dwSize = sizeof(te);
    int added = 0;
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID != pid || te.th32ThreadID == me) continue;
        DWORD tid = te.th32ThreadID; bool known = false;
        for (int i = 0; i < ht_nall && !known; i++) known = ht_all[i].tid == tid;
        for (int i = 0; i < ht_nskip && !known; i++) known = ht_skip[i] == tid;
        if (known) continue;
        HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, tid);
        void* start = nullptr;
        if (h) p_NtQIT(h, 9 /*ThreadQuerySetWin32StartAddress*/, &start, sizeof(start), nullptr);
        uint32_t r = h2rva(start);
        if (h && r != 0xFFFFFFFFu && ht_nall < HT_ALL) {
            HtThr& t = ht_all[ht_nall]; t.tid = tid; t.h = h; t.start = r; t.last_cyc = ht_thread_cpu(h, 0);
            ht_nall++; added++;
        } else {
            if (h) CloseHandle(h);
            if (ht_nskip < 4096) ht_skip[ht_nskip++] = tid;
        }
    }
    CloseHandle(snap);
    if (added) {
        char list[400] = ""; size_t o = 0;
        for (int i = ht_nall - added; i < ht_nall && o < sizeof(list) - 32; i++) o += snprintf(list + o, sizeof(list) - o, " %lu@0x%x", (unsigned long)ht_all[i].tid, ht_all[i].start);
        logf("hitch tracer: watching %d halo2 threads (+%d:%s)", ht_nall, added, list);
    }
}

// ---- hitch queue (present hook -> sampler) ----
struct HtHitch { uint64_t t0, t1; uint32_t frame; };
constexpr int HT_HQ = 128;
static HtHitch ht_hq[HT_HQ];
static std::atomic<uint32_t> ht_hq_head{0};

// called from on_present (the game thread presents): close the frame record, detect hitches
static void ht_present(uint64_t t0, uint64_t t1)
{
    if (!g_hitch_cfg) return;
    static uint64_t prev = 0; static double base = 0;
    uint32_t fi = ht_fi.load();
    HtFrame& f = ht_fr[fi % HT_FR];
    f.pres0 = t0; f.pres1 = t1;
    f.game_wait_us = (uint32_t)fa_game_wait.exchange(0); f.lock_wait_us = (uint32_t)fa_lock_wait.exchange(0);
    f.io_us = (uint32_t)fa_io.exchange(0); f.tex_us = (uint32_t)fa_tex.exchange(0);
    f.sh_n = fa_sh_n.exchange(0); f.sh_us = (uint32_t)fa_sh_us.exchange(0);
    f.shp_n = fa_shp_n.exchange(0); f.shp_us = (uint32_t)fa_shp_us.exchange(0);
    f.io_kb = (uint32_t)(fa_io_bytes.exchange(0) >> 10); f.events = fa_events.exchange(0);
    ht_fi.store(fi + 1);
    ht_frame_start(t1);                                          // in case the next frame start isn't seen
    uint64_t p = prev; prev = t1;
    if (!p) return;
    double iv = tk2ms(t1 - p);
    if (base <= 0) base = iv;
    bool gameplay = qpc() - g_last_game_frame.load() < ms2tk(300);
    bool hitch = gameplay && iv > std::max(25.0, 2.2 * base) && iv < 3000.0;
    base = base * 0.97 + 0.03 * std::min(iv, base * 1.5);
    if (hitch) {
        st_hitches++; atomic_max(st_hitch_max_us, (uint64_t)(iv * 1000.0));
        uint32_t h = ht_hq_head.load();
        ht_hq[h % HT_HQ] = {p, t1, fi};
        ht_hq_head.store(h + 1, std::memory_order_release);
    }
}

static FILE* ht_fh = nullptr;
static int ht_dumped = 0;
static void ht_dump(const HtHitch& hz)
{
    if (!ht_fh) {
        wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls\\H2AStutterFix_hitches.csv", g_dir);
        ht_fh = _wfopen(p, L"w");
        if (!ht_fh) return;
        fprintf(ht_fh, "# hitch tracer 2\n"
                       "# H = hitch: id,t_s,frame_ms\n"
                       "# F = game-thread frames up to the hitch: id,rel,start_ms,present_start_ms,present_ms,game_wait_ms,game_lockwait_ms,io_ms,tex_ms,shaders_real_n,shaders_real_ms,shaders_game_n,shaders_game_ms,io_kb,slow_calls (times relative to the previous present)\n"
                       "# C = CPU time of each halo2 thread inside the hitch: id,tid,start_rva,cpu_ms\n"
                       "# J = job / task >= 0.5 ms overlapping the hitch: id,start_ms,dur_ms,tid,kind,pool,rva\n"
                       "# E = slow call / lock event inside the hitch: id,start_ms,dur_ms,tid,roles,api,bytes,what\n"
                       "# S = stack sample inside the hitch: id,at_ms,tid,roles(1 game 2 render 4 io 8 tex 16 lock 32 running),stack top first\n");
    }
    int id = ht_dumped;
    double hm = tk2ms(hz.t1 - hz.t0);
    auto rel = [&](uint64_t t) { return t ? double(int64_t(t - hz.t0)) * 1000.0 / double(s_qpf.QuadPart) : -999.0; };
    fprintf(ht_fh, "H,%d,%.3f,%.2f\n", id, ht_s(hz.t1), hm);
    for (int k = 3; k >= 0; k--) {
        if (hz.frame < (uint32_t)k) continue;
        uint32_t fi = hz.frame - k;
        if (ht_fi.load() - fi >= HT_FR) continue;
        const HtFrame& f = ht_fr[fi % HT_FR];
        fprintf(ht_fh, "F,%d,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%u,%.2f,%u,%.2f,%u,%u\n", id, -k, rel(f.start), rel(f.pres0),
                f.pres1 && f.pres0 ? tk2ms(f.pres1 - f.pres0) : 0.0, f.game_wait_us / 1000.0, f.lock_wait_us / 1000.0, f.io_us / 1000.0,
                f.tex_us / 1000.0, f.sh_n, f.sh_us / 1000.0, f.shp_n, f.shp_us / 1000.0, f.io_kb, f.events);
    }
    // CPU per halo2 thread
    {
        double tpm = ht_tsc_per_ms();
        static uint64_t sum[HT_ALL]; memset(sum, 0, sizeof(sum));
        uint64_t first = ht_tick_n > HT_TICKS ? ht_tick_n - HT_TICKS : 0;
        for (uint64_t k = first; k < ht_tick_n; k++) {
            const HtTick& tk = ht_ticks[k % HT_TICKS];
            if (tk.t <= hz.t0 || tk.t > hz.t1 + ms2tk(1)) continue;
            for (int i = 0; i < ht_nall; i++) sum[i] += tk.d[i];
        }
        for (int i = 0; i < ht_nall; i++) {
            double ms = double(sum[i] << 14) / tpm;
            if (ms >= 0.5) fprintf(ht_fh, "C,%d,%lu,0x%x,%.2f\n", id, (unsigned long)ht_all[i].tid, ht_all[i].start, ms);
        }
    }
    // jobs / tasks
    {
        uint64_t head = ht_jr_head.load(std::memory_order_acquire);
        uint64_t first = head > HT_JR ? head - HT_JR : 0;
        for (uint64_t i = first; i < head; i++) {
            const HtJob& j = ht_jr[i % HT_JR];
            if (__atomic_load_n(&j.seq, __ATOMIC_ACQUIRE) != (uint32_t)(i + 1)) continue;
            if (j.t1 < hz.t0 || j.t0 > hz.t1 || j.t1 - j.t0 < ms2tk(0.5)) continue;
            fprintf(ht_fh, "J,%d,%.2f,%.2f,%lu,%s,%s,0x%x\n", id, rel(j.t0), tk2ms(j.t1 - j.t0), (unsigned long)j.tid, ht_kind_name[j.kind], ht_pool_name(j.pool), j.rva);
        }
    }
    AcquireSRWLockShared(&ht_ev_lock);
    {
        uint64_t first = ht_evr_n > HT_EVR ? ht_evr_n - HT_EVR : 0;
        for (uint64_t k = first; k < ht_evr_n; k++) {
            const HtEvent& e = ht_evr[k % HT_EVR];
            if (e.t1 < hz.t0 || e.t0 > hz.t1) continue;
            fprintf(ht_fh, "E,%d,%.2f,%.2f,%lu,%u,%s,%llu,%s\n", id, rel(e.t0), tk2ms(e.t1 - e.t0), (unsigned long)e.tid, e.roles, e.api, (unsigned long long)e.bytes, e.what);
        }
    }
    ReleaseSRWLockShared(&ht_ev_lock);
    uint64_t first = ht_ring_n > HT_RING ? ht_ring_n - HT_RING : 0;
    char sym[160];
    for (uint64_t k = first; k < ht_ring_n; k++) {
        HtSample& s = ht_ring[k % HT_RING];
        if (s.t < hz.t0 || s.t > hz.t1) continue;
        fprintf(ht_fh, "S,%d,%.2f,%lu,%u", id, tk2ms(s.t - hz.t0), (unsigned long)s.tid, (unsigned)s.roles);
        for (int d = 0; d < s.depth; d++) { symbolize(s.rip[d], sym, sizeof(sym)); fprintf(ht_fh, ",%s", sym); }
        fputc('\n', ht_fh);
    }
    fflush(ht_fh);
    ht_dumped++;
}

static void ht_flush_events()
{
    static FILE* f = nullptr;
    std::vector<HtEvent> v;
    AcquireSRWLockExclusive(&ht_ev_lock); v.swap(*ht_events); ReleaseSRWLockExclusive(&ht_ev_lock);
    if (v.empty()) return;
    if (!f) {
        wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls\\H2AStutterFix_events.csv", g_dir);
        f = _wfopen(p, L"w");
        if (!f) return;
        fprintf(f, "t_s,dur_ms,tid,roles,api,bytes,what\n");
    }
    for (auto& e : v) fprintf(f, "%.4f,%.3f,%lu,%u,%s,%llu,%s\n", ht_s(e.t0), tk2ms(e.t1 - e.t0), (unsigned long)e.tid, e.roles, e.api, (unsigned long long)e.bytes, e.what);
    fflush(f);
}

// running totals per job type / lock site -> H2AStutterFix_jobs.csv (rewritten every 30 s)
static void ht_write_jobs()
{
    struct Row { uint64_t key, n, us, max_us, n4, n16; };
    std::vector<Row> rows;
    for (int i = 0; i < HT_AGG; i++) {
        uint64_t k = ht_agg[i].key.load();
        if (!k) continue;
        Row r{k, ht_agg[i].n.load(), ht_agg[i].us.load(), ht_agg[i].max_us.load(), ht_agg[i].n4.load(), ht_agg[i].n16.load()};
        if (r.n) rows.push_back(r);
    }
    if (rows.empty()) return;
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.us > b.us; });
    wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls\\H2AStutterFix_jobs.csv", g_dir);
    FILE* f = _wfopen(p, L"w");
    if (!f) return;
    fprintf(f, "kind,pool,rva,count,total_ms,avg_us,max_ms,over_4ms,over_16ms\n");
    for (auto& r : rows) {
        int kind = (int)((r.key >> 40) & 0xff), pool = (int)((r.key >> 32) & 0xff);
        fprintf(f, "%s,%s,0x%x,%llu,%.1f,%.1f,%.2f,%llu,%llu\n", kind < 5 ? ht_kind_name[kind] : "?", ht_pool_name(pool), (uint32_t)r.key,
                (unsigned long long)r.n, r.us / 1000.0, double(r.us) / double(r.n), r.max_us / 1000.0, (unsigned long long)r.n4, (unsigned long long)r.n16);
    }
    fclose(f);
}

static DWORD WINAPI ht_sampler(void*)
{
    ht_sampler_tid = GetCurrentThreadId();
    AddVectoredExceptionHandler(1, ht_veh);
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 0x2 /*HIGH_RESOLUTION*/, TIMER_ALL_ACCESS);
    uint32_t tail = 0; uint64_t last_flush = qpc(), last_scan = 0, last_jobs = qpc();
    ht_tsc0 = __rdtsc(); ht_q0 = qpc();
    {   // calibrate the TSC rate, and check per-thread cycle counting works (it doesn't under Wine)
        ULONG64 c0 = 0, c1 = 0; QueryThreadCycleTime(GetCurrentThread(), &c0);
        uint64_t q = qpc(), t = __rdtsc(); while (qpc() - q < ms2tk(20)) {}
        QueryThreadCycleTime(GetCurrentThread(), &c1);
        ht_tsc_per_ms_fixed = double(__rdtsc() - t) / tk2ms(qpc() - q);
        if (c1 - c0 < (ULONG64)(ht_tsc_per_ms_fixed * 5)) ht_cpu_mode = 1;
        logf("hitch tracer: TSC %.0f MHz, thread CPU time via %s", ht_tsc_per_ms_fixed / 1000.0, ht_cpu_mode ? "GetThreadTimes" : "cycle counters");
    }
    static bool run[HT_ALL];
    for (;;) {
        if (timer) { LARGE_INTEGER due; due.QuadPart = -10000; SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE); WaitForSingleObject(timer, 50); }
        else Sleep(1);
        if (ht_reset_req.exchange(false)) { ht_reset_threads(); last_scan = 0; }
        uint64_t now = qpc();
        bool active = now - g_last_game_frame.load() < ms2tk(2000);
        if (active) {
            if (!last_scan || now - last_scan > ms2tk(1000)) { ht_scan_threads(); last_scan = now; }
            // CPU used by every halo2 thread since the last tick
            const uint64_t thr = (uint64_t)(ht_tsc_per_ms() / 8);         // ran >= ~1/8 ms -> worth a stack sample
            HtTick& tk = ht_ticks[ht_tick_n % HT_TICKS];
            tk.t = now;
            for (int i = 0; i < HT_ALL; i++) {
                if (i >= ht_nall) { tk.d[i] = 0; run[i] = false; continue; }
                ULONG64 c = ht_thread_cpu(ht_all[i].h, ht_all[i].last_cyc);
                uint64_t d = c >= ht_all[i].last_cyc ? c - ht_all[i].last_cyc : 0;
                ht_all[i].last_cyc = c;
                tk.d[i] = (uint16_t)std::min<uint64_t>(65535, d >> 14);
                run[i] = d >= thr;
            }
            ht_tick_n++;
            // stack samples: game / render / io threads always, the engine-lock owner, and any halo2 thread that is running
            DWORD done[HT_MAXT + 2]; int nd = 0;
            int n = ht_nt.load();
            DWORD owner = g_lock_cs ? (DWORD)(uintptr_t)g_lock_cs->OwningThread : 0;
            bool owner_done = false;
            for (int i = 0; i < n; i++) {
                DWORD tid = ht_tids[i].load(); uint16_t r = (uint16_t)ht_troles[i].load();
                for (int a = 0; a < ht_nall; a++) if (ht_all[a].tid == tid && run[a]) { r |= R_RUN; break; }
                if (tid == owner) { r |= R_LOCK; owner_done = true; }
                ht_sample(tid, r); done[nd++] = tid;
            }
            if (owner && !owner_done) { ht_sample(owner, R_LOCK | R_RUN); done[nd++] = owner; }
            int extra = 0;
            for (int i = 0; i < ht_nall && extra < 10; i++) {
                if (!run[i]) continue;
                bool dup = false;
                for (int a = 0; a < nd && !dup; a++) dup = done[a] == ht_all[i].tid;
                if (dup) continue;
                ht_sample_h(ht_all[i].h, ht_all[i].tid, R_RUN); extra++;
            }
        }
        uint32_t head = ht_hq_head.load(std::memory_order_acquire);
        if (head - tail > HT_HQ) tail = head - HT_HQ;
        now = qpc();
        while (tail != head) {
            HtHitch hz = ht_hq[tail % HT_HQ];
            if (now < hz.t1 + ms2tk(5)) break;
            tail++;
            if (ht_dumped < 400) ht_dump(hz);
        }
        if (now - last_flush > ms2tk(1000)) { ht_flush_events(); last_flush = now; }
        if (now - last_jobs > ms2tk(30000)) { ht_write_jobs(); last_jobs = now; }
    }
    return 0;
}

static bool ht_started = false;
static bool ht_init_once()
{
    if (!ht_started) {
        ht_started = true;
        ht_t0 = qpc();
        p_NtQIT = (NtQIT_t)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationThread");
        ht_events = new std::vector<HtEvent>();
        g_mods = new std::vector<ModExports>(); g_mods->reserve(512);
        ht_evr = (HtEvent*)VirtualAlloc(nullptr, sizeof(HtEvent) * HT_EVR, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        ht_ring = (HtSample*)VirtualAlloc(nullptr, sizeof(HtSample) * HT_RING, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        ht_copy = (uint8_t*)VirtualAlloc(nullptr, HT_COPY + HT_COPYPAD, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        ht_ticks = (HtTick*)VirtualAlloc(nullptr, sizeof(HtTick) * HT_TICKS, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        ht_jr = (HtJob*)VirtualAlloc(nullptr, sizeof(HtJob) * HT_JR, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        ht_agg = (HtAgg*)VirtualAlloc(nullptr, sizeof(HtAgg) * HT_AGG, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);   // zeroed = empty
        if (!ht_evr || !ht_ring || !ht_copy || !ht_ticks || !ht_jr || !ht_agg) { g_hitch_cfg = 0; logf("hitch tracer: out of memory - off"); return false; }
        if (HANDLE th = CreateThread(nullptr, 0, ht_sampler, nullptr, 0, nullptr)) { SetThreadPriority(th, THREAD_PRIORITY_HIGHEST); CloseHandle(th); }
    }
    return g_hitch_cfg != 0;
}
static void ht_install(uint8_t* base)
{
    if (!g_hitch_cfg || !ht_init_once()) return;
    ht_reset_req = true;                        // new halo2.dll instance: rescan its threads
    // halo2.dll's own calls
    int n = 0;
#define HOOK(dll, fn) if (void* o = iat_hook(base, dll, #fn, (void*)&hk_##fn)) { o_##fn = (fn##_t)o; n++; }
    HOOK("KERNEL32.dll", ReadFile) HOOK("KERNEL32.dll", GetOverlappedResult) HOOK("KERNEL32.dll", CreateFileW)
    HOOK("KERNEL32.dll", WaitForSingleObject) HOOK("KERNEL32.dll", WaitForSingleObjectEx) HOOK("KERNEL32.dll", WaitForMultipleObjects)
    HOOK("KERNEL32.dll", SleepConditionVariableCS) HOOK("KERNEL32.dll", Sleep)
    HOOK("KERNEL32.dll", EnterCriticalSection) HOOK("KERNEL32.dll", LeaveCriticalSection)
    HOOK("api-ms-win-crt-stdio-l1-1-0.dll", fopen) HOOK("api-ms-win-crt-stdio-l1-1-0.dll", fread)
#undef HOOK
    if (void* o = delay_iat_hook(base, "d3dx11_43.dll", "D3DX11CreateTextureFromMemory", (void*)&hk_D3DX11CreateTextureFromMemory)) { o_D3DX_thunk = o; n++; }
    bool jobs = ht_patch_jobs(base);
    logf("hitch tracer 2: on (%d halo2 imports hooked, job/task timing %s, engine lock %s) - writing H2AStutterFix_hitches.csv / _events.csv / _jobs.csv",
         n, jobs ? "on" : "unavailable", g_lock_cs ? "tracked" : "not found");
}

#ifdef HT_TEST
// ---- self test (Wine): fake "halo2" code region with the two patched call sites ----
static std::atomic<uint64_t> tst_jobs{0}, tst_tasks{0};
static void tst_spin(double ms) { uint64_t e = qpc() + ms2tk(ms); while (qpc() < e) {} }
static void tst_job_body(void* job, void*, void*, void*) { tst_jobs++; if ((tst_jobs & 63) == 0) tst_spin(0.6); }
static void tst_task_body(void* obj, void*, void*, void*) { tst_tasks++; if ((tst_tasks & 127) == 0) tst_spin(1.2); }
static uint8_t* tst_base = nullptr;
static volatile bool tst_stop = false;
static CRITICAL_SECTION tst_cs;
static DWORD WINAPI tst_worker(void* arg)
{
    int idx = (int)(intptr_t)arg;
    void* sys = *(void**)(tst_base + 0x1a24fe8);
    static void* jvt[4]; static void* tvt[4];
    jvt[1] = tst_base + 0x500000; tvt[2] = tst_base + 0x500010;
    void* job[2] = {jvt, nullptr}; void* task[2] = {tvt, nullptr}; void* arr[1] = {task};
    auto jf = (void (*)(void*, void*))(tst_base + 0xa8110);
    auto tf = (void (*)(void**))(tst_base + 0x2b6a20);
    uint64_t k = 0;
    while (!tst_stop) {
        jf(sys, job); tf(arr);
        if (idx == 0 && (++k % 2000) == 0) { hk_EnterCriticalSection(&tst_cs); hk_EnterCriticalSection(&tst_cs); tst_spin(4.5); hk_LeaveCriticalSection(&tst_cs); hk_LeaveCriticalSection(&tst_cs); }
        if (idx == 1 && (++k % 1500) == 0) { hk_EnterCriticalSection(&tst_cs); hk_LeaveCriticalSection(&tst_cs); }
    }
    return 0;
}
extern "C" __declspec(dllexport) int ht_selftest()
{
    g_hitch_cfg = 1;
    const size_t size = 0x2000000;
    tst_base = (uint8_t*)VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    uint8_t* b = tst_base;
    // job executor stand-in at +0xA8110: push rdi; sub rsp,20h; mov rax,[rdx]; nops; mov rdi,rcx; mov rcx,rdx; call [rax+8]; add rsp,20h; pop rdi; ret
    const uint8_t jf_pre[] = {0x57, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x02};
    memcpy(b + 0xa8110, jf_pre, sizeof(jf_pre)); memset(b + 0xa8118, 0x90, 0xa8121 - 0xa8118);
    const uint8_t jf_post[] = {0x48, 0x8b, 0xf9, 0x48, 0x8b, 0xca, 0xff, 0x50, 0x08, 0x48, 0x83, 0xc4, 0x20, 0x5f, 0xc3};
    memcpy(b + 0xa8121, jf_post, sizeof(jf_post));
    // task loop stand-in at +0x2B6A20: push r12; sub rsp,20h; mov rax,rcx; xor r12d,r12d; nops; mov rcx,[rax+r12*8]; mov rax,[rcx]; call [rax+10h]; add rsp,20h; pop r12; ret
    const uint8_t tf_pre[] = {0x41, 0x54, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xc1, 0x45, 0x33, 0xe4};
    memcpy(b + 0x2b6a20, tf_pre, sizeof(tf_pre));
    const uint8_t tf_post[] = {0x4a, 0x8b, 0x0c, 0xe0, 0x48, 0x8b, 0x01, 0xff, 0x50, 0x10, 0x48, 0x83, 0xc4, 0x20, 0x41, 0x5c, 0xc3};
    memcpy(b + 0x2b6a2c, tf_post, sizeof(tf_post));
    // thunks: job / task bodies and thread start (so they count as halo2 code)
    auto thunk = [&](uint32_t at, void* to) { b[at] = 0xFF; b[at + 1] = 0x25; *(uint32_t*)(b + at + 2) = 0; *(void**)(b + at + 6) = to; };
    thunk(0x500000, (void*)&tst_job_body); thunk(0x500010, (void*)&tst_task_body); thunk(0xa3000, (void*)&tst_worker);
    static int fake_sys; *(void**)(b + 0x1a24fe8) = &fake_sys;
    FlushInstructionCache(GetCurrentProcess(), b, size);
    InitializeCriticalSection(&tst_cs);

    if (!ht_init_once()) return 1;
    g_h2size = size; g_h2base = b; ht_reset_req = true;
    g_lock_cs = &tst_cs;
    o_EnterCriticalSection = EnterCriticalSection; o_LeaveCriticalSection = LeaveCriticalSection;
    ht_mark(R_GAME);
    HANDLE th[4];
    for (int i = 0; i < 4; i++) th[i] = CreateThread(nullptr, 0, (LPTHREAD_START_ROUTINE)(b + 0xa3000), (void*)(intptr_t)i, 0, nullptr);
    Sleep(300);
    uint64_t j0 = tst_jobs, t0 = tst_tasks;
    bool ok = ht_patch_jobs(b);
    printf("patch: %s (jobs so far %llu, tasks %llu)\n", ok ? "ok" : "FAILED", (unsigned long long)j0, (unsigned long long)t0);
    // fake game thread: 120 frames of 8 ms with one 70 ms hitch
    for (int f = 0; f < 240; f++) {
        uint64_t s = qpc(); g_last_game_frame = s; ht_frame_start(s);
        Sleep(f == 150 ? 70 : 8);
        uint64_t p0 = qpc(); ht_present(p0, qpc());
    }
    Sleep(100);
    tst_stop = true;
    WaitForMultipleObjects(4, th, TRUE, 5000);
    ht_write_jobs(); ht_flush_events();
    printf("jobs %llu tasks %llu, hitches %u, unwind faults %u, threads watched %d, samples %llu\n", (unsigned long long)tst_jobs.load(), (unsigned long long)tst_tasks.load(),
           st_hitches.load(), st_unwind_faults.load(), ht_nall, (unsigned long long)ht_ring_n);
    uint64_t hooked = 0;
    for (int i = 0; i < HT_AGG; i++) if (ht_agg[i].key.load()) { uint64_t k = ht_agg[i].key; if (((k >> 40) & 0xff) <= 1) hooked += ht_agg[i].n; }
    printf("job+task calls seen by hooks: %llu\n", (unsigned long long)hooked);
    return ok ? 0 : 2;
}
#endif
