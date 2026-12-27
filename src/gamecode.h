#pragma once
#include <windows.h>

// Places inside ShippingPC-BmGame.exe. Each one is known by its code, with the addresses in it
// left out, and by where it is in the Steam GOTY version (32-bit, linked 2013-08-23). A version
// that was linked differently has the same code somewhere else, and then it is searched for.
// Nothing is changed unless every place that an improvement needs was found exactly once.
enum Place {
    P_LOAD_CALL, P_LOADER, P_STEP0, P_STEP1, P_STEP2,
    P_STEP3, P_STEP4, P_FRAME_SYNC, P_TRIM_CALL, P_SPLIT_CALL,
    P_DRAW_CALL, P_MOVIE_CALL0, P_MOVIE_CALL1, P_TRIM, P_SPLIT,
    P_DRAW, P_MOVIE, P_WRAP, P_DRAW_STRING, P_STRING_SIZE,
    P_LARGE_FONT, P_GC_MARK, P_GC_WALK, P_GC_END, P_GC_PLAIN,
    P_CLOTH_COOK, P_CLOTH_INIT, P_CLOTH_POINTS, P_CLOTH_FREE, P_OBJECT_LIST,
    P_STREAM_CALL, P_REMOVE_CALL, P_DRAW_LIMITS, P_SMALL_OBJECTS, P_LOD_CHARACTER,
    P_LOD_MESH, P_LOD_DECAL, P_LOD_DYNAMIC, P_LOD_SHADOW0, P_LOD_SHADOW1,
    P_LOD_DEPTH, P_LOD_LIGHT, P_LOD_TREE, P_GAME_LIMIT,
    P_DESTROY_CALL, P_PURGE, P_FIND, P_DESTROY_PLAIN, P_DESTROY_ACTOR, P_DESTROY_COMPONENT,
    P_FULL_PURGE, P_ADD_TEN0, P_ADD_TEN1, P_LOAD_WAIT, P_BREAKABLE,
    PLACES
};

BYTE* GameBase();
// The game's list of all objects. An object knows its place in it, at +4, so a pointer that was
// kept for a few frames can be checked before it is used. Main thread only.
const char* GameObjectAt(int index);
bool GameObjectAlive(const char* object, int index);
// Offset from the base of the exe, 0 when the exe does not have it.
DWORD PlaceOf(Place p);
// The 32-bit number inside the code at an offset, as an offset from the base when it is an address.
DWORD AddressIn(DWORD offset);
// Where the call instruction at an offset goes to, 0 when there is no call.
DWORD CallTarget(DWORD call);
bool CodeIs(DWORD offset, const void* bytes, unsigned size);
// Writes four bytes in one step, so that a thread that is running this code sees the old or
// the new value and nothing in between.
bool WriteCode(DWORD offset, DWORD value);
bool WriteCode8(DWORD offset, const BYTE* bytes);     // the same with eight
bool RedirectCall(DWORD call, const void* to);

// The search itself, apart from the game: one more than the position of the only match,
// or 0 when there is none or several.
DWORD FindCode(const BYTE* code, DWORD size, const char* pattern);
