#pragma once
#include <windows.h>

// When the game cleans its memory, it first walks from object to object to find
// all that are still in use, on one thread. This does the same walk on several.
//
// Layout of the game's objects, from its own code (1f6120). Offsets in bytes:
//   object: +0 virtual functions, +8 and +0Ch flags, +28h class
//   class:  +1C4h list of tokens that say where an object of it holds references
//   token:  bits 0-7 how many loops end after it, 8-15 kind, 16-31 offset
struct GameArray { void** data; int count, capacity; };

struct GcMarkGame {
    const char* const* keepBegin;        // objects between these two are never freed and not visited
    const char* const* keepEnd;
    GameArray* objects;                  // every object
    const int* firstObject;              // the ones before this index are never freed
    const void* plainCode;               // a class function that does nothing without kGcLinked (1ef730)
};

struct GcMarkStats {
    LONG walked[8];                      // objects per thread, the game's own thread first
    LONG virtuals;                       // objects whose own code had to run on the game's thread
    bool gaveUp;                         // met something unknown: the game's walk has to run as well
};

const DWORD kGcLinked = 0x4000000;       // of the flags at +8: the object has a linker, which plainCode looks up
const DWORD kGcUnused = 2;               // of the flags at +0Ch: set on every object before the walk, cleared on those found

bool GcMarkStart(int threads);           // helper threads, besides the game's own
// found: the objects to start from. Its storage is used during the walk.
void GcMarkWalk(const GcMarkGame& game, GameArray* found, GcMarkStats* stats);
// Puts every object that is in use into found.
void GcMarkList(const GcMarkGame& game, GameArray* found);
