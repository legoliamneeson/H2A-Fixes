// MCCAudioTuner.exe — Sleek, ReShade-free 2-column in-game floating HUD tuner for Halo MCC Spatial & Raytraced Audio.
// Press [F9] in-game to pop up right over Halo MCC; press [F9] or [Esc] to dismiss straight back to the game!
// Zero DirectX/swapchain hooks, zero ReShade dependency, live ~200 ms INI hot-reload + real-time telemetry bars.

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include "mcc_ray_telemetry.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "dwmapi.lib")

namespace {

constexpr wchar_t kWndClass[] = L"MCCAudioTunerWnd";
constexpr UINT_PTR kTimerTelem = 1;
constexpr UINT_PTR kTimerSave  = 2;
constexpr UINT WM_APP_TOGGLE = WM_APP + 42;
constexpr int kWndW = 948;
constexpr int kWndH = 556;

enum CtrlId {
    ID_BTN_CLOSE = 100,
    ID_CHK_ENABLED = 101,
    ID_BTN_PRESET_BALANCED = 110,
    ID_BTN_PRESET_CINEMATIC = 111,
    ID_BTN_PRESET_COMPETITIVE = 112,
    ID_BTN_PRESET_OFF = 113,
    ID_BTN_SPK_HT = 120,
    ID_BTN_SPK_SOUNDBAR = 121,
    ID_BTN_SPK_HP = 122,
    ID_BTN_SPK_REF = 123,
    ID_BTN_MIX_CRISP = 130,
    ID_BTN_MIX_REF = 131,
    ID_BTN_MIX_THEATER = 132,
    ID_BTN_MIX_BRIGHT = 133,
    ID_CMB_OUTPUT = 140,
    ID_SLD_BASE = 200,
    ID_VAL_BASE = 300,
};

struct SliderSpec {
    const wchar_t *label;
    const wchar_t *ini_sec;
    const wchar_t *ini_key;
    int   min_i;
    int   max_i;
    float scale;
    int   is_int;
    const wchar_t *fmt;
    float def_val;
};

static const SliderSpec kSliders[] = {
    // [RayAudio] Acoustics (0..8) — Left Column
    { L"Occlusion Strength",           L"RayAudio",   L"OcclusionStrength",      0, 150, 0.01f, 0, L"%.2f",    1.00f },
    { L"Wall Floor (lower = deeper)",  L"RayAudio",   L"OcclusionMinGain",       2,  45, 0.01f, 0, L"%.2f",    0.14f },
    { L"Material Transmission",        L"RayAudio",   L"TransmissionStrength",   0, 100, 0.01f, 0, L"%.2f",    1.00f },
    { L"Doorway Diffraction",          L"RayAudio",   L"DiffractionStrength",    0, 150, 0.01f, 0, L"%.2f",    0.85f },
    { L"Overhead Ceiling Reflections", L"RayAudio",   L"CeilingReflectionsGain", 0, 250, 0.01f, 0, L"%.2f",    1.35f },
    { L"Geometry Late Reverb (RT60)",  L"RayAudio",   L"LateReverbGain",         0, 250, 0.01f, 0, L"%.2f",    1.00f },
    { L"Ray Budget (rays/tick)",       L"RayAudio",   L"RayBudget",              1,  16, 64.0f, 1, L"%d",      512.0f },
    { L"Reflection Bounces",           L"RayAudio",   L"NumBounces",             1,   6,  1.0f, 1, L"%d",      3.0f },
    { L"Occlusion Samples",            L"RayAudio",   L"OcclusionSamples",       4,  24,  1.0f, 1, L"%d",      16.0f },
    // [SpeakerMix] Speaker / Headphone Mix (9..14) — Right Column Top
    { L"3D Object Volume (dB)",        L"SpeakerMix", L"DynamicObjectGainDb",  -60,  60, 0.10f, 0, L"%+.1f dB", 0.50f },
    { L"Overhead / Height Vol (dB)",   L"SpeakerMix", L"HeightBedGainDb",      -60,  60, 0.10f, 0, L"%+.1f dB", 1.00f },
    { L"7.1 Bed Volume (dB)",          L"SpeakerMix", L"SpatialBedGainDb",     -60,  60, 0.10f, 0, L"%+.1f dB", 0.00f },
    { L"Speaker Directionality",       L"SpeakerMix", L"Directionality",        50, 150, 0.01f, 0, L"%.2f",    1.10f },
    { L"Overhead Elevation Lift",      L"SpeakerMix", L"ElevationLift",          0, 150, 0.01f, 0, L"%.2f",    1.10f },
    { L"Turn Smoothing (ms)",          L"SpeakerMix", L"TurnSmoothingMs",       10,  80, 1.00f, 1, L"%d ms",   28.0f },
    // [Mixing] Clarity & Reverb Mix (15..19) — Right Column Bottom
    { L"HF Clarity / Air (Unmuffle)",  L"Mixing",     L"HighFreqClarity",       50, 150, 0.01f, 0, L"%.2f",    1.18f },
    { L"Wall Muffle Cutoff (Hz)",      L"Mixing",     L"WallLpfCutoffHz",        7,  40, 100.f, 1, L"%d Hz",   2200.0f },
    { L"Reverb Tone / Air",            L"Mixing",     L"ReverbDamping",         20, 100, 0.01f, 0, L"%.2f",    0.85f },
    { L"Overhead Reverb Mix",          L"Mixing",     L"OverheadReverbMix",      0, 150, 0.01f, 0, L"%.2f",    0.80f },
    { L"Direct Voice Presence",        L"Mixing",     L"DirectPresence",        70, 130, 0.01f, 0, L"%.2f",    1.08f },
};
constexpr int kRayStart = 0,  kRayCount = 9;
constexpr int kSpkStart = 9,  kSpkCount = 6;
constexpr int kMixStart = 15, kMixCount = 5;
constexpr int kNumSliders = (int)(sizeof(kSliders) / sizeof(kSliders[0]));

static HWND g_hwnd = nullptr;
static HWND g_game_hwnd = nullptr;
static HWND g_lbl_status = nullptr;
static HWND g_lbl_meters = nullptr;
static HWND g_chk_enabled = nullptr;
static HWND g_cmb_output = nullptr;
static HWND g_sliders[kNumSliders]{};
static HWND g_vals[kNumSliders]{};

static HFONT  g_font = nullptr;
static HFONT  g_font_bold = nullptr;
static HFONT  g_font_title = nullptr;
static HBRUSH g_br_bg = nullptr;
static HBRUSH g_br_hdr = nullptr;

static wchar_t g_ini_path[MAX_PATH]{};
static bool g_loading_ui = false;
static bool g_dirty_save = false;

static HANDLE g_telem_map = nullptr;
static const MccRayTelemetry *g_telem = nullptr;
static DWORD  g_mcc_pid = 0;
static float g_bar_occ = 0.0f;
static float g_bar_indoor = 0.0f;

static bool file_exists(const wchar_t *p) {
    DWORD a = GetFileAttributesW(p);
    return (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY));
}

