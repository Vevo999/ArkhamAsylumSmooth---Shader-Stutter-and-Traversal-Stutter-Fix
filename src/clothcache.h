#pragma once
#include <windows.h>
#include <string>

// Capes, curtains, ribbons and other cloth of PhysX are prepared by the game each time that an area
// brings them, in the middle of the game: 8 to 30 ms each. The result only depends on the shape,
// so this keeps it, in memory and in a file, and the next time it only has to be copied.
// helper: the exe that prepares new cloth outside the game, empty for none
void ClothCacheInit(const std::wstring& file, const std::wstring& helper);
void ClothCacheFrame();                            // main thread, every frame
void ClothCacheReport();
void ClothCacheLoad();                             // worker thread, before the game needs it
void ClothCacheSave();                             // worker thread, now and then
