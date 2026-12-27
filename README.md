<p align="center"><img src="docs/cover.jpg" alt="ArkhamSmooth, stutter fix for Batman: Arkham Asylum GOTY"></p>

**English** | [Português](README.pt-BR.md)

# ArkhamSmooth for Arkham Asylum

A DLL that reduces stutter in Batman: Arkham Asylum GOTY on PC, with borderless full screen, sharp subtitles at any resolution and less pop-in.

## Download

### [⬇ Windows: ArkhamAsylumSmooth-Windows.zip](https://github.com/Vevo999/ArkhamAsylumSmooth---Shader-Stutter-and-Traversal-Stutter-Fix/raw/main/download/ArkhamAsylumSmooth-Windows.zip)

Version 0.3.14, 4 MB. To update, extract it over the old version, `ArkhamSmooth.ini` included.

### [⬇ Linux and Steam Deck: ArkhamAsylumSmooth-Linux.zip](https://github.com/Vevo999/ArkhamAsylumSmooth---Shader-Stutter-and-Traversal-Stutter-Fix/raw/main/download/ArkhamAsylumSmooth-Linux.zip)

Version 0.3.14, 4 MB. **Not yet tested with the real game on Linux**: see [Linux and Steam Deck](#linux-and-steam-deck).

> [!WARNING]
> **Use one fps limiter only: the one in the launcher.** Turn off limits in RivaTuner (RTSS), Special K, the NVIDIA or AMD panel and any other tool, because two limiters get in each other's way. To use the one in RivaTuner instead, set `ExternalLimiter=1` in `ArkhamSmooth.ini`, which turns off the launcher's.

> [!IMPORTANT]
> **Wait for the shaders the first time.** A window prepares all 32,413 of the game's shaders before the game opens. Let it finish, and the game opens by itself. It runs again after a video driver update.

## Install on Windows

1. Close the game. In Steam, right-click it and choose **Manage > Browse local files**.
2. Open `Binaries`, where `ShippingPC-BmGame.exe` is. If `dinput8.dll` or `d3d9.dll` are already there, save a copy of them first.
3. Extract everything in the zip into `Binaries`.
4. Set the fps limit in the launcher and turn off every other one. For G-Sync or FreeSync, choose a value a little below your monitor's Hz.
5. Open the game and wait for the shaders.

The shader preparation needs a video driver that [DXVK supports](https://github.com/doitsujin/dxvk/wiki/Driver-support). Without one, ArkhamSmooth uses the DirectX of Windows and goes on without that part.

> [!NOTE]
> **ArkhamSmooth has run in the real game on one PC only**, up to version 0.3.12; the versions after it have only been tested in a simulator. That PC: Windows, the Steam version, a Ryzen 7 9800X3D and an RTX 5090. On it, the borderless full screen works and the log showed G-Sync active in the window. Other PCs have only been tested in a simulator, with a small program in place of the game. Reports are welcome in [Issues](https://github.com/Vevo999/ArkhamAsylumSmooth---Shader-Stutter-and-Traversal-Stutter-Fix/issues).

## Borderless full screen and G-Sync

The game fills the screen in a window without borders, so Alt+Tab does not change the monitor's mode.

1. In the launcher, keep **full screen on** and choose **your monitor's resolution**. At any other resolution, the game uses normal full screen.
2. With an NVIDIA card and a G-Sync monitor, open the **NVIDIA Control Panel > Set up G-SYNC** and choose **Enable for windowed and full screen mode**. Without it, G-Sync may not work in borderless.

`ArkhamSmooth.log` says if G-Sync is active during the game and which option is chosen in the panel, on lines that start with `G-Sync`. To go back to normal full screen, set `BorderlessWindow=0` in `ArkhamSmooth.ini`.

## Linux and Steam Deck

> [!CAUTION]
> **Nobody has played with this package on Linux yet.** In GE-Proton 11-20, the game's own exe loaded the mod and began to prepare the shaders. A small test program in place of the game then passed every check: all 32,413 shaders prepared, and the changes to the game's code, the subtitles and the borderless window working. That used a software renderer, not a video card. Reports are welcome in [Issues](https://github.com/Vevo999/ArkhamAsylumSmooth---Shader-Stutter-and-Traversal-Stutter-Fix/issues).

1. Close the game. On the Steam Deck, switch to Desktop Mode.
2. In Steam, right-click the game and choose **Properties > Compatibility**, then **Proton 11** or **GE-Proton 11**.
3. In **General > Launch Options**, paste:
   ```
   WINEDLLOVERRIDES="dinput8,d3d9=n,b" %command%
   ```
4. Choose **Manage > Browse local files** and open `Binaries`. If `dinput8.dll` or `d3d9.dll` are already there, save a copy of them first.
5. Extract everything in the Linux zip into `Binaries`.
6. Turn off every other fps limiter, the Steam Deck's frame limit and MangoHud's included.
7. Open the game and wait for the shaders.

- **Video driver:** DXVK 3 asks for Mesa 25.0 or newer on AMD, 25.1 on Intel, and 575.51.02 on NVIDIA ([DXVK's list](https://github.com/doitsujin/dxvk/wiki/Driver-support)).
- **Steam Deck screen:** set `VrrMargin=0` and `FpsCap=60` (90 on the OLED model) in `ArkhamSmooth.ini`.
- **Object distance:** the Linux package comes with `DrawDistance=150` and `LodDistance=150`, to spare weaker video cards. On a strong PC, set both to 0, which chooses by the processor as on Windows.
- **The game does not open:** delete `d3d9.dll`. The game then uses Proton's own, without the shader preparation.
- **Uninstall:** as on Windows, and remove the launch option.

## Works with the Advanced Launcher

ArkhamSmooth is made to work with the [Advanced Launcher](https://www.nexusmods.com/batmanarkhamasylum/mods/117) by Neato, and the two are used together on the test PC. Choose resolution, MSAA, shadows and PhysX in the launcher as usual.

ArkhamSmooth decides these settings instead of the launcher. Change them in `ArkhamSmooth.ini`:

| Setting | With ArkhamSmooth | In `ArkhamSmooth.ini` |
|---|---|---|
| Fps limit | The one you set in the launcher. `FpsCap=1000` uses ArkhamSmooth's own limiter instead, 5% below your monitor's Hz. `ExternalLimiter=1` leaves it to RivaTuner or another program | `FpsCap`, `VrrMargin`, `ExternalLimiter` |
| Full screen | Borderless window | `BorderlessWindow` |
| VSync | Off. Without G-Sync or FreeSync, set it to 1 if the image tears | `VSync` |
| Mouse smoothing | Off | `DirectMouse` |
| Texture memory | Chosen by your video card and RAM | `[Override:...]` sections |
| Distance at which objects appear | 200 to 400% of the game's on Windows, by the processor | `DrawDistance` |
| Distance at which models get simpler | 200 to 300% on Windows, by the processor | `LodDistance` |

## What it does

- Prepares all of the game's shaders before the first play.
- Loads and unloads areas in smaller steps per frame, and reads the game files into RAM ahead of time.
- Sends the textures of a new room to the video card before they are seen, a little per frame.
- Draws the subtitles with their own letters at the real size of the screen, sharp at 4K. Alphabets that these letters lack use the game's own.
- Has an optional fps limiter of its own that follows your monitor's Hz (`FpsCap=1000`).
- Lowers the delay of the controls: removes a queued frame when the PC has time to spare, and turns off mouse smoothing.
- Shows objects, trees and scenery from farther away, so fewer of them pop in.
- Splits the search of the game's memory cleaning over several threads.
- Keeps prepared PhysX cloth, so each piece stalls the game less.
- Adapts to the PC: monitor, video card, memory and processor.

It changes the game only in memory, never its program or data files on disk. If a part of the game's code is not found, that change stays off.

It does not remove every stutter. On the test PC (4K, 240 Hz monitor), with a limit of 200 fps, a 173-second session of version 0.3.3 averaged 196.7 fps, loading included. 99% of the frames took 6.8 ms or less, and 32 hitches were logged, most of them while loading.

## If something goes wrong

Change these in `ArkhamSmooth.ini`:

- **An object flickers when it appears:** `AsyncPipelines=0`
- **Low fps in open areas:** `DrawDistance=100` and `LodDistance=100`
- **Areas appear late:** `LoadSliceUs=0`
- **Subtitles too large or too small:** `SubtitleScale=80` or `130`, and 0 for the game's own
- **Trouble with the borderless window:** `BorderlessWindow=0`. If the screen then turns black, `ExclusiveFullscreen=0` too
- **The game does not open:** `Renderer=windows`
- **The game crashes:** try `UnloadSliceUs=0`, then `ClothAhead=0`, `GcThreads=0`, `ClothCache=0` and `FastEvents=0`

`ArkhamSmooth.log` lists the stutters and what was happening in each one. It contains folder paths, which can include your Windows user name, so check it before sharing. The log is in Portuguese.

**Uninstall:** delete the `ArkhamSmooth` folder, `ArkhamSmooth.ini`, `ArkhamSmooth.log`, `README-LEIAME.txt`, `dinput8.dll` and `d3d9.dll`, then put back the files you saved in step 2. If you changed options inside the game, check them in the launcher.

## Build

`src/build.sh` builds `dinput8.dll` and the shader preparer with mingw-w64 (i686). `d3d9.dll` is DXVK 3.2.1 with [this patch](third-party/dxvk/dxvk-3.2.1-async-asylum.patch), built for 32-bit as DXVK's own instructions describe. The simulator in `test` needs files from your own copy of the game, which are not included.

## Credits and legal

This is an unofficial fan project. It is not affiliated with or endorsed by Warner Bros., Rocksteady or DC. Batman: Arkham Asylum and the art on the cover belong to their owners. No game files are included, and you need your own copy of the game.

[DXVK](https://github.com/doitsujin/dxvk) is by Philip Rebohle and contributors, under the [zlib license](third-party/dxvk/LICENSE). The `d3d9.dll` here is a modified version, so please do not report its problems to DXVK. The subtitle letters come from [Rokkitt](https://github.com/googlefonts/RokkittFont), under the [SIL Open Font License](third-party/rokkitt/OFL.txt).
