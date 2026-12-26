// ArkhamSmooth shader precompiler. dinput8.dll runs it before the game creates
// its graphics device. It has the game's file name, in a subfolder, because both
// DXVK and the video driver keep one shader cache per exe name.
//
// The first process shows the progress window and reads the shader files. It
// starts worker processes, one at a time, that create every shader through the
// same DXVK files the game uses. A worker ends when its 32-bit address space
// fills up and the next one continues from there.
#include <windows.h>
#include <commctrl.h>
#include <d3d9.h>
#include <x86intrin.h>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>
#include "clothcooker.h"
#include "precompile.h"
#include "shaderpack.h"

namespace {
const int kMaxDevices = 3;
const LONG kChunk = 1500;              // items between two saved positions
const LONG kWorkerBudget = 16000;      // shaders per worker process at most
const SIZE_T kMinFree = (SIZE_T)1400 << 20;
const int kMaxSkips = 64;
enum { EXIT_OK = 0, EXIT_NO_DEVICE = kProbeNoDevice, EXIT_NO_DATA = 44 };   // abort() exits with 3

struct Shared {
    volatile LONG next;         // everything before this item is compiled
    volatile LONG created;      // items handed to DXVK by the current worker
    volatile LONG rejected;
    volatile LONG stop;
    volatile LONG closed;       // the worker released its devices
    volatile LONG current[kMaxDevices];
    LONG budget;                // for the next worker
    LONG skips, skip[kMaxSkips];
    DWORD total, blobBytes;
    // followed by ShaderRef[total], blob bytes
};

std::wstring g_self, g_exeName, g_helperDir, g_gameDir, g_stateDir;
HANDLE g_log = INVALID_HANDLE_VALUE;

void Log(const char* fmt, ...) {
    if (g_log == INVALID_HANDLE_VALUE) return;
    char b[600];
    SYSTEMTIME t; GetLocalTime(&t);
    int n = snprintf(b, 40, "[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond);
    va_list a; va_start(a, fmt);
    int m = vsnprintf(b + n, sizeof(b) - n - 2, fmt, a);
    va_end(a);
    n += m < 0 ? 0 : m; if (n > (int)sizeof(b) - 3) n = sizeof(b) - 3;
    b[n++] = '\r'; b[n++] = '\n';
    DWORD w; WriteFile(g_log, b, n, &w, nullptr);
}

void InitPaths() {
    wchar_t p[MAX_PATH];
    GetModuleFileNameW(nullptr, p, MAX_PATH);
    g_self = p;
    size_t s = g_self.find_last_of(L'\\');
    g_exeName = g_self.substr(s + 1);
    g_helperDir = g_self.substr(0, s + 1);
    g_gameDir = g_self.substr(0, g_self.find_last_of(L'\\', s - 1) + 1);
    g_stateDir = StateDir(g_gameDir);
}

// ---------------------------------------------------------------- worker
struct View {
    Shared* s; const ShaderRef* shaders; const uint8_t* blobs;
    explicit View(void* p) {
        s = (Shared*)p;
        shaders = (const ShaderRef*)(s + 1);
        blobs = (const uint8_t*)(shaders + s->total);
    }
};

typedef IDirect3D9*(WINAPI* Create9Fn)(UINT);

IDirect3D9* OpenDirect3D9(const std::wstring& dir) {
    HMODULE m = LoadLibraryExW((dir + L"d3d9.dll").c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    auto create = m ? (Create9Fn)(void*)GetProcAddress(m, "Direct3DCreate9") : nullptr;
    return create ? create(D3D_SDK_VERSION) : nullptr;
}

// The same kind of device as the game's, on a window that is never shown.
IDirect3DDevice9* OpenDevice(IDirect3D9* d3d) {
    HWND w = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 16, 16, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    D3DPRESENT_PARAMETERS p = {};
    p.BackBufferWidth = p.BackBufferHeight = 16;
    p.BackBufferFormat = D3DFMT_A8R8G8B8;
    p.BackBufferCount = 1;
    p.SwapEffect = D3DSWAPEFFECT_DISCARD;
    p.hDeviceWindow = w;
    p.Windowed = TRUE;
    p.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    IDirect3DDevice9* d = nullptr;
    HRESULT h = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, w, D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_MULTITHREADED | D3DCREATE_FPU_PRESERVE, &p, &d);
    return SUCCEEDED(h) ? d : nullptr;
}

bool CreateShader(IDirect3DDevice9* d, int stage, const void* code) {
    // DXVK takes the shader over when it is created, so it can be let go at once.
    IUnknown* made = nullptr;
    HRESULT h = stage ? d->CreateVertexShader((const DWORD*)code, (IDirect3DVertexShader9**)&made) : d->CreatePixelShader((const DWORD*)code, (IDirect3DPixelShader9**)&made);
    if (made) made->Release();
    return SUCCEEDED(h);
}

SIZE_T FreeAddressSpace() {
    MEMORYSTATUSEX m; m.dwLength = sizeof(m);
    return GlobalMemoryStatusEx(&m) ? (SIZE_T)m.ullAvailVirtual : 0;
}

struct Feed { View* v; IDirect3DDevice9* gpu; int slot; volatile LONG* cursor; LONG end; };

DWORD WINAPI FeedThread(void* p) {
    Feed& f = *(Feed*)p;
    Shared* s = f.v->s;
    std::vector<uint8_t> code;
    for (unsigned n = 1; !s->stop; n++) {
        if (n % 16 == 0 && FreeAddressSpace() < kMinFree) break;
        LONG i = InterlockedIncrement(f.cursor) - 1;
        if (i >= f.end) break;
        s->current[f.slot] = i;
        bool skip = false;
        for (LONG k = 0; k < s->skips; k++) skip = skip || s->skip[k] == i;
        const ShaderRef& r = f.v->shaders[i];
        // The copy is aligned, and what follows the shader in the file stays out of reach.
        code.assign(f.v->blobs + r.offset, f.v->blobs + r.offset + r.size);
        bool ok = !skip && CreateShader(f.gpu, r.stage, code.data());
        if (!ok) InterlockedIncrement(&s->rejected);
        InterlockedIncrement(&s->created);
        s->current[f.slot] = -1;
    }
    return 0;
}

ULONGLONG CpuTime() {
    FILETIME c, e, k, u;
    GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
    return (((ULONGLONG)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((ULONGLONG)u.dwHighDateTime << 32) | u.dwLowDateTime);
}

// DXVK compiles in its own threads and does not say when they finish. They are
// done when the process stops using the processor.
void WaitCompiled() {
    typedef BOOL(WINAPI * CyclesFn)(HANDLE, PULONG64);
    static CyclesFn cycles = (CyclesFn)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "QueryProcessCycleTime");
    ULONGLONG start = GetTickCount64();
    for (int quiet = 0; quiet < 4 && GetTickCount64() - start < 300000;) {
        ULONG64 c0 = 0, c1 = 0;
        ULONGLONG t0 = CpuTime(), w0 = __rdtsc();
        if (cycles) cycles(GetCurrentProcess(), &c0);
        Sleep(30);
        if (cycles) cycles(GetCurrentProcess(), &c1);
        bool busy = CpuTime() != t0 || (c1 - c0) * 33 > __rdtsc() - w0;     // over 3% of one core
        quiet = busy ? 0 : quiet + 1;
    }
}

int Worker(const wchar_t* mapName) {
    HANDLE h = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, mapName);
    void* p = h ? MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, 0) : nullptr;
    if (!p) return EXIT_NO_DATA;
    View v(p);
    Shared* s = v.s;
    SYSTEM_INFO si; GetSystemInfo(&si);
    int want = si.dwNumberOfProcessors >= 16 ? 3 : si.dwNumberOfProcessors >= 8 ? 2 : 1;
    std::vector<IDirect3DDevice9*> gpus;
    IDirect3D9* d3d = OpenDirect3D9(g_gameDir);
    for (int i = 0; d3d && i < want; i++) {
        IDirect3DDevice9* d = OpenDevice(d3d);
        if (!d) break;
        gpus.push_back(d);
    }
    if (gpus.empty()) return EXIT_NO_DEVICE;
    LONG used = 0, total = (LONG)s->total;
    while (s->next < total && !s->stop) {
        LONG a = s->next, b = std::min(a + kChunk, total);
        volatile LONG cursor = a;
        std::vector<Feed> feeds;
        for (size_t i = 0; i < gpus.size(); i++) feeds.push_back({&v, gpus[i], (int)i, &cursor, b});
        std::vector<HANDLE> t;
        for (auto& f : feeds) t.push_back(CreateThread(nullptr, 0, FeedThread, &f, 0, nullptr));
        WaitForMultipleObjects((DWORD)t.size(), t.data(), TRUE, INFINITE);
        for (HANDLE x : t) CloseHandle(x);
        WaitCompiled();
        InterlockedExchange(&s->next, cursor < b ? cursor : b);
        used += s->next - a;
        if (used >= s->budget || FreeAddressSpace() < kMinFree) break;
    }
    // Releasing the devices writes DXVK's cache file and the driver's cache.
    for (auto d : gpus) d->Release();
    d3d->Release();
    InterlockedExchange(&s->closed, 1);
    return EXIT_OK;
}

