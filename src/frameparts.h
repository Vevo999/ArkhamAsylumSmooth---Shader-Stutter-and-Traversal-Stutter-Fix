#pragma once
#include <windows.h>

// What the main thread does in a frame besides the usual work of the game. All of it comes with
// a new area, and it can wait a few frames, so each part only gets the time that is left in this
// one. Main thread only, except where it says otherwise.
enum FramePart { PART_LOAD, PART_CLEAN, PART_PURGE, PART_AREA, PARTS };

void PartAdd(FramePart part, LONGLONG ticks);
// The frame is over. start and end: of its work, without the wait; interval: 0 = no fps limit.
void PartsEnd(LONGLONG start, LONGLONG end, LONGLONG interval);
// How long one of these parts may take now, at most `most`.
unsigned PartsBudgetUs(unsigned most);
// The rule, apart from the clock: all in microseconds. used = what the parts took in this frame.
unsigned PartsBudgetFor(unsigned most, double interval, double usual, double used);

// Any thread: counts a picture that took too long, and names the cause. text gets the times of the
// frames between the two moments.
void PartsLate(LONGLONG from, LONGLONG to, LONGLONG interval, char* text, int size);
void PartsReport();
