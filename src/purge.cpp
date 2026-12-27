#include "purge.h"
#include "frameparts.h"
#include "gamecode.h"
#include "stats.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

// A cleaning marks the objects that nobody uses, calls "begin destroy" for each of them, and lets
// later frames free them, 2 ms at a time. The call takes the object out of two lists of names,
// which means walking through memory that is not in the cache, and that adds up to several
// milliseconds after an area is gone. Now most of these calls wait for the later frames too.
//
// Only calls that do nothing but this may wait: plain objects, actors, and components that are not
// attached to the world. Textures, meshes, sounds, files and so on, which other parts of the game
// know about, get theirs at once. An object that waits must not be found by its name, as the game
// would stop with an error, so the search is told to pass over it: to the game it is gone already.
namespace {
typedef void(__thiscall* DestroyFn)(char* object);
typedef void(__cdecl* PurgeFn)(int useLimit, float seconds);
const DWORD kUnused = 2, kBegun = 0x8000;       // of the flags at +0Ch and at +08h
const int kSlot = 0x20 / 4;                     // begin destroy, of the functions of an object

bool g_wanted, g_full;
const char* g_state;
DestroyFn g_destroy;
const void *g_plain, *g_actor, *g_component;
volatile LONG* g_cleaning;                      // the game is cleaning its memory
std::vector<int> g_waiting;                     // places in the list of all objects
size_t g_next;
LONGLONG g_second;
LONG g_atOnce, g_spread, g_steps, g_cleanings, g_flushes;
LONGLONG g_atOnceTime, g_longest, g_stepTime;
LONG g_mostAtOnce, g_nowAtOnce;
struct Kind { const void* f; LONG count; LONGLONG ticks; };
Kind g_kinds[24];                               // of the calls made at once, by function

bool MayWait(const char* o) {
    const void* f = (*(const void* const* const*)o)[kSlot];
    return f == g_plain || f == g_actor || (f == g_component && !(o[0x44] & 1));
}

void __thiscall H_Destroy(char* o) {
    const int index = *(const int*)(o + 4);
    if (g_wanted && index >= 0 && MayWait(o) && GameObjectAt(index) == o) { g_waiting.push_back(index); return; }
    const void* f = (*(const void* const* const*)o)[kSlot];
    const LONGLONG t = Now();
    g_destroy(o);
    const LONGLONG took = Now() - t;
    PartAdd(PART_CLEAN, took);
    g_atOnceTime += took; g_atOnce++; g_nowAtOnce++;
    for (Kind& k : g_kinds) if (!k.f || k.f == f) { k.f = f; k.count++; k.ticks += took; break; }
}

// Returns true when none is left.
bool Work(LONGLONG most) {
    const LONGLONG start = Now();
    const LONG before = *g_cleaning;
    *g_cleaning = 1;
    int n = 0;
    while (g_next < g_waiting.size()) {
        char* o = (char*)GameObjectAt(g_waiting[g_next++]);
        // Another object that is going may have taken it along.
        if (o && (*(const DWORD*)(o + 0xC) & kUnused) && !(*(const DWORD*)(o + 8) & kBegun)) { g_destroy(o); g_spread++; }
        if (most && ++n % 8 == 0 && Now() - start >= most) break;
    }
    *g_cleaning = before;
    const LONGLONG took = Now() - start;
    g_steps++; g_stepTime += took;
    if (most) g_longest = std::max(g_longest, took);
    if (g_next < g_waiting.size()) return false;
    g_waiting.clear(); g_next = 0;
    return true;
}
}

extern "C" {
__attribute__((used)) DWORD PurgeGame, PurgeFind;      // the game's functions, past the replaced start
__attribute__((naked, used)) static void PurgeOriginal() { __asm__("push %ebp\n mov %esp, %ebp\n and $-8, %esp\n jmp *_PurgeGame"); }
// The seventh and eighth argument are the flags of objects that the search passes over.
__attribute__((naked, used)) static void FindEntry() { __asm__("orl $2, 0x20(%esp)\n push %ebp\n mov %esp, %ebp\n and $-8, %esp\n jmp *_PurgeFind"); }
}

