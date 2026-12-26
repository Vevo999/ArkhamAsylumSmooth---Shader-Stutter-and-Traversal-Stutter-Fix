#pragma once
// Taking an area that was left behind out of the world removes the collision of everything in it,
// in one frame: up to 19 ms. This removes the collision of what never moves in small steps over
// some frames before, and the game does the rest.
void UnloadInit(unsigned sliceUs);     // 0 = off
void UnloadInstall();                  // main thread, every frame
void UnloadReport();