// ---------------------------------------------------------------- probe
int Probe(bool windows) {
    static const char kMarker[] = PROBE_MARKER;
    __asm__ __volatile__("" : : "r"(kMarker));     // keeps it in the file
    SetEnvironmentVariableW(L"DXVK_LOG_PATH", g_stateDir.c_str());
    std::wstring dir = g_gameDir;
    if (windows) {
        wchar_t p[MAX_PATH];
        GetSystemDirectoryW(p, MAX_PATH);
        dir = std::wstring(p) + L"\\";
    }
    IDirect3D9* d3d = OpenDirect3D9(dir);
    IDirect3DDevice9* dev = d3d ? OpenDevice(d3d) : nullptr;
    if (!dev) return EXIT_NO_DEVICE;
    // A 32-bit program is told 4 GB at most, which is more than the game can use anyway.
    ULONGLONG bytes = dev->GetAvailableTextureMem();
    dev->Release();
    // Nothing else is closed: a driver that crashes while it unloads would spoil the answer.
    TerminateProcess(GetCurrentProcess(), kProbeOk | (DWORD)std::min<ULONGLONG>(bytes >> 20, 0xFFFF));
    return EXIT_NO_DEVICE;
}

// ---------------------------------------------------------------- window
// The window speaks Portuguese on a Windows in Portuguese and English on all others.
const wchar_t* Say(const wchar_t* pt, const wchar_t* en) {
    static const bool portuguese = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_PORTUGUESE;
    return portuguese ? pt : en;
}
HWND g_wnd, g_text, g_bar, g_button;
volatile LONG g_skip, g_finished;