static void __cdecl PurgeEntry(int useLimit, float seconds) {
    if (useLimit) seconds = std::min(seconds, PartsBudgetUs((unsigned)(seconds * 1e6f)) / 1e6f);
    const LONGLONG start = Now();
    if (g_nowAtOnce) { g_cleanings++; g_mostAtOnce = std::max(g_mostAtOnce, g_nowAtOnce); g_nowAtOnce = 0; }
    bool ready = true;
    if (!g_waiting.empty()) {
        if (!useLimit) g_flushes++;
        ready = Work(useLimit ? std::max<LONGLONG>(1, (LONGLONG)(seconds * g_second)) : 0) && !useLimit;
    }
    // The game's own part starts in the next frame, once all of them had their call.
    if (ready) ((PurgeFn)(void*)&PurgeOriginal)(useLimit, seconds);
    PartAdd(PART_PURGE, Now() - start);
}

static bool Jump(DWORD at, const void* to) {
    BYTE code[8];
    memcpy(code, GameBase() + at, 8);
    if (memcmp(code, "\x55\x8B\xEC\x83\xE4\xF8", 6)) return false;
    const DWORD distance = (DWORD)(ULONG_PTR)to - (DWORD)(ULONG_PTR)(GameBase() + at + 5);
    code[0] = 0xE9; memcpy(code + 1, &distance, 4); code[5] = 0x90;
    return WriteCode8(at, code);
}

void PurgeInit(bool enabled) { g_wanted = enabled; }

void PurgeInstall() {
    if (g_state || !g_wanted) return;
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    g_second = f.QuadPart;
    g_state = "desligado: o jogo tem outro codigo ali";
    const DWORD call = PlaceOf(P_DESTROY_CALL), purge = PlaceOf(P_PURGE), find = PlaceOf(P_FIND), plain = PlaceOf(P_DESTROY_PLAIN),
                actor = PlaceOf(P_DESTROY_ACTOR), component = PlaceOf(P_DESTROY_COMPONENT);
    const DWORD to = call ? CallTarget(call + 0x19) : 0;
    if (to && purge && find && plain && actor && component && PlaceOf(P_OBJECT_LIST)
        && CallTarget(call + 0x19) && CodeIs(purge + 0x25, "\xA3", 1)) {
        BYTE* base = GameBase();
        g_destroy = (DestroyFn)(base + to);
        g_plain = base + plain; g_actor = base + actor; g_component = base + component;
        g_cleaning = (volatile LONG*)(base + AddressIn(purge + 0x26));
        PurgeGame = (DWORD)(ULONG_PTR)(base + purge + 6); PurgeFind = (DWORD)(ULONG_PTR)(base + find + 6);
        g_waiting.reserve(32768);
        // The calls that wait come last: without the other two nothing may wait.
        if (Jump(find, (const void*)&FindEntry) && Jump(purge, (const void*)&PurgeEntry) && RedirectCall(call + 0x19, (const void*)&H_Destroy)) g_state = "ligado";
        else g_state = "desligado: o Windows nao deixou";
        // A cleaning that the world asks for frees everything at once; the frames after it can do that.
        const DWORD full = PlaceOf(P_FULL_PURGE);
        if (full && *g_state == 'l') {
            BYTE code[8];
            memcpy(code, base + full + 8, 8);
            if (code[0] == 0x57) { code[0] = 0x55; g_full = WriteCode8(full + 8, code); }
        }
    }
    LogLine("descarte de objetos em varios quadros: %s%s", g_state, g_full ? ", tambem na limpeza pedida pelo mapa" : "");
}

void PurgeReport() {
    if (!g_cleanings && !g_spread) return;
    const double ms = 1000.0 / g_second;
    LogLine("descarte de objetos em varios quadros %s: %ld limpezas, %ld objetos na hora em %.1f ms (ate %ld de uma vez), %ld depois em %.1f ms e %ld passos, maior %.2f ms, %ld vezes de uma vez so",
            g_state, g_cleanings, g_atOnce, g_atOnceTime * ms, g_mostAtOnce, g_spread, g_stepTime * ms, g_steps, g_longest * ms, g_flushes);
    std::string line;
    for (const Kind& k : g_kinds) if (k.f) {
        char b[64];
        snprintf(b, sizeof(b), " +%lx=%ldx/%.1fms", (DWORD)((const BYTE*)k.f - GameBase()), k.count, k.ticks * ms);
        line += b;
    }
    LogLine("objetos na hora, por funcao:%s", line.c_str());
}
