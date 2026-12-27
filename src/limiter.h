#pragma once
#include <windows.h>

// Frame rate limiter. The wait is at the start of a frame of the main thread,
// before the game reads its input, so that it does not add control delay. The
// DXVK build that comes with this DLL then evens out what is left just before a
// frame goes to the screen.
// external: another program limits the frame rate, so neither the game nor this does.
void LimiterInit(unsigned fpsCap, unsigned vrrMargin, bool external = false);
bool LimiterExternal();
// How long the frame has been running, without the wait before it.
LONGLONG LimiterFrameTicks();
void LimiterRenderer(HMODULE d3d9);     // lets DXVK even out the frames
void LimiterWindow(HWND w);              // the window whose monitor sets the limit
HWND LimiterGameWindow();
// synced: the frame waits for the monitor (VSync).
void LimiterPresent(bool synced);
// The game is showing the video of a loading screen: it goes round its main loop several times
// for each picture, because the video has a rate of its own.
bool LimiterLoadingVideo();
// Loop rounds between the last two pictures, for the thread that presents.
LONG LimiterRounds();
// The limit for a cap, a margin below the monitor in percent, and the monitor.
double LimiterFps(unsigned cap, unsigned margin, unsigned hz, bool synced);
// One look of the game at its message queue.
struct QueueLook {
    const void* site;                    // the code that wants the queue emptied
    bool pump;                           // it went through the game's function for that
    bool again;                          // that function looks again, after a message
};
QueueLook LimiterLook(const void* returnAddress, const void* const* stack);
bool LimiterSkip(const QueueLook& look);        // the queue was empty a moment ago
bool LimiterFrame(const QueueLook& look);     // before the game looks for a message; true when a frame starts here
void LimiterResult(const QueueLook& look, bool message);
void LimiterWait();                      // waits until that frame may start
LONG LimiterPace();                      // of the frames, in ticks of the clock; without a limit, the usual one
void LimiterGameSetting(double fps);     // the launcher's limit, 0 = none
LONG LimiterSlowSeconds();               // seconds that did not hold the limit
void LimiterPoll();                      // follows the monitor; worker thread only
void LimiterReport();