static void resolve_ini_path() {
    HANDLE hm = OpenFileMappingW(FILE_MAP_READ, FALSE, MCC_RAY_TELEMETRY_MAP_NAME);
    if (hm) {
        const MccRayTelemetry *t = (const MccRayTelemetry *)MapViewOfFile(hm, FILE_MAP_READ, 0, 0, sizeof(MccRayTelemetry));
        if (t && t->magic == MCC_RAY_TELEMETRY_MAGIC && t->ini_path[0] && file_exists(t->ini_path)) {
            wcsncpy_s(g_ini_path, t->ini_path, _TRUNCATE);
            UnmapViewOfFile(t);
            CloseHandle(hm);
            return;
        }
        if (t) UnmapViewOfFile(t);
        CloseHandle(hm);
    }
    wchar_t dir[MAX_PATH]{};
    GetModuleFileNameW(nullptr, dir, MAX_PATH);
    wchar_t *sl = wcsrchr(dir, L'\\');
    if (sl) *sl = 0;
    wchar_t cand[MAX_PATH]{};
    _snwprintf_s(cand, MAX_PATH, _TRUNCATE, L"%s\\MCCSpatialAudio.ini", dir);
    if (file_exists(cand)) {
        wcsncpy_s(g_ini_path, cand, _TRUNCATE);
        return;
    }
    const wchar_t *fallback = L"F:\\SteamLibrary\\steamapps\\common\\Halo The Master Chief Collection\\MCC\\Binaries\\Win64\\MCCSpatialAudio.ini";
    if (file_exists(fallback)) {
        wcsncpy_s(g_ini_path, fallback, _TRUNCATE);
        return;
    }
    wcsncpy_s(g_ini_path, cand, _TRUNCATE);
}

