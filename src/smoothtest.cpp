#include "smoothtest.h"
#include "gamecode.h"
#include "stats.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
const char* const kNames[SMOOTH_MODES] = {"1 (limite normal)", "2 (sem o nosso limite)", "3 (limite de 120)"};
bool g_on;
volatile LONG g_mode;
LONGLONG g_freq = 1;

// What was seen since the last line in the log. Each number has one thread that writes it.
struct Seen {
    volatile LONG frames, unevenFrames;             // starts of frames, and those 10% off the one before
    volatile LONG clocks, wrongClocks;              // frames in which the game's clock moved 10% more or less than ours
    volatile LONG refreshes, unevenRefreshes;       // of the monitor
    volatile LONG moving, empty, reports;           // frames while the mouse moves, those without news from it, and the news
} g_seen;
volatile LONG g_mouseNews;                          // since the start of the frame
LONG Take(volatile LONG& v) { return InterlockedExchange(&v, 0); }

// ---- the monitor. From d3dkmthk.h; the functions are in gdi32.dll.
struct OpenAdapter { HDC dc; UINT adapter; LUID luid; UINT source; };
struct WaitBlank { UINT adapter, device, source; };
typedef LONG(WINAPI* OpenFn)(OpenAdapter*);
typedef LONG(WINAPI* WaitFn)(const WaitBlank*);
HWND volatile g_window;

DWORD WINAPI FollowMonitor(void*) {
    HMODULE m = GetModuleHandleW(L"gdi32.dll");
    auto open = (OpenFn)(void*)GetProcAddress(m, "D3DKMTOpenAdapterFromHdc");
    auto wait = (WaitFn)(void*)GetProcAddress(m, "D3DKMTWaitForVerticalBlankEvent");
    MONITORINFOEXW mi; mi.cbSize = sizeof(mi);
    if (!open || !wait || !GetMonitorInfoW(MonitorFromWindow(g_window, MONITOR_DEFAULTTOPRIMARY), &mi)) return 0;
    OpenAdapter a = {};
    a.dc = CreateDCW(nullptr, mi.szDevice, nullptr, nullptr);
    const LONG opened = a.dc ? open(&a) : -1;
    if (a.dc) DeleteDC(a.dc);
    if (opened) { LogLine("teste de fluidez: o monitor nao pode ser acompanhado (0x%lx)", opened); return 0; }
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    const WaitBlank w = {a.adapter, 0, a.source};
    LONGLONG last = 0, before = 0;
    int failed = 0;
    while (failed < 20) {
        if (wait(&w)) { failed++; Sleep(50); continue; }
        failed = 0;
        const LONGLONG t = Now(), length = t - last;
        if (last && length < g_freq / 10) {
            InterlockedIncrement(&g_seen.refreshes);
            if (before && std::llabs(length - before) * 10 > before) InterlockedIncrement(&g_seen.unevenRefreshes);
            before = length;
        } else before = 0;
        last = t;
    }
    LogLine("teste de fluidez: o monitor deixou de responder");
    return 0;
}

// ---- the mouse
typedef HRESULT(WINAPI* CreateDeviceFn)(void*, REFGUID, void**, void*);
typedef HRESULT(WINAPI* GetDataFn)(void*, DWORD, void*, DWORD*, DWORD);
CreateDeviceFn r_CreateDevice;
GetDataFn r_GetData;
void* g_mouse;

template <class T> bool Swap(void* object, int slot, T hook, T* real) {
    void** table = *(void***)object;
    if (table[slot] == (void*)hook) return true;
    DWORD old;
    if (!VirtualProtect(&table[slot], sizeof(void*), PAGE_READWRITE, &old)) return false;
    *real = (T)table[slot];
    InterlockedExchangePointer(&table[slot], (void*)hook);
    VirtualProtect(&table[slot], sizeof(void*), old, &old);
    return true;
}

HRESULT WINAPI H_GetData(void* device, DWORD size, void* data, DWORD* count, DWORD flags) {
    const HRESULT r = r_GetData(device, size, data, count, flags);
    if (device == g_mouse && SUCCEEDED(r) && data && count && size >= 8)
        for (DWORD i = 0; i < *count; i++) {
            // Offsets 0 and 4 of the mouse state are its movement.
            const DWORD what = *(const DWORD*)((const char*)data + i * size);
            if (what == 0 || what == 4) InterlockedIncrement(&g_mouseNews);
        }
    return r;
}

HRESULT WINAPI H_CreateDevice(void* di, REFGUID id, void** out, void* outer) {
    static const GUID kMouse = {0x6F1D2B60, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0, 0}};
    const HRESULT r = r_CreateDevice(di, id, out, outer);
    if (SUCCEEDED(r) && out && *out && !memcmp(&id, &kMouse, sizeof(GUID))) {
        g_mouse = *out;
        Swap(*out, 10, &H_GetData, &r_GetData);
    }
    return r;
}

// ---- the game's clock: fstp qword [seconds], after its fps limit
const volatile double* GameClock() {
    const DWORD place = PlaceOf(P_GAME_LIMIT);
    static const BYTE kStore[] = {0xDD, 0x1D};
    if (!place || !CodeIs(place + 0xE1, kStore, 2)) return nullptr;
    return (const volatile double*)(GameBase() + AddressIn(place + 0xE3));
}

