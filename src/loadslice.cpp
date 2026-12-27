#include "loadslice.h"
#include "framelag.h"
#include "frameparts.h"
#include "gamecode.h"
#include "limiter.h"
#include "stats.h"
#include <algorithm>
#include <cstring>

// Once per frame the game goes on loading in the background, on the main thread, and stops
// after 5 ms. When an area is ready it is then added to the world, in steps that stop after
// another 5 ms. Both were chosen for 60 fps: at 200 the whole frame lasts 5 ms, so a frame that
// loads takes two or three times as long. This changes only the time they are given: the same
// code loads the same things, in more and smaller slices. The time grows with the frame, so
// that a PC at 60 fps, which has fewer slices in a second, does not get its areas late.
extern "C" { extern float LoadSliceLimit; }

namespace {
// fld qword [5.0], where a step of adding an area compares the time it took
const Place kSteps[] = {P_STEP0, P_STEP1, P_STEP2, P_STEP3, P_STEP4};
const double kGameUs = 5000;
const LONGLONG kHurryAfter = 2;                   // seconds of full slices

unsigned g_limitUs;                       // for a frame of 5 ms
double g_frameUs = 5000, g_nowUs;         // usual frame time, and the limit that goes with it
double g_givenUs;                         // what the last slice ran with
bool g_free;                              // no frame to disturb, or in a hurry: the game's own limits
bool g_single;
const char* g_state;
LONGLONG g_freq, g_firstTime, g_lastFrame, g_full;
unsigned long long g_firstCycles;
bool g_hurry;
double g_cyclesPerUs;
LONG g_slices, g_over4, g_hurries;
unsigned long long g_sum;
DWORD g_longest;
const int* g_packages;                    // how many are being loaded in the background
volatile double g_stepMs = 5;             // read by the game's code
int g_steps;

void SetLimit(double us) {
    LoadSliceLimit = (float)(us / 1e6);
    g_stepMs = us / 1000;
}

unsigned long long Cycles() { return __builtin_ia32_rdtsc(); }
}

extern "C" {
__attribute__((used)) DWORD LoadSliceTarget;      // the game's function
__attribute__((used)) float LoadSliceLimit;       // seconds
__attribute__((used)) DWORD LoadSliceBegin, LoadSliceTook;
__attribute__((used)) DWORD LoadWaitSpins, LoadWaitCount;    // spin: the game's own way

// The last step of loading hands work to other threads and stops when 20 pieces are under way.
// The loop around it is not told, so it asks again and again until its time is up: a whole
// slice of the frame spent on waiting. The other steps that have to wait say "time is up" there
// (package + 3C, only with a time limit: + 38), which ends the slice. This makes the last one do
// the same. It takes the place of: pop edi; pop esi; xor eax, eax; pop ebx; mov esp, ebp; pop ebp; ret
__attribute__((naked, used)) void LoadWaitEnd() {
    __asm__(
        "cmpl $0, _LoadWaitSpins\n jne 1f\n"
        "movl 0x38(%esi), %eax\n cmpl $0, 0x3C(%esi)\n jne 1f\n"
        "movl %eax, 0x3C(%esi)\n incl _LoadWaitCount\n"
        "1: popl %edi\n popl %esi\n xorl %eax, %eax\n popl %ebx\n movl %ebp, %esp\n popl %ebp\n ret\n");
}

// The game's compiler may count on registers the loader leaves alone, so only the time
// limit changes. The stack on entry: return address, use the limit, limit.
__attribute__((naked, used)) void LoadSliceEntry() {
    __asm__(
        "pushl %eax\n pushl %edx\n rdtsc\n movl %eax, _LoadSliceBegin\n popl %edx\n popl %eax\n"
        // The smaller of both limits; positive floats compare like integers.
        "pushl 8(%esp)\n pushl %eax\n movl _LoadSliceLimit, %eax\n cmpl 4(%esp), %eax\n jge 1f\n movl %eax, 4(%esp)\n"
        "1: popl %eax\n pushl 8(%esp)\n"
        "call *_LoadSliceTarget\n"
        "leal 8(%esp), %esp\n"
        "pushl %eax\n pushl %edx\n rdtsc\n subl _LoadSliceBegin, %eax\n movl %eax, _LoadSliceTook\n popl %edx\n popl %eax\n"
        "ret\n");
}
}

