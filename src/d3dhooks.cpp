#define COBJMACROS
#include "d3dhooks.h"
#include "config.h"
#include "limiter.h"
#include "stats.h"
#include "crispfont.h"
#include "distance.h"
#include "subtitles.h"
#include "borderless.h"
#include <d3d9.h>

namespace {
template <class T> bool PatchSlot(void* obj, int slot, T hook, T* real) {
    void** vt = *(void***)obj;
    // Hook each slot once: an overlay may chain on top of this hook, and hooking
    // again would make the two call each other forever.
    if (*real) return true;
    DWORD old;
    if (!VirtualProtect(&vt[slot], sizeof(void*), PAGE_READWRITE, &old)) return false;
    *real = (T)vt[slot];
    InterlockedExchangePointer(&vt[slot], (void*)hook);
    VirtualProtect(&vt[slot], sizeof(void*), old, &old);
    return true;
}

typedef HRESULT(WINAPI* Present9Fn)(void*, const RECT*, const RECT*, HWND, const RGNDATA*);
Present9Fn r_Present9;
bool g_synced9;
// A frame may be handed over through the device or through its swap chain, and the device of
// DXVK passes it on to the swap chain. Either way it counts once.
bool g_presenting;                       // render thread only
IDirect3DDevice9* g_device9;
template <class F> HRESULT Count(F present) {
    if (g_presenting) return present();
    g_presenting = true;
    if (g_device9) CrispFrame(g_device9);
    LimiterPresent(g_synced9);
    LONGLONG s = Now(); HRESULT h = present(); StatsPresent(s, Now());
    g_presenting = false;
    return h;
}
HRESULT WINAPI H_Present9(void* t, const RECT* a, const RECT* b, HWND w, const RGNDATA* r) {
    return Count([&] { return r_Present9(t, a, b, w, r); });
}
typedef HRESULT(WINAPI* PresentChain9Fn)(void*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
PresentChain9Fn r_PresentChain9;
HRESULT WINAPI H_PresentChain9(void* t, const RECT* a, const RECT* b, HWND w, const RGNDATA* r, DWORD f) {
    return Count([&] { return r_PresentChain9(t, a, b, w, r, f); });
}

typedef HRESULT(WINAPI* Tex9Fn)(void*, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, void**, HANDLE*);
Tex9Fn r_Tex9;
HRESULT WINAPI H_Tex9(void* t, UINT w, UINT h, UINT l, DWORD u, D3DFORMAT f, D3DPOOL p, void** o, HANDLE* s) { ScopedStat st(ST_TEXTURE); return r_Tex9(t, w, h, l, u, f, p, o, s); }
// A shader that DXVK already has in its cache takes about 0.02 ms to create and
// a new one over 1 ms, so slow ones are those the precompiler missed.
struct ShaderStat {
    LONGLONG t = Now();
    ~ShaderStat() { LONGLONG d = Now() - t; StatAdd(ST_SHADER, d); StatsShader(d); }
};
typedef HRESULT(WINAPI* Shader9Fn)(void*, const DWORD*, void**);
Shader9Fn r_VS9, r_PS9;
HRESULT WINAPI H_VS9(void* t, const DWORD* c, void** o) { ShaderStat s; return r_VS9(t, c, o); }
HRESULT WINAPI H_PS9(void* t, const DWORD* c, void** o) { ShaderStat s; return r_PS9(t, c, o); }

void Prepare(D3DPRESENT_PARAMETERS* p, HWND focus) {
    if (!p) return;
    if (!g_cfg.vsync) p->PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    g_synced9 = p->PresentationInterval != D3DPRESENT_INTERVAL_IMMEDIATE;
    if (p->hDeviceWindow || focus) LimiterWindow(p->hDeviceWindow ? p->hDeviceWindow : focus);
}

HWND WindowOf(const D3DPRESENT_PARAMETERS& p) {
    if (p.hDeviceWindow) return p.hDeviceWindow;
    D3DDEVICE_CREATION_PARAMETERS c = {};
    return g_device9 && SUCCEEDED(g_device9->GetCreationParameters(&c)) ? c.hFocusWindow : nullptr;
}

// The game's gamma table does nothing in a window, so say when there is one that matters.
typedef void(WINAPI* Gamma9Fn)(void*, UINT, DWORD, const D3DGAMMARAMP*);
Gamma9Fn r_Gamma9;
void WINAPI H_Gamma9(void* t, UINT chain, DWORD f, const D3DGAMMARAMP* g) {
    static bool told;
    if (g && !told && g_cfg.borderlessWindow && abs((int)g->red[128] - 128 * 257) > 600) {
        told = true;
        LogLine("aviso: o jogo pediu um ajuste de brilho que nao vale em janela (%u)", g->red[128]);
    }
    r_Gamma9(t, chain, f, g);
}

// Opens the picture with a window in place of the exclusive mode, and with what the game asked
// for if that fails. The game keeps its own parameters, so it still takes itself for full screen.
template <class F> HRESULT OpenPicture(D3DPRESENT_PARAMETERS* p, HWND w, F open) {
    if (!p) return open(p);
    D3DPRESENT_PARAMETERS asked = *p, mine = *p;
    if (BorderlessRequest(mine, w)) {
        HRESULT h = open(&mine);
        if (SUCCEEDED(h)) {
            *p = mine; p->Windowed = asked.Windowed; p->FullScreen_RefreshRateInHz = asked.FullScreen_RefreshRateInHz;
            BorderlessFit(w);
            return h;
        }
        LogLine("janela sem bordas: recusada (0x%08lx), fica a tela cheia comum", h);
    }
    return open(p);
}

// Leaving the window or changing the options goes through here, with new parameters.
typedef HRESULT(WINAPI* Reset9Fn)(void*, D3DPRESENT_PARAMETERS*);
Reset9Fn r_Reset9;
HRESULT WINAPI H_Reset9(void* t, D3DPRESENT_PARAMETERS* p) {
    Prepare(p, nullptr);
    HRESULT h = OpenPicture(p, p ? WindowOf(*p) : nullptr, [&](D3DPRESENT_PARAMETERS* q) { return r_Reset9(t, q); });
    if (p && SUCCEEDED(h)) { SubtitlesPicture(p->BackBufferWidth, p->BackBufferHeight); DistancePicture(p->BackBufferHeight); }
    if (p) LogLine("DX9: imagem %ux%u MSAA=%u janela pedida=%d resultado=0x%08lx", p->BackBufferWidth, p->BackBufferHeight, p->MultiSampleType, p->Windowed, h);
    return h;
}

typedef HRESULT(WINAPI* CreateDevice9Fn)(void*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
CreateDevice9Fn r_CreateDevice9;
HRESULT WINAPI H_CreateDevice9(void* t, UINT a, D3DDEVTYPE ty, HWND w, DWORD f, D3DPRESENT_PARAMETERS* p, IDirect3DDevice9** o) {
    Prepare(p, w);
    CrispForget(); g_device9 = nullptr;
    HRESULT h = OpenPicture(p, p && p->hDeviceWindow ? p->hDeviceWindow : w, [&](D3DPRESENT_PARAMETERS* q) { return r_CreateDevice9(t, a, ty, w, f, q, o); });
    LogLine("DX9: criar dispositivo flags=0x%lx resultado=0x%08lx", f, h);
    if (p) LogLine("DX9: imagem %ux%u MSAA=%u janela pedida=%d", p->BackBufferWidth, p->BackBufferHeight, p->MultiSampleType, p->Windowed);
    if (SUCCEEDED(h) && o && *o) {
        g_device9 = *o;
        if (p) { SubtitlesPicture(p->BackBufferWidth, p->BackBufferHeight); DistancePicture(p->BackBufferHeight); }
        PatchSlot(*o, 16, &H_Reset9, &r_Reset9);
        PatchSlot(*o, 17, &H_Present9, &r_Present9);
        IDirect3DSwapChain9* chain = nullptr;
        if (SUCCEEDED((*o)->GetSwapChain(0, &chain)) && chain) {
            PatchSlot(chain, 3, &H_PresentChain9, &r_PresentChain9);
            chain->Release();
        }
        PatchSlot(*o, 21, &H_Gamma9, &r_Gamma9);
        PatchSlot(*o, 23, &H_Tex9, &r_Tex9);
        PatchSlot(*o, 91, &H_VS9, &r_VS9);
        PatchSlot(*o, 106, &H_PS9, &r_PS9);
    }
    return h;
}
}

static HMODULE g_d3d9;
void UseDirect3D9(HMODULE m) { g_d3d9 = m; }

void* WINAPI Hook_Direct3DCreate9(UINT sdk) {
    BeforeDirect3D9();
    typedef void*(WINAPI * Fn)(UINT);
    static Fn real = (Fn)(void*)GetProcAddress(g_d3d9 ? g_d3d9 : GetModuleHandleW(L"d3d9.dll"), "Direct3DCreate9");
    void* o = real ? real(sdk) : nullptr;
    if (o) PatchSlot(o, 16, &H_CreateDevice9, &r_CreateDevice9);
    else LogLine("DX9: o DirectX 9 nao abriu");
    return o;
}