LRESULT CALLBACK WndProc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_CLOSE || (m == WM_COMMAND && (HWND)b == g_button)) {
        InterlockedExchange(&g_skip, 1);
        EnableWindow(g_button, FALSE);
        SetWindowTextW(g_text, Say(L"Salvando o que j\u00e1 foi preparado...", L"Saving what is ready..."));
        return 0;
    }
    if (m == WM_CTLCOLORSTATIC) return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    return DefWindowProcW(w, m, a, b);
}

void CreateUi() {
    INITCOMMONCONTROLSEX ic = {sizeof(ic), ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&ic);
    SetProcessDPIAware();
    HDC dc = GetDC(nullptr); int dpi = GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(nullptr, dc);
    auto px = [&](int v) { return MulDiv(v, dpi, 96); };
    WNDCLASSW c = {};
    c.lpfnWndProc = WndProc; c.hInstance = GetModuleHandleW(nullptr); c.lpszClassName = L"ArkhamSmoothPrecompile";
    c.hbrBackground = GetSysColorBrush(COLOR_WINDOW); c.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&c);
    RECT r = {0, 0, px(480), px(180)};
    DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&r, style, FALSE);
    int cw = r.right - r.left, ch = r.bottom - r.top;
    g_wnd = CreateWindowExW(WS_EX_APPWINDOW, c.lpszClassName, Say(L"ArkhamSmooth: preparando os shaders", L"ArkhamSmooth: preparing the shaders"), style, (GetSystemMetrics(SM_CXSCREEN) - cw) / 2,
                            (GetSystemMetrics(SM_CYSCREEN) - ch) / 2, cw, ch, nullptr, nullptr, c.hInstance, nullptr);
    g_text = CreateWindowW(L"STATIC", Say(L"Lendo os shaders do jogo...", L"Reading the game's shaders..."), WS_CHILD | WS_VISIBLE, px(20), px(16), px(440), px(70), g_wnd, nullptr, c.hInstance, nullptr);
    g_bar = CreateWindowW(PROGRESS_CLASSW, L"", WS_CHILD | WS_VISIBLE, px(20), px(92), px(440), px(22), g_wnd, nullptr, c.hInstance, nullptr);
    g_button = CreateWindowW(L"BUTTON", Say(L"Jogar agora e continuar na pr\u00f3xima vez", L"Play now and continue next time"), WS_CHILD | WS_VISIBLE | WS_TABSTOP, px(180), px(130), px(280), px(32), g_wnd, nullptr, c.hInstance, nullptr);
    HFONT f = CreateFontW(-px(14), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    for (HWND w : {g_text, g_button}) SendMessageW(w, WM_SETFONT, (WPARAM)f, TRUE);
    SendMessageW(g_bar, PBM_SETRANGE32, 0, 1000);
    ShowWindow(g_wnd, SW_SHOW);
    SetForegroundWindow(g_wnd);
}

