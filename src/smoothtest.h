#pragma once
#include <windows.h>

// A test for a picture that does not feel smooth (SmoothTest=1). F9 goes through the ways to
// limit the fps while playing, one beep for the first, two for the second and so on, and the log
// tells for each one how even the frames, the monitor, the game's clock and the mouse were.
enum SmoothMode { SMOOTH_NORMAL, SMOOTH_NO_CAP, SMOOTH_120, SMOOTH_MODES };
void SmoothTestInit(bool enabled);
SmoothMode SmoothTestMode();
void SmoothTestFrame();                                  // main thread, where a frame starts
void SmoothTestDirectInput(void* directInput);           // follows the mouse of the game
// presents, uneven: the counts of the pacer since the start.
void SmoothTestTick(HWND window, UINT32 presents, UINT32 uneven);     // worker thread, once per second
