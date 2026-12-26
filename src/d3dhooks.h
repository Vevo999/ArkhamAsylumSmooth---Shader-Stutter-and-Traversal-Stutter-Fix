#pragma once
#include <windows.h>

// Takes the place of the game's Direct3DCreate9.
void* WINAPI Hook_Direct3DCreate9(UINT sdk);
void UseDirect3D9(HMODULE m);            // the d3d9.dll to ask instead of the one the game loaded
void BeforeDirect3D9();                  // in main.cpp: the last moment before a device exists
