#include "limiter.h"
#include "config.h"
#include "framelag.h"
#include "frameparts.h"
#include "gamecode.h"
#include "smoothtest.h"
#include "stats.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x2
#endif

namespace {
LONGLONG g_freq = 1;
unsigned g_cap, g_margin;
volatile LONG g_interval;                // in ticks, 0 = no limit of ours
// Without a limit of ours: how long a frame takes with the limit that the game was given, or, when
// it has none, how long the last frames took.
volatile LONG g_launcher;                // in ticks, from the settings that the game reads
volatile LONG g_measured;
const LONG kLongFrame = 20;              // a twentieth of a second: a loading screen or a pause
LONG g_gameWaits, g_gameSkips;
double g_gameWaited;
volatile LONG g_presents;
HWND volatile g_window;
volatile LONG g_synced;                  // the last frame waited for the monitor
HANDLE g_timer;
bool g_oldTimer;
LONGLONG g_spin;                         // the last part of a wait, which does not sleep

// A picture of the world takes one round of the main loop, two at most. The video of a loading
// screen takes 33 ms, and the game goes on loading in the rounds between its pictures.
const LONG kVideoRounds = 3;
volatile LONG g_rounds;                  // since the last picture
LONG g_pictureRounds, g_plainPictures;   // thread that presents only
volatile LONG g_video;
volatile LONG g_videoAt;                 // GetTickCount of the last picture

const double kUnknownMonitor = 200;

// Main thread only.
const int kSites = 16;
struct Site {
    const void* address;
    LONG presents, frames, calls;
    LONG rounds, seen;                   // since g_siteSince: times it emptied the queue, frames it did so in
    bool message;                        // the last call returned one, so the next belongs to the same round
};
Site g_sites[kSites];
int g_siteCount, g_best;
LONG g_siteSince;
bool g_emptying;                         // the last call of the main loop returned a message
LONGLONG g_lastCall, g_lastStart, g_waited;
LONGLONG g_frameStart;                   // when the wait before this frame ended
bool g_lastWasMain;                      // the main loop started the last frame
LONG g_startPresents, g_accepted, g_missed, g_onTime, g_skipped;
LONGLONG g_errorSum, g_errorMax;         // how far past its target each wait ended
LONG g_videoRounds;                      // without the wait, see LimiterWait
LONG g_errorBig;                         // waits that ended more than 0.1 ms late
LONGLONG g_lastEmpty;                    // when the queue was last found empty

// Each second below the limit is reported, to tell a heavy scene from a short stall.
LONGLONG g_secondStart, g_secondWork;
LONG g_secondFrames;
volatile LONG g_slowSeconds;

// Matches DxvkReserveStats in our DXVK build.
struct PacerStats { UINT32 size, presents, late, stalls; UINT64 longest, waitSum; UINT32 uneven, reserved; };
// Matches D3D9UploadStats there.
struct UploadStats { UINT32 size, ahead, aheadParts, aheadTime, longestAhead, atDraw, atDrawTime, frameDraw, longestDraw, pending; };
typedef void(__cdecl* UploadsFn)(UploadStats* stats);
UploadsFn volatile g_uploads;
bool g_external;
typedef void(__cdecl* PacerFn)(UINT32 mode, UINT64 interval, PacerStats* stats);
PacerFn volatile g_pacer;
PacerStats g_stats;

// The game also empties its queue inside some waits, over and over or only in some
// frames. The main loop is the place that does it once in every frame.
void ChooseMainLoop() {
    const LONG kFrames = 240;
    LONG frames = g_presents - g_siteSince;
    if (LimiterLoadingVideo()) {         // many rounds for each picture, which says nothing
        for (int i = 0; i < g_siteCount; i++) g_sites[i].rounds = g_sites[i].seen = 0;
        g_siteSince = g_presents;
        return;
    }
    if (frames < kFrames) return;
    int best = -1; LONG bestScore = 0;
    for (int i = 0; i < g_siteCount; i++) {
        Site& s = g_sites[i];
        LONG score = std::abs(s.rounds - frames) + std::abs(frames - s.seen);
        if (i == g_best) score -= frames / 20;
        if (best < 0 || score < bestScore) { best = i; bestScore = score; }
        s.rounds = s.seen = 0;
    }
    if (best >= 0) g_best = best;
    g_siteSince = g_presents;
}

bool IsMainLoop(const void* address) {
    ChooseMainLoop();
    int i = 0;
    while (i < g_siteCount && g_sites[i].address != address) i++;
    if (i == kSites) return false;
    if (i == g_siteCount) { g_sites[i] = {address, g_presents - 1, 0, 0, 0, 0, false}; g_siteCount++; }
    Site& s = g_sites[i];
    s.calls++;
    if (!s.message) s.rounds++;
    if (s.presents != g_presents) { s.presents = g_presents; s.frames++; s.seen++; }
    return i == g_best;
}

void SleepUntil(LONGLONG target) {
    for (;;) {
        LONGLONG left = target - Now() - g_spin;
        if (left <= 0) break;
        LARGE_INTEGER due;
        due.QuadPart = -std::max<LONGLONG>(1, left * 10000000 / g_freq);
        if (!g_timer || !SetWaitableTimer(g_timer, &due, 0, nullptr, nullptr, FALSE)) { Sleep(1); continue; }
        WaitForSingleObject(g_timer, 100);
    }
    while (Now() < target) YieldProcessor();
}
}

