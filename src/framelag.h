#pragma once
#include <windows.h>
// The game starts a new frame while the previous one is still being drawn, so what is on the
// screen is one frame behind the controls. It has a switch for that (OneFrameThreadLag), which
// it reads in every frame. This turns the overlap off while the PC has time to spare for it,
// and back on when that would cost fps.
void FrameLagInit(bool enabled);
// Main thread, once per frame, before the wait. busy: how long the last frame took without the
// wait; interval: how long it may take. Both in ticks. interval 0 = no limit.
void FrameLagFrame(LONGLONG busy, LONGLONG interval);
// The game is loading, adding an area or cleaning its memory: such frames are uneven, and the
// overlap hides much of that, so it goes on at once and stays for a while. Main thread.
void FrameLagStreaming();
void FrameLagReport();

// The rule, apart from the game: returns whether the overlap is wanted.
struct LagRule {
    bool overlap = true;
    double load = 0;                     // usual share of the interval in use
    int frames = 0;                      // since the last change
    LONGLONG retryAt = 0, pause = 0;
    void Hold(LONGLONG until);           // keeps the overlap at least that long
    bool Next(LONGLONG busy, LONGLONG interval, LONGLONG now, LONGLONG frequency);
};
