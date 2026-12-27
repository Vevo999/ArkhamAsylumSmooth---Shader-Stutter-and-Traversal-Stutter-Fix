// The rules that adapt to the PC: monitor, processor, video memory, text files.
// i686-w64-mingw32-g++ -std=c++17 -O2 -msse2 -static -o test-pc.exe test-pc.cpp config.cpp limiter.cpp loadslice.cpp framelag.cpp smoothtest.cpp subtitles.cpp gamecode.cpp frameparts.cpp
#include "config.h"
#include "subtitles.h"
#include "gamecode.h"
#include <cmath>
#include "framelag.h"
#include "limiter.h"
#include "distance.h"
#include "vrr.h"
#include "loadslice.h"
#include "frameparts.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
void LogLine(const char*, ...) {}
LONGLONG Now() { LARGE_INTEGER q; QueryPerformanceCounter(&q); return q.QuadPart; }
bool IsMainThread() { return true; }
Config g_cfg;
static int bad;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); bad++; } } while (0)
static std::string Utf16(const char* s) { std::string r("\xFF\xFE"); for (; *s; s++) { r += *s; r += '\0'; } return r; }
int main() {
    // Monitor.
    CHECK(LimiterFps(200, 5, 240, false) == 200);
    CHECK(LimiterFps(200, 5, 144, false) == 136);
    CHECK(LimiterFps(200, 5, 60, false) == 57);
    { const unsigned hz[] = {75, 100, 120, 165, 170, 180, 210, 211, 360, 540}, want[] = {71, 95, 114, 156, 161, 171, 199, 200, 200, 200}; for (int i = 0; i < 10; i++) CHECK(LimiterFps(200, 5, hz[i], false) == want[i]); }
    CHECK(LimiterFps(200, 5, 0, false) == 200 && LimiterFps(1000, 5, 0, false) == 200 && LimiterFps(90, 5, 0, false) == 90);
    { const unsigned hz[] = {60, 75, 120, 144, 165, 180, 240, 360, 480}, want[] = {57, 71, 114, 136, 156, 171, 228, 342, 456}; for (int i = 0; i < 9; i++) CHECK(LimiterFps(1000, 5, hz[i], false) == want[i]); }
    CHECK(LimiterFps(200, 0, 60, false) == 200);
    CHECK(LimiterFps(200, 5, 59, true) > 60);        // 59.94 Hz with VSync
    CHECK(LimiterFps(200, 5, 240, true) == 200);
    // Loading time per frame.
    CHECK(LoadSliceFor(2000, 5000) == 2000);
    CHECK(LoadSliceFor(2000, 3000) == 2000);
    CHECK(LoadSliceFor(2000, 1e6 / 136) > 2900 && LoadSliceFor(2000, 1e6 / 136) < 3000);
    CHECK(LoadSliceFor(2000, 1e6 / 57) == 5000);
    CHECK(LoadSliceFor(8000, 5000) == 8000);
    // Subtitles: the same share of the picture everywhere, never smaller than the game's.
    CHECK(SubtitleScaleFor(1280, 720, 100) == 1 && SubtitleScaleFor(800, 600, 100) == 1 && SubtitleScaleFor(3840, 2160, 0) == 1);
    CHECK(SubtitleScaleFor(1920, 1080, 100) == 1.5 && SubtitleScaleFor(3840, 2160, 100) == 3 && SubtitleScaleFor(3440, 1440, 100) == 2 && SubtitleScaleFor(5120, 1440, 100) == 2);
    CHECK(std::fabs(SubtitleScaleFor(1280, 800, 130) - 1.28) < 0.001 && std::fabs(SubtitleScaleFor(3840, 2160, 130) - 3.84) < 0.001);
    // The frame between the controls and the picture: gone with time to spare, back when it costs fps.
    { LagRule r; LONGLONG t = 0; int i = 0; while (r.Next(400, 1000, t += 1000, 1000000) && i < 1000) i++; CHECK(i >= 60 && i < 100 && !r.overlap);
      i = 0; while (!r.Next(980, 1000, t += 1000, 1000000) && i < 1000) i++; CHECK(i < 200 && r.overlap);
      i = 0; while (r.Next(400, 1000, t += 1000, 1000000) && i < 100000) i++; CHECK(i > 4500 && !r.overlap); }
    { LagRule r; LONGLONG t = 0; while (r.Next(400, 1000, t += 1000, 1000000)) {} r.Hold(t + 3000000); const LONGLONG held = t; CHECK(r.overlap); while (r.Next(400, 1000, t += 1000, 1000000)) {} CHECK(t - held >= 3000000 && t - held < 3200000); }
    { StreamRule r; int waits = 0, most = 0, row = 0; for (int i = 0; i < 1000; i++) { const bool w = r.Wait(1300, 1000); waits += w; row = w ? row + 1 : 0; most = std::max(most, row); } CHECK(most == 2 && waits > 100 && waits <= 200 && !StreamRule().Wait(1100, 1000) && StreamRule().Wait(1300, 1000) && !StreamRule().Wait(1300, 0)); }
    { LagRule r; for (int i = 0; i < 500; i++) r.Next(990, 1000, i * 1000, 1000000); CHECK(r.overlap); }      // a slow PC keeps the game's way
    // Finding code: once, with addresses left out, up to the last byte.
    { const BYTE c[] = {1, 0xE8, 9, 9, 9, 9, 7, 0xE8, 1, 2, 3, 4, 8}; CHECK(FindCode(c, 13, "E8????????07") == 2 && FindCode(c, 13, "E8????????08") == 8 && !FindCode(c, 13, "E8????????") && !FindCode(c, 12, "E8????????08") && !FindCode(c, 13, "E8????????09")); }
    // Texture memory.
    struct { unsigned video, ram, want; } pools[] = {{32000, 32000, 2047}, {4096, 16000, 2047}, {3400, 16000, 1700}, {2048, 16000, 1024},
        {1024, 16000, 512}, {128, 16000, 256}, {0, 0, 2047}, {0, 16000, 2047}, {8000, 4000, 1000}};
    for (auto& p : pools) {
        std::vector<Override> ov = {{"TextureStreaming", "PoolSize", "2047"}};
        CHECK(FitTexturePool(ov, p.video, p.ram) == p.want && ov[0].value == std::to_string(p.want));
    }
    std::vector<Override> ov = {{"TextureStreaming", "PoolSize", "800"}};
    CHECK(FitTexturePool(ov, 8000, 16000) == 800);
    ov.clear();
    CHECK(FitTexturePool(ov, 1024, 16000) == 0 && ov.empty());
    // Settings.
    CHECK(ParseConfig("[Main]\nRenderer=Windows\n").renderer == Config::WINDOWS && ParseConfig("[Main]\nRenderer=dxvk\n").renderer == Config::DXVK);
    CHECK(ParseConfig("[Main]\nFpsCap=90\n").renderer == Config::AUTO);
    { const Config c = ParseConfig("[Main]\nDrawDistance=0\nLodDistance=5000\n"), d = ParseConfig("[Main]\nDrawDistance=50\n"); CHECK(c.drawDistance == 0 && c.lodDistance == 1000 && d.drawDistance == 100 && d.lodDistance == 0); }
    CHECK(ParseConfig("").exclusiveFullscreen && !ParseConfig("[Main]\nExclusiveFullscreen=0\n").exclusiveFullscreen);
    CHECK(VrrFrom(0x13).active && VrrFrom(0x13).inMode && !VrrFrom(6).active && VrrFrom(6).requested);
    CHECK(DistanceFor(4, false) == 200 && DistanceFor(8, true) == 250 && DistanceFor(16, false) == 400 && DistanceFor(16, true) == 300);
    CHECK(SmallObjectPoints(25, 1, 600) == 25 && SmallObjectPoints(25, 2, 720) == 12.5f && std::fabs(SmallObjectPoints(25, 4, 2160) - 2.0833f) < 0.001f);
    // The game's own limiter, which holds the launcher's value, only stays when ours is off.
    { std::vector<Override> none; const char* ini = "[Engine.GameEngine]\r\nbSmoothFrameRate=TRUE\r\nMaxSmoothedFrameRate=90\r\n";
      CHECK(PatchIni(ini, none, true, true).find("bSmoothFrameRate=FALSE") != std::string::npos);
      CHECK(PatchIni(ini, none, true, false).find("bSmoothFrameRate=TRUE") != std::string::npos); }
    // Text forms: the same change arrives in each one.
    const char* ini = "[SystemSettings]\r\nUseVsync=False\r\nName=x\r\n";
    const std::string want = "[SystemSettings]\r\nUseVsync=True\r\nName=x\r\n";
    ov = {{"SystemSettings", "UseVsync", "True"}};
    std::string in[] = {ini, std::string("\xEF\xBB\xBF") + ini, Utf16(ini)}, out[] = {want, "\xEF\xBB\xBF" + want, Utf16(want.c_str())};
    for (int i = 0; i < 3; i++) {
        TextForm f; std::string t = in[i];
        CHECK(DecodeText(t, f) && f == i);
        t = PatchIni(t, ov, true, true);
        EncodeText(t, f);
        CHECK(t == out[i]);
    }
    const wchar_t* names = L"Path=C:\\Users\\\x0416\x0443\x043a\\\x738b\r\n";     // Cyrillic and Chinese
    std::string t("\xFF\xFE"); t.append((const char*)names, wcslen(names) * 2);
    const std::string before = t; TextForm f;
    CHECK(DecodeText(t, f)); EncodeText(t, f); CHECK(t == before);
    t = "\xE9t\xE9=1\r\n";                                // ANSI
    CHECK(DecodeText(t, f) && f == TEXT_PLAIN && t.size() == 7);
    // What is left in a frame goes to the loading of areas, and never less than the game's own share.
    CHECK(PartsBudgetFor(2000, 4386, 2200, 0) == 1786 && PartsBudgetFor(2000, 4386, 1000, 0) == 2000 && PartsBudgetFor(2000, 4386, 4300, 0) == 1315);
    CHECK(PartsBudgetFor(2000, 4386, 2200, 1700) == 657 && PartsBudgetFor(5000, 16667, 3000, 0) == 5000 && PartsBudgetFor(2000, 0, 3000, 0) == 2000);
    puts(bad ? "wrong" : "ok");
    return bad;
}