void LimiterInit(unsigned fpsCap, unsigned vrrMargin, bool external) {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    g_freq = f.QuadPart;
    g_external = external;
    g_cap = external ? 0 : fpsCap; g_margin = vrrMargin;
    if (g_cap) g_interval = (LONG)(g_freq / LimiterFps(g_cap, g_margin, 0, false));   // until the monitor is known
    // Windows 10 1803 and later. The timer usually wakes within half a millisecond, but
    // under load it can take more than one, so the last two are spent looking at the clock.
    g_timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    g_spin = g_freq * 2 / 1000;
    // Older Windows: a common timer, which LimiterPoll makes tick every millisecond.
    if (!g_timer) { g_timer = CreateWaitableTimerW(nullptr, FALSE, nullptr); g_oldTimer = true; }
    // With one or two processors the other threads need the one that would be looking.
    SYSTEM_INFO si; GetSystemInfo(&si);
    if (!g_oldTimer && si.dwNumberOfProcessors <= 2) g_spin = g_freq / 2000;
}

void LimiterRenderer(HMODULE d3d9) {
    g_uploads = (UploadsFn)(void*)GetProcAddress(d3d9, "ArkhamSmoothUploads");
    PacerFn f = (PacerFn)(void*)GetProcAddress(d3d9, "ArkhamSmoothReserve");
    if (!f || !g_cap) return;
    f(3, g_interval, nullptr);
    g_pacer = f;
}

void LimiterWindow(HWND w) { g_window = w; }
HWND LimiterGameWindow() { return g_window; }

void LimiterPresent(bool synced) {
    g_synced = synced;
    g_pictureRounds = InterlockedExchange(&g_rounds, 0);
    g_plainPictures = g_pictureRounds >= kVideoRounds ? 0 : g_plainPictures + 1;
    g_videoAt = (LONG)GetTickCount();
    if (!g_plainPictures) g_video = 1;
    else if (g_plainPictures == 2) g_video = 0;
    InterlockedIncrement(&g_presents);
}

LONG LimiterRounds() { return g_pictureRounds; }

// Without any picture for a while, as in a minimized window, the usual limit holds.
bool LimiterLoadingVideo() { return g_video && GetTickCount() - (DWORD)g_videoAt < 250; }

double LimiterFps(unsigned cap, unsigned margin, unsigned hz, bool synced) {
    double fps = cap;
    if (!hz) return std::min(fps, kUnknownMonitor);
    // With VSync the monitor sets the pace. A limit just below it would repeat a frame now
    // and then, so ours stays above. Windows also says 59 for 59.94.
    if (synced) return std::min(fps, hz * 1.05);
    if (margin && margin < 50) fps = std::min(fps, std::floor(hz * (100 - margin) / 100.0));
    return fps;
}

// The game has one function that empties the queue. The main loop calls it, and so
// do the waits for the render thread in the middle of a frame. Only the caller of
// that function tells them apart, so it is read from the known stack layout. The
// function looks once, and then again after every message.
QueueLook LimiterLook(const void* returnAddress, const void* const* stack) {
    // push 1; push 0 (x3); lea eax, [esp+14h or 1Ch]; push eax; call esi
    static const BYTE kFirst[] = {0x6A, 1, 0x6A, 0, 0x6A, 0, 0x6A, 0, 0x8D, 0x44, 0x24, 0x14, 0x50, 0xFF, 0xD6};
    static const BYTE kAgain[] = {0x6A, 1, 0x6A, 0, 0x6A, 0, 0x6A, 0, 0x8D, 0x44, 0x24, 0x1C, 0x50, 0xFF, 0xD6};
    const BYTE* code = (const BYTE*)returnAddress - sizeof(kFirst);
    // Return address, five arguments, saved registers, 1Ch bytes of locals.
    if (!memcmp(code, kFirst, sizeof(kFirst))) return {stack[1 + 5 + 1 + 7], true, false};
    if (!memcmp(code, kAgain, sizeof(kAgain))) return {stack[1 + 5 + 3 + 7], true, true};
    return {returnAddress, false, false};
}