void ShowProgress(LONG done, LONG total, LONG base, ULONGLONG since) {
    static ULONGLONG last;
    ULONGLONG now = GetTickCount64();
    if (now - last < 500 || g_skip) return;
    last = now;
    wchar_t eta[80], t[400];
    wcscpy(eta, Say(L"calculando o tempo restante", L"working out the time left"));
    if (now - since > 15000 && done > base) {
        double s = (double)(now - since) / 1000 * (total - done) / (done - base);
        if (s < 60) wcscpy(eta, Say(L"falta menos de 1 minuto", L"less than 1 minute left"));
        else swprintf(eta, 80, Say(L"faltam cerca de %d min", L"about %d min left"), (int)(s / 60 + 0.5));
    }
    swprintf(t, 400, Say(L"%ld de %ld (%d%%), %ls.\n\nIsto acontece s\u00f3 na primeira vez e depois de atualizar o driver de v\u00eddeo. O jogo abre sozinho no final.",
             L"%ld of %ld (%d%%), %ls.\n\nThis happens only the first time and after a video driver update. The game opens by itself at the end."),
             done, total, (int)(100.0 * done / total), eta);
    SetWindowTextW(g_text, t);
    SendMessageW(g_bar, PBM_SETPOS, (WPARAM)(1000.0 * done / total), 0);
}

// ---------------------------------------------------------------- coordinator
bool ReadAll(const std::wstring& path, std::vector<uint8_t>& o) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = GetFileSize(h, nullptr), got = 0;
    o.resize(n);
    bool ok = n && ReadFile(h, o.data(), n, &got, nullptr) && got == n;
    CloseHandle(h);
    return ok;
}

HANDLE LoadShaders(const wchar_t* mapName, Shared*& s) {
    ShaderIndex x;
    // The large file goes first, so that its order, material by material, stays as it is.
    for (const wchar_t* name : {L"RefShaderCache-PC-D3D-SM3.upk", L"GlobalShaderCache-PC-D3D-SM3.bin"}) {
        std::vector<uint8_t> file;
        const unsigned before = x.found;
        if (ReadAll(g_gameDir + kCookedDir + name, file)) IndexShaders(file.data(), file.size(), x);
        if (x.found == before) Log("%ls: nenhum shader encontrado", name);
    }
    if (x.shaders.empty()) return nullptr;
    const SIZE_T refs = x.shaders.size() * sizeof(ShaderRef), size = sizeof(Shared) + refs + x.blobs.size();
    HANDLE h = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD)size, mapName);
    uint8_t* p = h ? (uint8_t*)MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, 0) : nullptr;
    if (!p) { Log("sem memoria para a lista de shaders"); return nullptr; }
    s = (Shared*)p;
    s->total = (DWORD)x.shaders.size(); s->blobBytes = (DWORD)x.blobs.size();
    for (auto& c : s->current) c = -1;
    s->budget = kWorkerBudget;
    memcpy(p + sizeof(Shared), x.shaders.data(), refs);
    memcpy(p + sizeof(Shared) + refs, x.blobs.data(), x.blobs.size());
    Log("%u shaders no jogo, %lu diferentes", x.found, s->total);
    return h;
}

