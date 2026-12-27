#pragma once
#include <windows.h>

// The game loads map areas in slices on the main thread. limitUs: the most a slice may take.
void LoadSliceInit(unsigned limitUs);
// Main thread, once per frame.
void LoadSliceFrame();
// Main thread, when the frame starts: the time that this frame has for it.
void LoadSliceStart();
// Main thread, right before the areas get their turn: what is left for them.
void LoadStepsStart();
double LoadSliceNowUs();                 // what the slice of this frame took
void LoadSliceReport();
// call: the CALL to the loading function; loader: that function. False if the code there is not the expected one.
bool LoadSlicePatch(BYTE* call, BYTE* loader);
// The limit for a frame of this length: limitUs at 5 ms, up to the 5 ms of the game.
unsigned LoadSliceFor(unsigned limitUs, double frameUs);
