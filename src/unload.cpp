#include "unload.h"
#include "frameparts.h"
#include "gamecode.h"
#include "limiter.h"
#include "loadslice.h"
#include "stats.h"
#include <algorithm>

namespace {
typedef void(__thiscall* RemoveFn)(char* world, char* streaming);
typedef void(__thiscall* StreamFn)(char* world, void* views);
typedef void(__thiscall* EndCollisionFn)(char* actor, void* scene);
const int kEndCollision = 0x23C / 4;     // of the functions of an actor: the one that the game calls (5d09b5)
const DWORD kStatic = 8;                 // bStatic, of the flags of an actor at +30h
const DWORD kVisible = 1;                // bIsVisible, of the flags of a streaming level at +54h

unsigned g_sliceUs;
const char* g_state;
RemoveFn g_remove;
StreamFn g_stream;
LONGLONG g_second;
bool g_inFrame, g_seen;                  // the game is in the pass of every frame; it asked for g_level in it
// The area that is leaving. Its level is in the world until the game removes it.
char *g_level, *g_world, *g_streaming;
int g_streamingIndex, g_next;
LONGLONG g_since;
int g_areas, g_steps, g_given, g_actors;
LONGLONG g_longest, g_longestLast;

char* LevelOf(char* streaming) { return *(char**)(streaming + 0x38); }
bool Busy(const char* world) { return *(const void* const*)(world + 0x50) != nullptr; }     // another area is coming in

void Finish(char* world, char* streaming) {
    g_level = nullptr;
    const LONGLONG t = Now();
    g_remove(world, streaming);
    g_longestLast = std::max(g_longestLast, Now() - t);
}

void __thiscall H_Remove(char* world, char* streaming) {
    char* level = LevelOf(streaming);
    // The game expects an answer at once when it flushes: loading screens, cutscenes, checkpoints.
    if (!g_inFrame || !level || Busy(world)) {
        if (g_level && level == g_level && !Busy(world)) g_level = nullptr;
        else if (level == g_level) g_seen = true;
        g_remove(world, streaming);
        return;
    }
    const LONGLONG start = Now();
    if (!g_level) {
        g_level = level; g_world = world; g_streaming = streaming; g_streamingIndex = *(const int*)(streaming + 4);
        g_next = 0; g_since = start; g_areas++;
    }
    // One at a time: the game asks again in the next frame, as the area is still there.
    if (level != g_level) return;
    g_seen = true;
    const LONGLONG slice = g_second * PartsBudgetUs(g_sliceUs) / 1000000;
    bool worked = false;
    while (g_next < *(const int*)(level + 0x34)) {
        char* actor = (*(char***)(level + 0x30))[g_next++];
        if (!actor || !(*(const DWORD*)(actor + 0x30) & kStatic)) continue;
        ((EndCollisionFn)(*(void***)actor)[kEndCollision])(actor, nullptr);
        g_actors++;
        worked = true;
        if (Now() - start < slice) continue;
        g_steps++;
        g_longest = std::max(g_longest, Now() - start);
        if (start - g_since < g_second) return;
        break;                           // late: all the rest now
    }
    if (worked && Now() - start > slice / 2 && start - g_since < g_second) return;       // the rest has a frame of its own
    Finish(world, streaming);
}

void Stream(char* world, void* views) {
    g_inFrame = true; g_seen = false;
    g_stream(world, views);
    g_inFrame = false;
    if (!g_level || g_seen) return;
    // The game wants the area back, or it is gone. Halfway is not a state to leave it in: it is
    // removed now, and the game adds it again in the next frame, with its collision.
    if (world != g_world || !GameObjectAlive(g_streaming, g_streamingIndex) || LevelOf(g_streaming) != g_level || !(*(const DWORD*)(g_streaming + 0x54) & kVisible)) { g_level = nullptr; return; }
    if (Busy(world)) return;
    g_given++;
    Finish(world, g_streaming);
}
}

static int g_waits;

static void __thiscall H_Stream(char* world, void* views) {
    // When an area comes in, PhysX can hold the frame up for longer than the whole frame should
    // take. What the area still needs then goes to the next one.
    static StreamRule rule;
    if (!LimiterLoadingVideo() && rule.Wait(LimiterFrameTicks(), LimiterPace())) { g_waits++; return; }
    const LONGLONG start = Now();
    LoadStepsStart();
    Stream(world, views);
    PartAdd(PART_AREA, Now() - start);
}

void UnloadInit(unsigned sliceUs) { g_sliceUs = sliceUs; }

void UnloadInstall() {
    if (!g_sliceUs || g_state) return;
    const DWORD stream = PlaceOf(P_STREAM_CALL), remove = PlaceOf(P_REMOVE_CALL);
    const DWORD streamTo = stream ? CallTarget(stream + 6) : 0, removeTo = remove ? CallTarget(remove + 9) : 0;
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    g_second = f.QuadPart;
    g_state = "desligada: o jogo tem outro codigo ali";
    if (streamTo && removeTo && PlaceOf(P_OBJECT_LIST)) {
        g_stream = (StreamFn)(GameBase() + streamTo); g_remove = (RemoveFn)(GameBase() + removeTo);
        if (RedirectCall(stream + 6, (const void*)&H_Stream) && RedirectCall(remove + 9, (const void*)&H_Remove)) g_state = "ligada";
    }
    LogLine("saida de areas em passos menores %s", g_state);
}

void UnloadReport() {
    if (g_waits) LogLine("areas que esperaram o quadro seguinte porque o jogo ja estava atrasado: %d", g_waits);
    if (!g_areas) return;
    const double ms = 1000.0 / g_second;
    LogLine("saida de areas em passos menores %s: %d areas em %d passos, maior %.1f ms, final do jogo em ate %.1f ms, %d objetos, %d devolvidas no meio",
            g_state, g_areas, g_steps, g_longest * ms, g_longestLast * ms, g_actors, g_given);
}
