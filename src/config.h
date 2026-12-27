#pragma once
#include <string>
#include <vector>

struct Override { std::string section, key, value; };

struct Config {
    bool prefetch = true, memoryCache = true, gamepadFix = true;
    bool affinityFix = true, log = true, precompile = true, asyncPipelines = true, fastEvents = true, clothCache = true, clothAhead = true, vsync = false, evenFrames = true, exclusiveFullscreen = true, borderlessWindow = true, directMouse = true, lowLatency = true, smoothTest = false, ownCores = false, spreadPurge = true, hitchDetail = false;
    bool externalLimiter = false;         // RivaTuner or the like sets the pace: no other limit
    unsigned prefetchMaxMB = 16000, memoryCacheMB = 128, fpsCap = 0, vrrMargin = 5, loadSliceUs = 2000, unloadSliceUs = 1000, subtitleScale = 100, drawDistance = 0, lodDistance = 0, gcThreads = 4;
    enum { AUTO, DXVK, WINDOWS } renderer = AUTO;
    std::vector<Override> overrides, inputOverrides;   // for the engine and the input ini
};

bool IEquals(const std::string& a, const std::string& b);

extern Config g_cfg;

// Text files may be ANSI, UTF-8 or UTF-16. The engine writes UTF-16 when a path or a name
// has characters outside the Windows code page. Decode returns the text without its mark,
// and Encode puts it back in the same form.
enum TextForm { TEXT_PLAIN, TEXT_UTF8, TEXT_UTF16 };
bool DecodeText(std::string& text, TextForm& form);
void EncodeText(std::string& text, TextForm form);

// Lowers the texture pool to what the video card and the RAM can hold. 0 = not known.
// Returns the value in use, 0 when there is none.
unsigned FitTexturePool(std::vector<Override>& ov, unsigned videoMB, unsigned ramMB);

// Sets or adds one value.
void SetOverride(std::vector<Override>& ov, const char* section, const char* key, const char* value);

Config ParseConfig(const std::string& text);
// The last value of a key, whatever its section; empty when it is not there.
std::string IniValue(const std::string& text, const char* key);

// Returns ini text with the overrides applied. With insertMissing, keys that
// are absent are added; otherwise only existing keys are replaced. With
// ownLimiter, the frame rate limiter of the game is turned off.
std::string PatchIni(const std::string& text, const std::vector<Override>& ov, bool insertMissing, bool ownLimiter);
