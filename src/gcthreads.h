#pragma once
#include <windows.h>

// The memory cleaning of the game stops everything while it looks for the objects that are
// still in use. This lets several threads look. The first times, the game's own search goes
// over the result, and any difference turns ours off for good.
bool GcThreadsInit(int threads);              // 0 = leaves the game as it is
void GcThreadsInstall();                      // main thread, once the game is running
void GcThreadsReport();
int GcThreadsFor(int wanted, int processors);
