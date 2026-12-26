#pragma once
#include <windows.h>
#include <d3d9.h>

// Full screen as a window without borders that covers the monitor, in place of the
// exclusive mode the game asks for. Leaving the game with Alt+Tab then changes nothing
// on the monitor.

// Turns a request for exclusive full screen into one for a window. False when it stays as it
// was: already a window, or a resolution that the monitor would have to stretch.
bool BorderlessRequest(D3DPRESENT_PARAMETERS& p, HWND w);
void BorderlessFit(HWND w);          // makes the window cover its monitor; after the picture exists
void BorderlessTick();               // worker thread, once per second