// The game has a limit of its own right after this place, which sleeps with Sleep(0) until its
// time has come. It is off in the settings that the game reads, but it was seen waiting during
// loading screens. comiss wait, 0; jbe <past the wait>: always past it.
// With FpsCap=0 it is the only limit, so it stays, and this is told how long it is about to wait.
static float __cdecl GameLimitWait(float seconds) {
    const LONGLONG now = Now();
    if (!(seconds > 0)) seconds = 0;
    if (LimiterLoadingVideo()) { g_gameSkips++; seconds = 0; }   // see LimiterWait
    if (seconds > 0.0002f) { g_gameWaits++; g_gameWaited += seconds; }
    // The next frame begins when this wait is over.
    g_frameStart = now + (LONGLONG)(seconds * g_freq);
    return seconds;
}

// Stands in for movss xmm0, [esp+10h], and puts the answer in the same place, as the loop that
// waits reads it again. Only xmm0 and the registers that a function may change are touched.
extern "C" __attribute__((used, force_align_arg_pointer)) float __cdecl GameLimitWaitC(float seconds) { return GameLimitWait(seconds); }
extern "C" __attribute__((naked, used)) void GameLimitEntry() {
    __asm__("pushl 0x14(%esp)\n call _GameLimitWaitC\n add $4, %esp\n fstps 0x14(%esp)\n movss 0x14(%esp), %xmm0\n ret");
}

static void WatchGameLimit() {
    const DWORD place = PlaceOf(P_GAME_LIMIT);
    static const BYTE kLoad[] = {0xF3, 0x0F, 0x10, 0x44, 0x24, 0x10};
    if (place && CodeIs(place, kLoad, 6)) {
        BYTE code[8];
        memcpy(code, GameBase() + place, 8);
        const DWORD distance = (DWORD)(ULONG_PTR)&GameLimitEntry - (DWORD)(ULONG_PTR)(GameBase() + place + 5);
        code[0] = 0xE8; memcpy(code + 1, &distance, 4); code[5] = 0x90;
        if (WriteCode8(place, code)) { LogLine("limite de fps: o do proprio jogo, com o valor do launcher"); return; }
    }
    LogLine("limite de fps: o do proprio jogo; ele tem outro codigo ali");
}

static void TurnOffGameLimit() {
    const DWORD place = PlaceOf(P_GAME_LIMIT);
    if (place) {
        const DWORD jump = place + 13;
        BYTE code[8];
        memcpy(code, GameBase() + jump, 8);
        DWORD distance;
        memcpy(&distance, code + 2, 4);
        distance++;                      // the new jump is one byte shorter
        code[0] = 0xE9; memcpy(code + 1, &distance, 4); code[5] = 0x90;
        if (WriteCode8(jump, code)) { LogLine("limite de fps do proprio jogo: desligado"); return; }
    }
    LogLine("limite de fps do proprio jogo: o jogo tem outro codigo ali");
}

bool LimiterFrame(const QueueLook& look) {
    LONG presents = g_presents;
    if (!presents || look.again) return false;
    LONGLONG now = Now();
    bool main = false;
    if (!IsMainLoop(look.site)) {
        // The main loop was not seen for two frames, so this place stands in for it.
        if (presents - g_startPresents < 3) return false;
        g_missed++;
    } else {
        main = true;
        // The loop calls once per waiting message, which is one frame.
        bool same = g_emptying && now - g_lastCall < g_freq / 1000;
        g_lastCall = now;
        if (same) return false;
    }
    // A place that stood in for the main loop may have started this frame already. Two calls of
    // the main loop are two frames, however short, as in a menu.
    if (now - g_lastStart < g_freq / 1000 && !(main && g_lastWasMain)) return false;
    g_lastWasMain = main;
    g_startPresents = presents;
    g_accepted++;
    InterlockedIncrement(&g_rounds);
    if (g_accepted == 1) { if (g_cap || g_external) TurnOffGameLimit(); else WatchGameLimit(); }
    return true;
}

