#pragma once
#include <windows.h>
// While a frame is running late, records where the game's main thread, the
// render thread and the DXVK worker threads are, so the log can name the cause.
void SamplerStart(DWORD mainThread, bool profile, bool detail);
void SamplerSecond(bool slow);  // worker thread, every second; slow = it did not hold the limit
void SamplerProfileReport();    // logs where both threads spent their time since the last report
void SamplerFrameEnd(DWORD renderThread, bool hitch);   // called at every present
// With detail, any thread that presents: this picture came late. What both threads did between the
// two moments goes to the log.
void SamplerLate(LONGLONG from, LONGLONG to);
void SamplerStuck();   // samples the threads outside the frame logic
void SamplerReport();                                   // worker thread: resolves and logs