unsigned LoadSliceFor(unsigned limitUs, double frameUs) {
    return std::max(limitUs, (unsigned)std::min(kGameUs, limitUs * frameUs / 5000));
}

bool LoadSlicePatch(BYTE* call, BYTE* loader) {
    // fld [0.005]; push ecx; fstp [esp]; push 1; call loader
    if (memcmp(call - 12, "\xD9\x05", 2) || memcmp(call - 6, "\x51\xD9\x1C\x24\x6A\x01\xE8", 7)) return false;
    DWORD offset;
    memcpy(&offset, call + 1, 4);
    if ((DWORD)(ULONG_PTR)call + 5 + offset != (DWORD)(ULONG_PTR)loader) return false;
    LoadSliceTarget = (DWORD)(ULONG_PTR)loader;
    SetLimit(g_limitUs);
    DWORD old;
    if (!VirtualProtect(call, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    // Only the main thread runs this code, and it is the one here.
    offset = (DWORD)(ULONG_PTR)&LoadSliceEntry - (DWORD)(ULONG_PTR)(call + 5);
    memcpy(call + 1, &offset, 4);
    VirtualProtect(call, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
    return true;
}

void LoadSliceInit(unsigned limitUs) {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    g_freq = f.QuadPart;
    g_limitUs = limitUs; g_nowUs = limitUs;
    g_firstTime = Now(); g_firstCycles = Cycles();
}

static void InstallSteps() {
    const double five = 5;
    bool known = true;
    for (Place p : kSteps) known = known && PlaceOf(p) && CodeIs(AddressIn(PlaceOf(p) + 2), &five, 8);
    for (Place p : kSteps) if (known && WriteCode(PlaceOf(p) + 2, (DWORD)(ULONG_PTR)&g_stepMs)) g_steps++;
    // The game puts ten objects into the world between two looks at the clock. One of them can
    // take a millisecond, so it looks after each: push 10 becomes push 1.
    const DWORD ten[] = {PlaceOf(P_ADD_TEN0), PlaceOf(P_ADD_TEN1)};
    BYTE code[2][8];
    g_single = known && ten[0] && ten[1];
    for (int i = 0; i < 2 && g_single; i++) { memcpy(code[i], GameBase() + ten[i], 8); g_single = code[i][0] == 0x6A && code[i][1] == 10; code[i][1] = 1; }
    for (int i = 0; i < 2 && g_single; i++) g_single = WriteCode8(ten[i], code[i]);
    LogLine("entrada de areas em passos menores: %s%s", known ? "ligada" : "desligada, o jogo tem outro codigo ali", g_single ? ", um objeto por vez" : "");
}

static void InstallWait() {
    DWORD at = PlaceOf(P_LOAD_WAIT);
    if (at) {
        at += 27;
        const DWORD offset = (DWORD)(ULONG_PTR)&LoadWaitEnd - (DWORD)(ULONG_PTR)(GameBase() + at + 5);
        BYTE code[8];
        memcpy(code, GameBase() + at, 8);
        code[0] = 0xE9;
        memcpy(code + 1, &offset, 4);
        if (!WriteCode8(at, code)) at = 0;
    }
    LogLine("carga sem espera na thread principal: %s", at ? "ligada" : "desligada, o jogo tem outro codigo ali");
}

static void Install() {
    InstallSteps();
    InstallWait();
    BYTE* base = GameBase();
    const DWORD site = PlaceOf(P_LOAD_CALL), loader = PlaceOf(P_LOADER);
    if (site && loader && LoadSlicePatch(base + site + 12, base + loader)) {
        g_state = "ligada";
        g_packages = (const int*)(base + AddressIn(loader + 7));   // mov eax, [count]
        float value = 0;
        ReadProcessMemory(GetCurrentProcess(), base + AddressIn(site + 2), &value, 4, nullptr);
        LogLine("carga em fatias menores ligada: %.1f ms por quadro, o jogo usa %.1f", LoadSliceLimit * 1000, value * 1000);
        return;
    }
    g_state = "desligada";
    LogLine("carga em fatias menores desligada: o jogo tem outro codigo ali");
}

void LoadSliceFrame() {
    if (!g_limitUs) return;
    const LONGLONG now = Now();
    if (!g_state) {
        Install();
        g_lastFrame = now;
        return;
    }
    if (!LoadSliceTarget) return;
    if (now - g_firstTime > g_freq) g_cyclesPerUs = (double)(Cycles() - g_firstCycles) * g_freq / 1e6 / (now - g_firstTime);
    const LONGLONG passed = std::min(now - g_lastFrame, g_freq / 10);
    g_lastFrame = now;
    // Behind the video of a loading screen there is no frame to disturb.
    const bool video = LimiterLoadingVideo();
    if (!video) g_frameUs += (passed * 1e6 / g_freq - g_frameUs) / 128;
    const double limitUs = g_givenUs > 0 ? g_givenUs : g_nowUs;
    g_nowUs = LoadSliceFor(g_limitUs, g_frameUs);
    g_free = g_hurry || video;
    const DWORD took = LoadSliceTook;
    LoadSliceTook = 0;
    if (!took || g_cyclesPerUs <= 0) return;
    const double us = took / g_cyclesPerUs;
    PartAdd(PART_LOAD, (LONGLONG)(us * g_freq / 1e6));
    g_slices++; g_sum += took; g_longest = std::max(g_longest, took);
    if (us > 4000 && !video) g_over4++;
    // A loading screen, or an area that is really late: full slices for two seconds in a
    // row bring the game's own limit back until there is little left to load.
    if (us >= limitUs * 0.8) g_full = std::min(g_full + passed, kHurryAfter * g_freq);
    else g_full = std::max<LONGLONG>(g_full - 2 * passed, 0);
    const bool hurry = g_hurry ? g_full > 0 : g_full >= kHurryAfter * g_freq;
    if (hurry == g_hurry) return;
    g_hurry = hurry;
    g_free = hurry || video;
    if (hurry) g_hurries++;
}

void LoadSliceStart() {
    if (!g_limitUs || !LoadSliceTarget) return;
    LoadWaitSpins = g_free;
    if (g_packages && *g_packages > 0) FrameLagStreaming();
    g_givenUs = g_free ? kGameUs : PartsBudgetUs((unsigned)g_nowUs);
    SetLimit(g_givenUs);
}

double LoadSliceNowUs() { return g_cyclesPerUs > 0 ? LoadSliceTook / g_cyclesPerUs : 0; }

void LoadStepsStart() {
    if (g_limitUs && LoadSliceTarget && !g_free) g_stepMs = PartsBudgetUs((unsigned)g_nowUs) / 1000.0;
}

void LoadSliceReport() {
    if (!g_state || !g_slices || g_cyclesPerUs <= 0) return;
    LogLine("carga em fatias menores %s: limite de %.1f ms agora, %ld fatias, %.2f ms em media, maior %.1f ms, %ld acima de 4 ms, %ld vezes no limite do jogo por carga longa",
            g_state, g_nowUs / 1000, g_slices, g_sum / g_cyclesPerUs / 1000 / g_slices, g_longest / g_cyclesPerUs / 1000, g_over4, g_hurries);
    LogLine("esperas da carga que ficaram para o quadro seguinte: %lu", LoadWaitCount);
}
