#!/bin/sh
# Requires mingw-w64 (i686). Produces dinput8.dll and ArkhamSmooth/ShippingPC-BmGame.exe in ../install.
set -e
cd "$(dirname "$0")"
CXX="i686-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -Wno-cast-function-type -msse2 -mstackrealign -D_WIN32_WINNT=0x0601 -static -s -Wl,--dynamicbase -Wl,--nxcompat"
mkdir -p ../install/ArkhamSmooth
$CXX -shared -Wl,--enable-stdcall-fixup \
  -o ../install/dinput8.dll main.cpp config.cpp memcache.cpp stats.cpp d3dhooks.cpp missing.cpp sampler.cpp precompile.cpp fastevent.cpp limiter.cpp loadslice.cpp framelag.cpp smoothtest.cpp subtitles.cpp crispfont.cpp gcmark.cpp gcthreads.cpp clothcache.cpp unload.cpp purge.cpp breakables.cpp frameparts.cpp distance.cpp vrr.cpp borderless.cpp gamecode.cpp threads.cpp dinput8.def -lgdi32 -lole32 -luuid -ladvapi32
$CXX -municode -mwindows -Wl,--large-address-aware \
  -o ../install/ArkhamSmooth/ShippingPC-BmGame.exe precompiler.cpp precompile.cpp shaderpack.cpp clothcooker.cpp -lcomctl32 -lgdi32 -luser32 -ladvapi32 -luuid