// While it frees objects and while it waits for the render thread, the game looks at
// the queue once per object or per turn. Each look is a system call, and a queue
// that was empty a moment ago need not be looked at again.
bool LimiterSkip(const QueueLook& look) {
    if (!look.pump || look.again || !g_siteCount || g_sites[g_best].address == look.site || Now() - g_lastEmpty > g_freq / 2000) return false;
    g_skipped++;
    return true;
}

void LimiterResult(const QueueLook& look, bool message) {
    if (!message) g_lastEmpty = Now();
    if (look.pump) return;
    for (int i = 0; i < g_siteCount; i++) if (g_sites[i].address == look.site) g_sites[i].message = message;
    if (g_siteCount && g_sites[g_best].address == look.site) { g_emptying = message; g_lastCall = Now(); }
}

// length: from one frame start to when the next one could begin, without the wait.
static void CountSecond(LONGLONG length, LONGLONG now, LONG interval) {
    g_secondFrames++; g_secondWork += length;
    LONGLONG passed = now - g_secondStart;
    if (passed < g_freq) return;
    double fps = (double)g_secondFrames * g_freq / passed;
    if (passed < 2 * g_freq && fps < 0.97 * g_freq / interval) {
        InterlockedIncrement(&g_slowSeconds);
        LogLine("segundo abaixo do limite: %.0f fps, quadro sem a espera %.1f ms em media", fps, g_secondWork * 1000.0 / g_freq / g_secondFrames);
    }
    g_secondStart = now; g_secondFrames = 0; g_secondWork = 0;
}

void LimiterWait() {
    LONG interval = g_interval;
    LONGLONG now = Now();
    static LONGLONG before;
    if (before && now - before < g_freq / kLongFrame && !LimiterLoadingVideo()) {
        const LONG length = (LONG)(now - before), last = g_measured;
        g_measured = last ? last + (length - last) / 32 : length;
    }
    before = now;
    const LONGLONG began = g_frameStart ? g_frameStart : now;
    PartsEnd(began, now, LimiterPace());
    struct Start { ~Start() { g_frameStart = Now(); } } start;
    if (!interval && !LimiterLoadingVideo()) {
        FrameLagFrame(now - began, LimiterPace());
        if (g_launcher) CountSecond(now - began, now, g_launcher);
        g_lastStart = now;
        return;
    }
    if (LimiterLoadingVideo()) {
        // Nobody sees these rounds, and waiting in them makes the loading longer. Two
        // milliseconds keep the game's time steps in the range it knows.
        const LONGLONG target = g_lastStart + g_freq / 500;
        if (target > now) SleepUntil(target);
        g_lastStart = Now();
        g_secondStart = g_lastStart; g_secondFrames = 0; g_secondWork = 0;
        g_videoRounds++;
        return;
    }
    FrameLagFrame(now - g_lastStart, interval);
    CountSecond(now - g_lastStart, now, interval);
    LONGLONG target = g_lastStart + interval;
    if (target <= now) { g_lastStart = now; return; }
    SleepUntil(target);
    g_waited += target - now;
    g_onTime++;
    LONGLONG end = Now();
    g_errorSum += end - target;
    g_errorMax = std::max(g_errorMax, end - target);
    if (end - target > g_freq / 10000) g_errorBig++;
    // A wait that ran over does not shorten the next frame.
    g_lastStart = end - target > g_freq / 10000 ? end : target;
}

LONG LimiterPace() {
    // A test with F9 turns the limit of ours off for a while; then only the measure counts.
    return g_interval ? g_interval : g_cap ? g_measured : std::max(g_launcher, g_measured);
}

void LimiterGameSetting(double fps) {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    g_launcher = fps >= 1 && !g_external ? (LONG)(f.QuadPart / fps) : 0;
}

LONGLONG LimiterFrameTicks() { return g_frameStart ? Now() - g_frameStart : 0; }
bool LimiterExternal() { return g_external; }

LONG LimiterSlowSeconds() { return g_slowSeconds; }