static void update_slider_label(int idx) {
    int pos = (int)SendMessageW(g_sliders[idx], TBM_GETPOS, 0, 0);
    wchar_t buf[64]{};
    if (kSliders[idx].is_int) {
        _snwprintf_s(buf, 64, _TRUNCATE, kSliders[idx].fmt, (int)lroundf((float)pos * kSliders[idx].scale));
    } else {
        _snwprintf_s(buf, 64, _TRUNCATE, kSliders[idx].fmt, (float)pos * kSliders[idx].scale);
    }
    SetWindowTextW(g_vals[idx], buf);
}

static void load_ini_to_ui() {
    g_loading_ui = true;
    int en = (int)GetPrivateProfileIntW(L"RayAudio", L"Enabled", 1, g_ini_path);
    SendMessageW(g_chk_enabled, BM_SETCHECK, en ? BST_CHECKED : BST_UNCHECKED, 0);

    for (int i = 0; i < kNumSliders; ++i) {
        wchar_t buf[64]{};
        GetPrivateProfileStringW(kSliders[i].ini_sec, kSliders[i].ini_key, L"", buf, 64, g_ini_path);
        float val = kSliders[i].def_val;
        if (buf[0]) {
            wchar_t *end = nullptr;
            double d = wcstod(buf, &end);
            if (end != buf) val = (float)d;
        }
        int pos = (int)lroundf(val / kSliders[i].scale);
        pos = std::clamp(pos, kSliders[i].min_i, kSliders[i].max_i);
        SendMessageW(g_sliders[i], TBM_SETPOS, TRUE, pos);
        update_slider_label(i);
    }

    wchar_t mode[64]{};
    GetPrivateProfileStringW(L"Audio", L"OutputMode", L"Auto", mode, 64, g_ini_path);
    int sel = 0;
    if (_wcsicmp(mode, L"HomeTheater") == 0) sel = 1;
    else if (_wcsicmp(mode, L"Headphones") == 0) sel = 2;
    else if (_wcsicmp(mode, L"SteamHRTF") == 0) sel = 3;
    SendMessageW(g_cmb_output, CB_SETCURSEL, sel, 0);

    g_loading_ui = false;
}

