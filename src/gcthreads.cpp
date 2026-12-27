#include "gcthreads.h"
#include "frameparts.h"
#include "gamecode.h"
#include "gcmark.h"
#include "stats.h"
#include <algorithm>
#include <cstring>

namespace {
const LONG kChecked = 3;                 // cleanings per session that the game's own search checks
const DWORD kWalkNop = 3;                // P_GC_WALK: seven bytes that do nothing, right before the loop

GcMarkGame g_game;
int g_threads;
const char* g_state;
BYTE g_walkCode[7], g_endCode[5];        // what was there before

// Main thread only.
LONG g_runs, g_checks, g_missed, g_gaveUp;
LONGLONG g_ours, g_oursMost, g_theirs, g_theirsMost, g_checkStart, g_oursNow;
int g_checkCount;                        // objects found by ours while the game checks it, 0 when it does not
bool g_checkGaveUp;
LONG g_walked[8], g_virtuals, g_objects;

bool Patch(DWORD at, const BYTE* code, unsigned size) {
    BYTE* p = GameBase() + at;
    DWORD old;
    // Only the main thread runs this code, and it is the one that changes it.
    if (!VirtualProtect(p, size, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(p, code, size);
    VirtualProtect(p, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, size);
    return true;
}

void Remove(const char* why) {
    Patch(PlaceOf(P_GC_WALK) + kWalkNop, g_walkCode, sizeof(g_walkCode));
    Patch(PlaceOf(P_GC_END), g_endCode, sizeof(g_endCode));
    g_state = why;
}

// frame: of the game's function. -18h is the list of objects, which starts with those that are
// always in use, and -2Ch the position in it where the loop goes on.
extern "C" void __cdecl GcWalkFromGame(char* frame) {
    GameArray* found = *(GameArray**)(frame - 0x18);
    GcMarkStats s;
    const LONGLONG t0 = Now();
    GcMarkWalk(g_game, found, &s);
    g_oursNow = Now() - t0;
    PartAdd(PART_CLEAN, g_oursNow);
    g_ours += g_oursNow; g_oursMost = std::max(g_oursMost, g_oursNow);
    for (int i = 0; i < 8; i++) g_walked[i] += s.walked[i];
    g_virtuals += s.virtuals;
    g_runs++;
    g_checkCount = 0;
    // The caller only frees the list afterwards, so nothing else is owed to it.
    if (g_runs > kChecked && !s.gaveUp) { found->count = 0; return; }
    // The loop of the game goes over every object found, and adds what was missed.
    GcMarkList(g_game, found);
    g_checkCount = g_objects = found->count;
    g_checkGaveUp = s.gaveUp;
    g_checkStart = Now();
}

extern "C" void __cdecl GcEndFromGame(char* frame) {
    if (!g_checkCount) return;
    const LONGLONG theirs = Now() - g_checkStart;
    const int missed = (*(GameArray**)(frame - 0x18))->count - g_checkCount;
    g_checkCount = 0;
    g_checks++; g_missed += missed; g_gaveUp += g_checkGaveUp;
    g_theirs += theirs; g_theirsMost = std::max(g_theirsMost, theirs);
    if (missed || g_checkGaveUp) {
        Remove("desligada: o resultado nao foi igual ao do jogo");
        LogLine("limpeza de memoria em varios nucleos %s (faltaram %d de %ld objetos%s)", g_state, missed, g_objects, g_checkGaveUp ? ", formato desconhecido" : "");
    } else if (g_runs == kChecked && g_ours > g_theirs) {
        // On a processor with few or busy cores the helpers may cost more than they save.
        Remove("desligada: neste processador a busca do jogo e mais rapida");
        LogLine("limpeza de memoria em varios nucleos %s", g_state);
    }
}

__attribute__((naked)) void WalkStub() {
    __asm__("push %ebp\n\tcall _GcWalkFromGame\n\tadd $4, %esp\n\tret");
}
// Ends with the two instructions that it replaces: the game reads their flags.
__attribute__((naked)) void EndStub() {
    __asm__("push %ebp\n\tcall _GcEndFromGame\n\tadd $4, %esp\n\tmov -0x50(%ebp), %eax\n\ttest %eax, %eax\n\tret");
}

bool Find() {
    const DWORD mark = PlaceOf(P_GC_MARK), walk = PlaceOf(P_GC_WALK), end = PlaceOf(P_GC_END), plain = PlaceOf(P_GC_PLAIN);
    // The four places, and the distances between them, as in the known version.
    if (!mark || !plain || walk != mark + 0x436 || end != mark + 0xEFA) return false;
    if (!CodeIs(mark + 0x3B, "\xA1", 1) || !CodeIs(mark + 0x40, "\x2B\x05", 2) || !CodeIs(mark + 0xDF, "\x8B\x15", 2)) return false;
    // Where the loop reads the flags, the class, the list of tokens and the class function.
    if (!CodeIs(mark + 0x4AD, "\x8B\x82\xE8\x00\x00\x00", 6) || !CodeIs(mark + 0x4C1, "\x8B\x51\x28", 3) || !CodeIs(mark + 0x59B, "\x8B\xBB\xC4\x01\x00\x00", 6)) return false;
    if (!CodeIs(mark + 0x63F, "\x3B\x05", 2) || !CodeIs(mark + 0x647, "\x3B\x05", 2) || !CodeIs(mark + 0x65E, "\x81\xE6\x00\x00\x00\x20", 6) || !CodeIs(mark + 0x698, "\x83\x60\x0C\xFD", 4)) return false;
    const DWORD objects = AddressIn(mark + 0xE1);
    if (AddressIn(mark + 0x3C) != objects + 4) return false;
    BYTE* base = GameBase();
    g_game.objects = (GameArray*)(base + objects);
    g_game.firstObject = (const int*)(base + AddressIn(mark + 0x42));
    g_game.keepBegin = (const char* const*)(base + AddressIn(mark + 0x641));
    g_game.keepEnd = (const char* const*)(base + AddressIn(mark + 0x649));
    g_game.plainCode = base + plain;
    return true;
}
}

int GcThreadsFor(int wanted, int processors) {
    int n = std::min({wanted, 8, processors / 2});
    return n < 2 ? 0 : n;
}

bool GcThreadsInit(int threads) {
    DWORD_PTR mine = 0, all = 0;
    GetProcessAffinityMask(GetCurrentProcess(), &mine, &all);
    const int processors = __builtin_popcount((unsigned)mine);
    g_threads = threads > 1 ? GcThreadsFor(threads, processors ? processors : 1) : 0;
    if (threads > 1 && !g_threads) LogLine("limpeza de memoria em varios nucleos desligada: poucos processadores (%d)", processors);
    return g_threads != 0;
}

void GcThreadsInstall() {
    if (!g_threads || g_state) return;
    g_state = "desligada: o jogo tem outro codigo ali";
    if (Find()) {
        const DWORD walk = PlaceOf(P_GC_WALK) + kWalkNop, end = PlaceOf(P_GC_END);
        memcpy(g_walkCode, GameBase() + walk, sizeof(g_walkCode));
        memcpy(g_endCode, GameBase() + end, sizeof(g_endCode));
        BYTE toWalk[7] = {0xE8, 0, 0, 0, 0, 0x66, 0x90}, toEnd[5] = {0xE8};
        const DWORD a = (DWORD)(ULONG_PTR)&WalkStub - (DWORD)(ULONG_PTR)(GameBase() + walk + 5), b = (DWORD)(ULONG_PTR)&EndStub - (DWORD)(ULONG_PTR)(GameBase() + end + 5);
        memcpy(toWalk + 1, &a, 4); memcpy(toEnd + 1, &b, 4);
        if (!GcMarkStart(g_threads - 1)) g_state = "desligada: faltaram threads";
        else if (Patch(end, toEnd, sizeof(toEnd)) && Patch(walk, toWalk, sizeof(toWalk))) g_state = "ligada, com a busca do jogo conferindo as primeiras";
        else Remove("desligada: o Windows nao deixou");
    }
    LogLine("limpeza de memoria em varios nucleos %s, %d threads", g_state, g_threads);
}

void GcThreadsReport() {
    if (!g_runs) return;
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    const double ms = 1000.0 / f.QuadPart;
    LogLine("limpeza de memoria em varios nucleos: %s", g_state);
    LogLine("limpeza de memoria: %ld vezes, busca em %.2f ms em media e %.2f no maximo, a do jogo %.2f e %.2f; %ld objetos em uso; %ld conferidas, faltaram %ld, %ld com formato desconhecido",
            g_runs, g_ours * ms / g_runs, g_oursMost * ms, g_theirs * ms / std::max(1L, g_checks), g_theirsMost * ms, g_objects, g_checks, g_missed, g_gaveUp);
    LogLine("limpeza de memoria: objetos por thread %ld %ld %ld %ld %ld %ld %ld %ld, %ld com codigo proprio", g_walked[0] / g_runs, g_walked[1] / g_runs, g_walked[2] / g_runs,
            g_walked[3] / g_runs, g_walked[4] / g_runs, g_walked[5] / g_runs, g_walked[6] / g_runs, g_walked[7] / g_runs, g_virtuals / g_runs);
}
