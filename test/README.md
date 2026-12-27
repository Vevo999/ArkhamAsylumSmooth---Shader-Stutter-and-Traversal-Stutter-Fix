This folder is the source of `sim`, a small program that takes the place of the game to test the DLL.
It needs your own copy of `ShippingPC-BmGame.exe` (first argument) and of the letters of the game's
subtitle font in `medium-font.bin`. Neither is included.

`textures.cpp` tests the `d3d9.dll` alone: textures must reach the video card before their first draw
and keep their colours. Put its exe in the same folder as the `d3d9.dll`.
