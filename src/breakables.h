#pragma once
#include <windows.h>
// Things that can be broken come in as one object, which the main thread reads in one piece and
// which takes up to 18 ms. A good part of that is spent on going through memory byte by byte: the
// game clears a buffer that way just before it fills it, and APEX reads a block of bytes with one
// virtual call for each. This does the same with one copy.
void BreakablesInstall();                // main thread, once per frame
void BreakablesReport();
