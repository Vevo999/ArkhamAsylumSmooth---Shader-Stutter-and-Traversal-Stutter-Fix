#!/bin/sh
cd "$(dirname "$0")"
i686-w64-mingw32-g++ -std=c++17 -O1 -fno-omit-frame-pointer -Wno-attributes -static -D_WIN32_WINNT=0x601 -o sim.exe sim.cpp -ld3d9 -ldinput8 -Wl,--image-base=0x400000 -Wl,--disable-dynamicbase -Wl,--section-start=.game=0x401000 -Wl,--section-start=.text=0x2c00000
G="i686-w64-mingw32-g++ -std=c++17 -O1 -Wno-attributes -shared -static -msse2"
$G -DCOOKING -o PhysXCooking.dll fakephysx.cpp; $G -o PhysXLoader.dll fakephysx.cpp
i686-w64-mingw32-g++ -std=c++17 -O1 -static -Wno-parentheses -o textures.exe textures.cpp