static void save_ui_to_ini() {
    if (!g_ini_path[0]) return;
    int en = (SendMessageW(g_chk_enabled, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
    WritePrivateProfileStringW(L"RayAudio", L"Enabled", en ? L"1" : L"0", g_ini_path);

    for (int i = 0; i < kNumSliders; ++i) {
        int pos = (int)SendMessageW(g_sliders[i], TBM_GETPOS, 0, 0);
        wchar_t buf[64]{};
        if (kSliders[i].is_int) {
            _snwprintf_s(buf, 64, _TRUNCATE, L"%d", (int)lroundf((float)pos * kSliders[i].scale));
        } else {
            _snwprintf_s(buf, 64, _TRUNCATE, L"%.2f", (float)pos * kSliders[i].scale);
        }
        WritePrivateProfileStringW(kSliders[i].ini_sec, kSliders[i].ini_key, buf, g_ini_path);
    }

    int sel = (int)SendMessageW(g_cmb_output, CB_GETCURSEL, 0, 0);
    const wchar_t *modes[] = { L"Auto", L"HomeTheater", L"Headphones", L"SteamHRTF" };
    if (sel >= 0 && sel < 4) {
        WritePrivateProfileStringW(L"Audio", L"OutputMode", modes[sel], g_ini_path);
    }
    WritePrivateProfileStringW(nullptr, nullptr, nullptr, g_ini_path);
}

static void schedule_save() {
    if (g_loading_ui) return;
    g_dirty_save = true;
    SetTimer(g_hwnd, kTimerSave, 50, nullptr);
}

static void apply_group(int start, const float *vals, int count) {
    g_loading_ui = true;
    for (int i = 0; i < count; ++i) {
        int si = start + i;
        int pos = std::clamp((int)lroundf(vals[i] / kSliders[si].scale), kSliders[si].min_i, kSliders[si].max_i);
        SendMessageW(g_sliders[si], TBM_SETPOS, TRUE, pos);
        update_slider_label(si);
    }
    g_loading_ui = false;
    save_ui_to_ini();
}

static void apply_ray_preset(int en, float occ, float min_g, float trans, float diff, float ceil_g, float rev_g) {
    g_loading_ui = true;
    SendMessageW(g_chk_enabled, BM_SETCHECK, en ? BST_CHECKED : BST_UNCHECKED, 0);
    g_loading_ui = false;
    float vals[6] = { occ, min_g, trans, diff, ceil_g, rev_g };
    apply_group(kRayStart, vals, 6);
}

static void apply_spk_preset(float dyn_db, float h_db, float bed_db, float dir, float lift, float smooth_ms) {
    float vals[6] = { dyn_db, h_db, bed_db, dir, lift, smooth_ms };
    apply_group(kSpkStart, vals, 6);
}

static void apply_mix_preset(float hf, float lpf_hz, float tone, float ovh_mix, float pres) {
    float vals[5] = { hf, lpf_hz, tone, ovh_mix, pres };
    apply_group(kMixStart, vals, 5);
}

static void hide_and_return_to_game() {
    if (g_dirty_save) { g_dirty_save = false; save_ui_to_ini(); }
    ShowWindow(g_hwnd, SW_HIDE);
    if (g_game_hwnd && IsWindow(g_game_hwnd)) {
        SetForegroundWindow(g_game_hwnd);
    }
}

static void show_overlay(HWND caller_game_hwnd) {
    if (caller_game_hwnd && IsWindow(caller_game_hwnd) && caller_game_hwnd != g_hwnd) {
        g_game_hwnd = caller_game_hwnd;
    }
    load_ini_to_ui();
    ClipCursor(nullptr);
    SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    ShowWindow(g_hwnd, SW_SHOW);
    SetForegroundWindow(g_hwnd);
}

static void poll_telemetry() {
    if (!g_telem) {
        g_telem_map = OpenFileMappingW(FILE_MAP_READ, FALSE, MCC_RAY_TELEMETRY_MAP_NAME);
        if (g_telem_map) {
            g_telem = (const MccRayTelemetry *)MapViewOfFile(g_telem_map, FILE_MAP_READ, 0, 0, sizeof(MccRayTelemetry));
        }
    }
    ULONGLONG now = GetTickCount64();
    bool live = (g_telem && g_telem->magic == MCC_RAY_TELEMETRY_MAGIC &&
                 g_telem->heartbeat_ms > 0 && (now - g_telem->heartbeat_ms) < 2500);

    if (live && g_telem->pid != 0) {
        g_mcc_pid = g_telem->pid;
    } else if (g_mcc_pid != 0) {
        // MCC was running and has now exited (or cleared telemetry): auto-exit tuner immediately
        // so Steam never hangs on "Stopping" waiting for a child process!
        bool still_alive = false;
        HANDLE hp = OpenProcess(SYNCHRONIZE, FALSE, g_mcc_pid);
        if (hp) {
            still_alive = (WaitForSingleObject(hp, 0) == WAIT_TIMEOUT);
            CloseHandle(hp);
        }
        if (!still_alive || (g_telem && g_telem->heartbeat_ms == 0)) {
            DestroyWindow(g_hwnd);
            return;
        }
    }

    wchar_t sbuf[256]{};
    wchar_t mbuf[256]{};
    if (live) {
        if (g_telem->ini_path[0] && _wcsicmp(g_telem->ini_path, g_ini_path) != 0 && file_exists(g_telem->ini_path)) {
            wcsncpy_s(g_ini_path, g_telem->ini_path, _TRUNCATE);
        }
        wchar_t gname[64]{}, mname[128]{};
        MultiByteToWideChar(CP_UTF8, 0, g_telem->game_name, -1, gname, 64);
        MultiByteToWideChar(CP_UTF8, 0, g_telem->map_name[0] ? g_telem->map_name : "(menu)", -1, mname, 128);
        const wchar_t *state = g_telem->f8_bypass ? L"F8 BYPASSED" :
                               (!g_telem->enabled ? L"DISABLED" :
                                (g_telem->scene_ready ? L"LIVE" : L"LOADING"));
        _snwprintf_s(sbuf, 256, _TRUNCATE, L"%s  |  %s  |  %s  |  %s  |  Active Voices: %d",
                     state, gname, mname, g_telem->use_embree ? L"Intel Embree" : L"BVH", g_telem->active_voices);
        g_bar_occ = std::clamp(1.0f - g_telem->avg_occlusion, 0.0f, 1.0f);
        g_bar_indoor = std::clamp(1.0f - g_telem->sky_open, 0.0f, 1.0f);
        _snwprintf_s(mbuf, 256, _TRUNCATE,
                     L"Blocked: %d%% (peak %d%%)   |   Indoor: %d%%   |   RT60: %.2fs   |   Ceil Refl: %d%%",
                     (int)lroundf(g_bar_occ * 100.0f),
                     (int)lroundf((1.0f - g_telem->min_occlusion) * 100.0f),
                     (int)lroundf(g_bar_indoor * 100.0f),
                     g_telem->avg_rt60,
                     (int)lroundf(g_telem->avg_ceil_gain * 100.0f));
    } else {
        g_bar_occ = 0.0f;
        g_bar_indoor = 0.0f;
        wcscpy_s(sbuf, L"Waiting for Halo MCC...  (All changes save live to MCCSpatialAudio.ini)");
        wcscpy_s(mbuf, L"[F9] Toggle Overlay   |   [F8] Instant A/B Bypass   |   [Esc] Return to Game");
    }
    SetWindowTextW(g_lbl_status, sbuf);
    SetWindowTextW(g_lbl_meters, mbuf);
    RECT bar_rc{ 16, 84, kWndW - 16, 102 };
    InvalidateRect(g_hwnd, &bar_rc, FALSE);
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_font = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        g_font_bold = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        g_font_title = CreateFontW(-15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        g_br_bg  = CreateSolidBrush(RGB(20, 23, 30));
        g_br_hdr = CreateSolidBrush(RGB(28, 33, 44));

        auto mk = [&](const wchar_t *cls, const wchar_t *txt, DWORD st, int x, int y, int w, int h, int id, HFONT f) {
            HWND c = CreateWindowExW(0, cls, txt, WS_CHILD | WS_VISIBLE | st,
                                     x, y, w, h, hwnd, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
            SendMessageW(c, WM_SETFONT, (WPARAM)f, TRUE);
            return c;
        };

        auto add_slider_row = [&](int idx, int col_x, int y) {
            mk(L"STATIC", kSliders[idx].label, SS_LEFT, col_x, y + 4, 185, 18, 0, g_font);
            g_sliders[idx] = CreateWindowExW(0, TRACKBAR_CLASSW, L"",
                                             WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
                                             col_x + 188, y, 196, 22, hwnd, (HMENU)(INT_PTR)(ID_SLD_BASE + idx),
                                             GetModuleHandleW(nullptr), nullptr);
            SendMessageW(g_sliders[idx], TBM_SETRANGE, TRUE, MAKELPARAM(kSliders[idx].min_i, kSliders[idx].max_i));
            g_vals[idx] = mk(L"STATIC", L"0.00", SS_RIGHT, col_x + 388, y + 4, 58, 18, ID_VAL_BASE + idx, g_font_bold);
        };

        // Top frameless HUD header
        mk(L"STATIC", L"MCC Spatial & Raytraced Audio Console   [F9 / F10 / Esc to close]", SS_LEFT, 16, 10, 640, 22, 0, g_font_title);
        mk(L"BUTTON", L"X", BS_PUSHBUTTON, kWndW - 42, 7, 26, 24, ID_BTN_CLOSE, g_font_bold);

        // Status + live telemetry meters
        g_lbl_status = mk(L"STATIC", L"Connecting...", SS_LEFT, 16, 44, kWndW - 32, 18, 0, g_font_bold);
        g_lbl_meters = mk(L"STATIC", L"", SS_LEFT, 16, 63, kWndW - 32, 18, 0, g_font);

        // ==================== LEFT COLUMN: RAYTRACED ACOUSTICS ====================
        const int lx = 16;
        int ly = 110;
        mk(L"STATIC", L"RAYTRACED ACOUSTICS  (Live Hot-Reload)", SS_LEFT, lx, ly, 300, 18, 0, g_font_bold);
        ly += 22;
        mk(L"BUTTON", L"Balanced (AAA)", BS_PUSHBUTTON, lx,       ly, 110, 25, ID_BTN_PRESET_BALANCED,    g_font_bold);
        mk(L"BUTTON", L"Cinematic",      BS_PUSHBUTTON, lx + 114, ly, 104, 25, ID_BTN_PRESET_CINEMATIC,   g_font);
        mk(L"BUTTON", L"Competitive",    BS_PUSHBUTTON, lx + 222, ly, 108, 25, ID_BTN_PRESET_COMPETITIVE, g_font);
        mk(L"BUTTON", L"Off (A/B)",      BS_PUSHBUTTON, lx + 334, ly, 112, 25, ID_BTN_PRESET_OFF,         g_font);
        ly += 31;

        g_chk_enabled = mk(L"BUTTON", L"Enable Raytraced Acoustics", BS_AUTOCHECKBOX, lx, ly, 220, 22, ID_CHK_ENABLED, g_font_bold);
        mk(L"STATIC", L"[F8] Instant A/B Bypass", SS_RIGHT, lx + 250, ly + 2, 196, 18, 0, g_font);
        ly += 28;

        for (int i = kRayStart; i < kRayStart + kRayCount; ++i) {
            add_slider_row(i, lx, ly);
            ly += 28;
        }

        // Output Mode selector at bottom of Left Column
        ly += 14;
        mk(L"STATIC", L"Output Mode (restart game):", SS_LEFT, lx, ly + 4, 175, 18, 0, g_font_bold);
        g_cmb_output = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, lx + 178, ly, 268, 120, ID_CMB_OUTPUT, g_font);
        SendMessageW(g_cmb_output, CB_ADDSTRING, 0, (LPARAM)L"Auto (Atmos Headphones / Home Theater)");
        SendMessageW(g_cmb_output, CB_ADDSTRING, 0, (LPARAM)L"HomeTheater (Dolby Atmos 7.1.4)");
        SendMessageW(g_cmb_output, CB_ADDSTRING, 0, (LPARAM)L"Headphones (Dolby Atmos for Headphones)");
        SendMessageW(g_cmb_output, CB_ADDSTRING, 0, (LPARAM)L"SteamHRTF (Valve Steam Audio Binaural)");

        // ==================== RIGHT COLUMN: SPEAKER/HEADPHONE + CLARITY MIX ====================
        const int rx = 486;
        int ry = 110;
        mk(L"STATIC", L"SPEAKER / HEADPHONE MIX  (GoWR-Style, Live)", SS_LEFT, rx, ry, 360, 18, 0, g_font_bold);
        ry += 22;
        mk(L"BUTTON", L"Home Theater",  BS_PUSHBUTTON, rx,       ry, 110, 25, ID_BTN_SPK_HT,       g_font_bold);
        mk(L"BUTTON", L"Soundbar",      BS_PUSHBUTTON, rx + 114, ry, 104, 25, ID_BTN_SPK_SOUNDBAR, g_font);
        mk(L"BUTTON", L"Headphones",    BS_PUSHBUTTON, rx + 222, ry, 108, 25, ID_BTN_SPK_HP,       g_font);
        mk(L"BUTTON", L"Flat (0 dB)",   BS_PUSHBUTTON, rx + 334, ry, 112, 25, ID_BTN_SPK_REF,      g_font);
        ry += 31;

        for (int i = kSpkStart; i < kSpkStart + kSpkCount; ++i) {
            add_slider_row(i, rx, ry);
            ry += 26;
        }

        ry += 10;
        mk(L"STATIC", L"CLARITY & REVERB MIX  (Live Hot-Reload)", SS_LEFT, rx, ry, 340, 18, 0, g_font_bold);
        ry += 22;
        mk(L"BUTTON", L"Crisp / Clear", BS_PUSHBUTTON, rx,       ry, 110, 25, ID_BTN_MIX_CRISP,   g_font_bold);
        mk(L"BUTTON", L"Reference",     BS_PUSHBUTTON, rx + 114, ry, 104, 25, ID_BTN_MIX_REF,     g_font);
        mk(L"BUTTON", L"Theater Warm",  BS_PUSHBUTTON, rx + 222, ry, 108, 25, ID_BTN_MIX_THEATER, g_font);
        mk(L"BUTTON", L"Competitive",   BS_PUSHBUTTON, rx + 334, ry, 112, 25, ID_BTN_MIX_BRIGHT,  g_font);
        ry += 31;

        for (int i = kMixStart; i < kMixStart + kMixCount; ++i) {
            add_slider_row(i, rx, ry);
            ry += 26;
        }

        load_ini_to_ui();
        poll_telemetry();
        SetTimer(hwnd, kTimerTelem, 120, nullptr);
        return 0;
    }

    case WM_APP_TOGGLE: {
        HWND caller = (HWND)wp;
        if (IsWindowVisible(hwnd)) hide_and_return_to_game();
        else show_overlay(caller);
        return 0;
    }

    case WM_NCHITTEST: {
        POINT pt{ (short)LOWORD(lp), (short)HIWORD(lp) };
        ScreenToClient(hwnd, &pt);
        if (pt.y >= 0 && pt.y < 38 && pt.x < kWndW - 48) return HTCAPTION;
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, g_br_bg);

        RECT hdr{ 0, 0, rc.right, 38 };
        FillRect(hdc, &hdr, g_br_hdr);

        // Vertical column divider
        RECT div{ 472, 110, 473, rc.bottom - 16 };
        HBRUSH br_div = CreateSolidBrush(RGB(44, 52, 68));
        FillRect(hdc, &div, br_div);
        DeleteObject(br_div);

        // Subtle accent border
        HBRUSH br_border = CreateSolidBrush(RGB(65, 132, 228));
        FrameRect(hdc, &rc, br_border);
        DeleteObject(br_border);

        auto draw_bar = [&](int x, int y, int w, int h, float frac, COLORREF fill_col) {
            RECT bg{ x, y, x + w, y + h };
            HBRUSH bbg = CreateSolidBrush(RGB(36, 42, 54));
            FillRect(hdc, &bg, bbg);
            DeleteObject(bbg);
            int fw = (int)lroundf((float)w * std::clamp(frac, 0.0f, 1.0f));
            if (fw > 0) {
                RECT fg{ x, y, x + fw, y + h };
                HBRUSH bfg = CreateSolidBrush(fill_col);
                FillRect(hdc, &fg, bfg);
                DeleteObject(bfg);
            }
        };
        draw_bar(16,  86, 446, 10, g_bar_occ,    RGB(240, 136, 62));
        draw_bar(486, 86, 446, 10, g_bar_indoor, RGB(88, 166, 255));

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC hdc = (HDC)wp;
        HWND ctrl = (HWND)lp;
        RECT crc; GetWindowRect(ctrl, &crc);
        POINT pt{ crc.left, crc.top };
        ScreenToClient(hwnd, &pt);
        SetBkMode(hdc, TRANSPARENT);
        if (pt.y < 38) {
            SetTextColor(hdc, RGB(240, 246, 252));
            return (LRESULT)g_br_hdr;
        }
        if (ctrl == g_lbl_status) SetTextColor(hdc, RGB(88, 214, 141));
        else if (ctrl == g_lbl_meters) SetTextColor(hdc, RGB(145, 200, 255));
        else SetTextColor(hdc, RGB(230, 237, 243));
        return (LRESULT)g_br_bg;
    }

    case WM_KEYDOWN: {
        if (wp == VK_ESCAPE || wp == VK_F9 || wp == VK_F10) {
            hide_and_return_to_game();
            return 0;
        }
        break;
    }

    case WM_HSCROLL: {
        HWND sld = (HWND)lp;
        for (int i = 0; i < kNumSliders; ++i) {
            if (g_sliders[i] == sld) {
                update_slider_label(i);
                schedule_save();
                break;
            }
        }
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        if (id == ID_BTN_CLOSE && code == BN_CLICKED) {
            hide_and_return_to_game();
        } else if (id == ID_CHK_ENABLED && code == BN_CLICKED) {
            schedule_save();
        } else if (id == ID_CMB_OUTPUT && code == CBN_SELCHANGE) {
            schedule_save();
        } else if (id == ID_BTN_PRESET_BALANCED) {
            apply_ray_preset(1, 1.00f, 0.14f, 1.00f, 0.85f, 1.35f, 1.00f);
        } else if (id == ID_BTN_PRESET_CINEMATIC) {
            apply_ray_preset(1, 1.30f, 0.08f, 1.00f, 0.70f, 1.85f, 1.55f);
        } else if (id == ID_BTN_PRESET_COMPETITIVE) {
            apply_ray_preset(1, 0.75f, 0.28f, 1.00f, 1.00f, 0.95f, 0.55f);
        } else if (id == ID_BTN_PRESET_OFF) {
            apply_ray_preset(0, 1.00f, 0.14f, 1.00f, 0.85f, 1.35f, 1.00f);
        } else if (id == ID_BTN_SPK_HT) {
            apply_spk_preset(0.5f, 1.0f, 0.0f, 1.10f, 1.10f, 28.0f);
        } else if (id == ID_BTN_SPK_SOUNDBAR) {
            apply_spk_preset(1.5f, 3.0f, -0.5f, 1.20f, 1.35f, 32.0f);
        } else if (id == ID_BTN_SPK_HP) {
            apply_spk_preset(1.0f, 0.0f, 0.0f, 1.15f, 0.70f, 20.0f);
        } else if (id == ID_BTN_SPK_REF) {
            apply_spk_preset(0.0f, 0.0f, 0.0f, 1.00f, 1.00f, 28.0f);
        } else if (id == ID_BTN_MIX_CRISP) {
            apply_mix_preset(1.18f, 2200.0f, 0.85f, 0.80f, 1.08f);
        } else if (id == ID_BTN_MIX_REF) {
            apply_mix_preset(1.00f, 1600.0f, 0.75f, 0.90f, 1.00f);
        } else if (id == ID_BTN_MIX_THEATER) {
            apply_mix_preset(0.92f, 1100.0f, 0.65f, 1.20f, 0.96f);
        } else if (id == ID_BTN_MIX_BRIGHT) {
            apply_mix_preset(1.30f, 3000.0f, 0.90f, 0.45f, 1.15f);
        }
        return 0;
    }

    case WM_TIMER: {
        if (wp == kTimerTelem) {
            poll_telemetry();
        } else if (wp == kTimerSave) {
            KillTimer(hwnd, kTimerSave);
            if (g_dirty_save) {
                g_dirty_save = false;
                save_ui_to_ini();
            }
        }
        return 0;
    }

    case WM_DESTROY: {
        KillTimer(hwnd, kTimerTelem);
        KillTimer(hwnd, kTimerSave);
        if (g_dirty_save) save_ui_to_ini();
        if (g_telem) { UnmapViewOfFile(g_telem); g_telem = nullptr; }
        if (g_telem_map) { CloseHandle(g_telem_map); g_telem_map = nullptr; }
        if (g_font) DeleteObject(g_font);
        if (g_font_bold) DeleteObject(g_font_bold);
        if (g_font_title) DeleteObject(g_font_title);
        if (g_br_bg) DeleteObject(g_br_bg);
        if (g_br_hdr) DeleteObject(g_br_hdr);
        PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE, PWSTR cmdline, int) {
    HWND caller = GetForegroundWindow();
    HWND prev = FindWindowW(kWndClass, nullptr);
    if (prev) {
        PostMessageW(prev, WM_APP_TOGGLE, (WPARAM)caller, 0);
        return 0;
    }
    g_game_hwnd = caller;

    if (cmdline && cmdline[0]) {
        wcsncpy_s(g_ini_path, cmdline, _TRUNCATE);
    } else {
        resolve_ini_path();
    }

    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(20, 23, 30));
    wc.lpszClassName = kWndClass;
    RegisterClassExW(&wc);

    g_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
        kWndClass, L"MCC Spatial & Raytraced Audio Console",
        WS_POPUP,
        42, 36, kWndW, kWndH,
        nullptr, nullptr, hinst, nullptr);
    if (!g_hwnd) return 1;

    SetLayeredWindowAttributes(g_hwnd, 0, 240, LWA_ALPHA);
    int corner = 2; // DWMWCP_ROUND on Windows 11
    DwmSetWindowAttribute(g_hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corner, sizeof(corner));

    ClipCursor(nullptr);
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    SetForegroundWindow(g_hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && (msg.wParam == VK_ESCAPE || msg.wParam == VK_F9 || msg.wParam == VK_F10)) {
            hide_and_return_to_game();
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