void LimiterPoll() {
    static LONG lastInterval; static DWORD lastHz;
    static bool faster;
    if (g_oldTimer && !faster) {
        faster = true;
        // The game brings winmm.dll itself.
        typedef UINT(WINAPI * Fn)(UINT);
        HMODULE m = GetModuleHandleW(L"winmm.dll");
        Fn f = m ? (Fn)(void*)GetProcAddress(m, "timeBeginPeriod") : nullptr;
        if (f) f(1);
        LogLine("limite de fps: relogio antigo do Windows");
    }
    static bool otherSeen;
    if (!g_cap || !g_window) return;
    if (!otherSeen && GetModuleHandleW(L"RTSSHooks.dll")) {
        otherSeen = true;
        LogLine("aviso: RivaTuner dentro do jogo; se ele tiver limite de fps, os dois brigam");
    }
    MONITORINFOEXW mi; mi.cbSize = sizeof(mi);
    DEVMODEW dm = {}; dm.dmSize = sizeof(dm);
    DWORD hz = 0;
    if (GetMonitorInfoW(MonitorFromWindow(g_window, MONITOR_DEFAULTTOPRIMARY), &mi) &&
        EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1)
        hz = dm.dmDisplayFrequency;
    const bool synced = g_synced != 0;
    const SmoothMode test = SmoothTestMode();
    const double fps = test == SMOOTH_120 ? 120 : LimiterFps(g_cap, g_margin, hz, synced);
    LONG interval = test == SMOOTH_NO_CAP ? 0 : (LONG)(g_freq / fps);
    if (interval != lastInterval || hz != lastHz) {
        lastInterval = interval; lastHz = hz;
        InterlockedExchange(&g_interval, interval);
        // The pacer may hold a frame for 30% of the interval. At 60 fps that is 5 ms of
        // delay in the controls, for a difference that is hard to see there.
        if (g_pacer) g_pacer(!synced && interval <= g_freq / 115 ? 3 : 0, interval ? interval : g_freq / 1000, nullptr);
        if (interval) LogLine("limite de fps: %.0f (monitor em %lu Hz%s)", fps, hz, synced ? ", VSync ligado" : "");
    }
    if (g_pacer) {
        PacerStats s = {sizeof(s), 0, 0, 0, 0, 0, 0, 0};
        g_pacer(2, 0, &s);
        g_stats = s;
    }
    SmoothTestTick(g_window, g_stats.presents, g_stats.uneven);
}

void LimiterReport() {
    if (!g_accepted) return;
    LogLine("limitador: %ld quadros de %ld exibidos, %ld no ritmo do limite, espera media %.1f ms, %ld segundos abaixo do limite, %ld fora do laco principal, %ld consultas repetidas evitadas",
            g_accepted, g_presents, g_onTime, g_onTime ? g_waited * 1000.0 / g_freq / g_onTime : 0, g_slowSeconds, g_missed, g_skipped);
    if (g_external) LogLine("limite de fps: o de outro programa; RivaTuner %s", GetModuleHandleW(L"RTSSHooks.dll") ? "dentro do jogo" : "nao encontrado no jogo");
    else if (!g_cap) LogLine("limite do launcher: o jogo esperou em %ld quadros, %.1f ms em media; %ld esperas puladas em telas de carregamento", g_gameWaits, g_gameWaits ? g_gameWaited * 1000 / g_gameWaits : 0, g_gameSkips);
    if (g_uploads) {
        UploadStats u = {sizeof(u), 0, 0, 0, 0, 0, 0, 0, 0, 0};
        g_uploads(&u);
        LogLine("texturas enviadas a placa antes de aparecer: %u (%u partes) em %.1f ms, maior %.2f ms por quadro, %u na fila; na hora de desenhar: %u em %.1f ms, ate %.2f ms num quadro",
                u.ahead, u.aheadParts, u.aheadTime / 1000.0, u.longestAhead / 1000.0, u.pending, u.atDraw, u.atDrawTime / 1000.0, u.longestDraw / 1000.0);
    }
    if (g_videoRounds) LogLine("voltas do jogo sem espera em telas de carregamento: %ld", g_videoRounds);
    if (g_onTime)
        LogLine("precisao do limite: erro medio %.4f ms, maior %.3f ms, %ld de %ld esperas com mais de 0,1 ms",
                g_errorSum * 1000.0 / g_freq / g_onTime, g_errorMax * 1000.0 / g_freq, g_errorBig, g_onTime);
    for (int i = 0; i < g_siteCount; i++)
        LogLine("origem %d%s: +%lx, %ld quadros, %ld chamadas", i, i == g_best ? " (laco principal)" : "", (DWORD)(ULONG_PTR)g_sites[i].address - (DWORD)(ULONG_PTR)GetModuleHandleW(nullptr), g_sites[i].frames, g_sites[i].calls);
    const PacerStats& s = g_stats;
    if (s.presents)
        LogLine("ritmo na tela: %u quadros, %u fora do ritmo em mais de 10%%, %u atrasados, espera media %.2f ms",
                s.presents, s.uneven, s.late, s.waitSum * 1000.0 / g_freq / s.presents);
}