void AppendEnv(const wchar_t* name, const wchar_t* add) {
    wchar_t v[1024];
    DWORD n = GetEnvironmentVariableW(name, v, 1024);
    std::wstring r = n && n < 1024 ? std::wstring(v) + L";" + add : add;
    SetEnvironmentVariableW(name, r.c_str());
}

// Undoes a cache write that a crashed worker may have left half done, which
// would make DXVK discard the whole cache.
bool RestoreLut(ULONGLONG good) {
    std::wstring path = DxvkCachePath(g_exeName, L"lut");
    if (FileBytes(path) <= good) return true;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER p; p.QuadPart = (LONGLONG)good;
    bool ok = SetFilePointerEx(h, p, nullptr, FILE_BEGIN) && SetEndOfFile(h);
    CloseHandle(h);
    return ok;
}

DWORD WINAPI CoordinatorThread(void*) {
    ULONGLONG t0 = GetTickCount64();
    PrecompileState st = CurrentPrecompileState(g_gameDir, g_exeName);
    wchar_t mapName[64];
    swprintf(mapName, 64, L"Local\\ArkhamSmooth_%lu", GetCurrentProcessId());
    Shared* s = nullptr;
    HANDLE map = LoadShaders(mapName, s);
    if (!map) { st.failures++; SavePrecompileState(g_gameDir, st); InterlockedExchange(&g_finished, 1); return 0; }
    st.total = s->total;
    if (st.next > st.total) st.next = 0;
    InterlockedExchange(&s->next, (LONG)st.next);
    LONG base = s->next;
    ULONGLONG since = GetTickCount64();
    Log("inicio em %ld de %lu, leitura em %.1fs", base, s->total, (since - t0) / 1000.0);

    AppendEnv(L"DXVK_CONFIG", L"dxvk.enableGraphicsPipelineLibrary = True");   // only the parts the game links, not full pipelines
    SetEnvironmentVariableW(L"DXVK_LOG_PATH", g_stateDir.c_str());
    // Workers end together with this process.
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));

    int crashes = 0, sameSpot = 0;
    bool failed = false;
    while (s->next < (LONG)s->total && !g_skip) {
        LONG start = s->next;
        ULONGLONG lut = FileBytes(DxvkCachePath(g_exeName, L"lut"));
        InterlockedExchange(&s->created, 0);
        InterlockedExchange(&s->closed, 0);
        for (auto& c : s->current) c = -1;
        std::wstring cmd = L"\"" + g_self + L"\" --worker " + mapName;
        STARTUPINFOW si = {}; si.cb = sizeof(si);
        PROCESS_INFORMATION pi;
        if (!CreateProcessW(g_self.c_str(), &cmd[0], nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, g_gameDir.c_str(), &si, &pi)) {
            Log("nao foi possivel iniciar, erro %lu", GetLastError()); failed = true; break;
        }
        AssignProcessToJobObject(job, pi.hProcess);
        ResumeThread(pi.hThread); CloseHandle(pi.hThread);
        ULONGLONG moved = GetTickCount64(); LONG seen = -1;
        bool hung = false;
        while (WaitForSingleObject(pi.hProcess, 100) == WAIT_TIMEOUT) {
            if (g_skip) InterlockedExchange(&s->stop, 1);
            LONG c = s->created + s->next;
            if (c != seen) { seen = c; moved = GetTickCount64(); }
            else if (GetTickCount64() - moved > 360000) { hung = true; TerminateProcess(pi.hProcess, 99); }
            LONG done = start + s->created;
            ShowProgress(done > (LONG)s->total ? (LONG)s->total : done, (LONG)s->total, base, since);
        }
        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
        if (code == EXIT_NO_DEVICE || code == EXIT_NO_DATA) { Log("falha ao iniciar o DXVK, codigo %lu", code); failed = true; break; }
        if (code != EXIT_OK || !s->closed || (s->next == start && !g_skip)) {
            LONG reached = s->next;
            Log("interrompido entre %ld e %ld, em %ld %ld %ld, codigo 0x%lx%s", reached, reached + kChunk, s->current[0], s->current[1], s->current[2], code, hung ? " (travado)" : "");
            if (lut) RestoreLut(lut);
            for (LONG c : s->current) if (c >= 0 && s->skips < kMaxSkips) s->skip[s->skips++] = c;
            sameSpot = reached == start ? sameSpot + 1 : 1;
            // The entries of this worker were undone, so it starts over, except when
            // one group keeps failing: then that group is left out.
            if (sameSpot >= 3) { InterlockedExchange(&s->next, reached + kChunk < (LONG)s->total ? reached + kChunk : (LONG)s->total); sameSpot = 0; }
            else InterlockedExchange(&s->next, start);
            s->budget = std::max(s->budget / 2, 1000L);      // it may have run out of memory
            if (++crashes >= 12) { failed = true; break; }
            continue;
        }
        ULONGLONG bin = FileBytes(DxvkCachePath(g_exeName, L"bin"));
        if (bin < st.cacheBytes) {
            // This DXVK did not accept the old cache and began a new one.
            Log("o DXVK descartou o cache antigo, preparando tudo de novo");
            InterlockedExchange(&s->next, 0);
            base = 0; since = GetTickCount64();
            st.next = 0; st.cacheBytes = 0;
            SavePrecompileState(g_gameDir, st);
            continue;
        }
        st.next = (unsigned)s->next;
        st.cacheBytes = bin;
        SavePrecompileState(g_gameDir, st);
        Log("%u de %lu prontos em %.0fs, %ld recusados, cache %u MB", st.next, s->total, (GetTickCount64() - since) / 1000.0, s->rejected, (unsigned)(st.cacheBytes >> 20));
    }
    st.failures = failed ? st.failures + 1 : 0;
    SavePrecompileState(g_gameDir, st);
    Log(failed ? "terminou com erro" : g_skip ? "adiado pelo usuario" : "concluido");
    InterlockedExchange(&g_finished, 1);
    return 0;
}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);   // a crash must not stop on a dialog
    InitPaths();
    if (__argc == 3 && !wcscmp(__wargv[1], L"--worker")) return Worker(__wargv[2]);
    if (__argc == 6 && !wcscmp(__wargv[1], L"--cloth")) return ClothCooker(__wargv + 2);
    if (__argc == 2 && !wcscmp(__wargv[1], L"--probe")) return Probe(false);
    if (__argc == 2 && !wcscmp(__wargv[1], L"--probe-windows")) return Probe(true);
    if (__argc != 2 || wcscmp(__wargv[1], L"--precompile")) {
        MessageBoxW(nullptr, Say(L"Este programa \u00e9 aberto pelo jogo. Abra o Batman: Arkham Asylum.", L"The game opens this program. Start Batman: Arkham Asylum instead."), L"ArkhamSmooth", MB_ICONINFORMATION);
        return 1;
    }
    CreateMutexW(nullptr, FALSE, L"Local\\ArkhamSmoothPrecompile");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 1;
    g_log = CreateFileW((g_stateDir + L"precompile.log").c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr);
    CreateUi();
    HANDLE t = CreateThread(nullptr, 0, CoordinatorThread, nullptr, 0, nullptr);
    while (!g_finished) {
        MsgWaitForMultipleObjects(1, &t, FALSE, 200, QS_ALLINPUT);
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    return 0;
}