bool Far(double a, double b) { return std::fabs(a - b) > 0.1 * b; }
}

SmoothMode SmoothTestMode() { return (SmoothMode)g_mode; }

void SmoothTestInit(bool enabled) {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    g_freq = f.QuadPart;
    g_on = enabled;
}

void SmoothTestDirectInput(void* directInput) {
    if (g_on) Swap(directInput, 3, &H_CreateDevice, &r_CreateDevice);
}

void SmoothTestFrame() {
    if (!g_on) return;
    // At the start of a frame the game's clock still has the time of the one before, so it is
    // compared with how long that one took.
    static LONGLONG start; static double length, before, clock;
    static const volatile double* source = GameClock();
    static LONG quiet = 100, pending;
    const LONGLONG now = Now();
    const double lengthNow = start ? (double)(now - start) / g_freq : 0;
    start = now;
    if (lengthNow > 0 && lengthNow < 0.05 && length > 0) {
        InterlockedIncrement(&g_seen.frames);
        if (Far(lengthNow, length)) InterlockedIncrement(&g_seen.unevenFrames);
    }
    before = length; length = lengthNow;
    if (source) {
        const double t = *source, step = t - clock;
        clock = t;
        if (before > 0 && before < 0.05 && step > 0 && step < 1) {
            InterlockedIncrement(&g_seen.clocks);
            if (Far(step, before)) InterlockedIncrement(&g_seen.wrongClocks);
        }
    }
    // A frame without news counts only when the mouse went on moving right after it.
    const LONG news = Take(g_mouseNews);
    if (!news) { quiet++; pending++; return; }
    if (quiet > 4) pending = 0;
    InterlockedExchangeAdd(&g_seen.moving, 1 + pending);
    InterlockedExchangeAdd(&g_seen.empty, pending);
    InterlockedExchangeAdd(&g_seen.reports, news);
    quiet = pending = 0;
}

static void Tell(LONG mode, double seconds, UINT32 presents, UINT32 uneven) {
    const LONG frames = Take(g_seen.frames), bad = Take(g_seen.unevenFrames), clocks = Take(g_seen.clocks), wrong = Take(g_seen.wrongClocks);
    const LONG refreshes = Take(g_seen.refreshes), badRefreshes = Take(g_seen.unevenRefreshes);
    const LONG moving = Take(g_seen.moving), empty = Take(g_seen.empty), reports = Take(g_seen.reports);
    auto share = [](LONG a, LONG b) { return b ? 100.0 * a / b : 0; };
    if (seconds < 3) return;
    LogLine("fluidez no modo %s, %.0f s: quadros %.1f por segundo, %.1f%% irregulares; entregues %.1f, %.1f%% irregulares; monitor %.1f atualizacoes por segundo, %.1f%% irregulares; relogio do jogo %.1f%% fora; mouse em %ld quadros, %.1f noticias por quadro, %.1f%% sem noticia",
            kNames[mode], seconds, frames / seconds, share(bad, frames), presents / seconds, share(uneven, presents), refreshes / seconds, share(badRefreshes, refreshes),
            share(wrong, clocks), moving, moving ? (double)reports / moving : 0, share(empty, moving));
}

static LONGLONG g_since;
static UINT32 g_presents, g_uneven;

// The key has its own thread, because the worker looks only once per second.
static DWORD WINAPI WatchKey(void*) {
    bool was = false;
    for (;; Sleep(20)) {
        const bool is = GetAsyncKeyState(VK_F9) < 0;
        if (is && !was) {
            DWORD front = 0; GetWindowThreadProcessId(GetForegroundWindow(), &front);
            if (front == GetCurrentProcessId()) {
                const LONG next = (g_mode + 1) % SMOOTH_MODES;
                InterlockedExchange(&g_mode, next);
                for (LONG i = 0; i <= next; i++) { Beep(900, 90); Sleep(70); }
            }
        }
        was = is;
    }
    return 0;
}

void SmoothTestTick(HWND window, UINT32 presents, UINT32 uneven) {
    if (!g_on || !window) return;
    const LONGLONG now = Now();
    if (!g_since) {
        g_window = window; g_since = now;
        for (LPTHREAD_START_ROUTINE f : {&FollowMonitor, &WatchKey}) if (HANDLE t = CreateThread(nullptr, 0, f, nullptr, 0, nullptr)) CloseHandle(t);
        LogLine("teste de fluidez ligado: F9 troca o modo");
        return;
    }
    // Up to a second of the new mode still counts for the old one.
    static LONG seen;
    const bool changed = seen != g_mode;
    const double seconds = (double)(now - g_since) / g_freq;
    if (changed) { Tell(seen, seconds, presents - g_presents, uneven - g_uneven); LogLine("fluidez: agora no modo %s", kNames[g_mode]); }
    else if (seconds >= 5) Tell(seen, seconds, presents - g_presents, uneven - g_uneven);
    else return;
    seen = g_mode; g_since = now; g_presents = presents; g_uneven = uneven;
}
