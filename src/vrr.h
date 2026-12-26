#pragma once
// Asks the NVIDIA driver if the monitor that shows the game follows its frame rate (G-Sync), and
// writes the answer in the log when it changes. Does nothing with other video cards.
void VrrCheck(HWND window);      // worker thread

struct VrrState { bool known, active, possible, requested, inMode; };
// flags: what NvAPI_Disp_GetVRRInfo returns after the version.
inline VrrState VrrFrom(unsigned flags) { return {true, (flags & 1) != 0, (flags & 2) != 0, (flags & 4) != 0, (flags & 16) != 0}; }
