#pragma once
// Runs inside the helper process: prepares cloth for the game with the PhysX that the game uses,
// until the pipe closes. args: read handle, write handle, PhysXLoader.dll, PhysXCooking.dll
int ClothCooker(wchar_t** args);
