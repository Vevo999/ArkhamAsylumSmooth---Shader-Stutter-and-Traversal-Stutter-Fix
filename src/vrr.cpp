#include <windows.h>
#include "vrr.h"
#include "stats.h"

namespace {
// From nvapi.h and nvapi_interface.h, which NVIDIA publishes: https://github.com/NVIDIA/nvapi
struct VrrInfo { DWORD version, flags, reserved[4]; };
const DWORD kVersion = sizeof(VrrInfo) | 1 << 16;
typedef void* (__cdecl* QueryFn)(DWORD id);
typedef int (__cdecl* InitializeFn)();
typedef int (__cdecl* DisplayIdFn)(const char* name, DWORD* id);
typedef int (__cdecl* VrrInfoFn)(DWORD display, VrrInfo* info);

// The choice in the NVIDIA Control Panel: off, full screen only, or windows too.
typedef int (__cdecl* SessionFn)(void** session);
typedef int (__cdecl* CloseFn)(void* session);
typedef int (__cdecl* BaseProfileFn)(void* session, void** profile);
typedef int (__cdecl* GetSettingFn)(void* session, void* profile, DWORD id, void* setting);
#pragma pack(push, 4)
struct Setting {
    DWORD version; WCHAR name[2048]; DWORD id, type, location, isPredefined, hasPredefined;
    union { DWORD value; BYTE room[4100]; } predefined, current;
};
#pragma pack(pop)
static_assert(sizeof(Setting) == 0x3020, "size of NVDRS_SETTING_V1");

void LogPanel(QueryFn query) {
    auto create = (SessionFn)query(0x0694D52E); auto load = (CloseFn)query(0x375DBD6B); auto close = (CloseFn)query(0xDAD9CFF8);
    auto base = (BaseProfileFn)query(0xDA8466A0); auto get = (GetSettingFn)query(0x73BF8338);
    if (!create || !load || !close || !base || !get) return;
    void *session = nullptr, *profile = nullptr;
    if (create(&session)) return;
    static Setting s; s.version = sizeof(Setting) | 1 << 16;
    int result = load(session);
    if (!result) result = base(session, &profile);
    if (!result) result = get(session, profile, 0x1194F158, &s);      // VRR_MODE
    if (result) LogLine("G-Sync no Painel NVIDIA: valor padrao ou nao lido (%d)", result);
    else LogLine("G-Sync no Painel NVIDIA: %s", s.current.value == 2 ? "janela e tela cheia" : s.current.value == 1 ? "SO tela cheia, falta marcar a janela" : "desligado");
    // How the driver shows a Vulkan window: by itself, or through DXGI as DirectX games do.
    if (profile) {
        s.version = sizeof(Setting) | 1 << 16;
        const int method = get(session, profile, 0x20D690F8, &s);
        if (method) LogLine("metodo do Vulkan no Painel NVIDIA: valor padrao ou nao lido (%d)", method);
        else LogLine("metodo do Vulkan no Painel NVIDIA: %lu (0 = nativo, 1 = DXGI, 2 = automatico)", s.current.value);
    }
    close(session);
}

bool g_tried;
DisplayIdFn g_displayId;
VrrInfoFn g_vrrInfo;
DWORD g_last = ~0u;
}

void VrrCheck(HWND window) {
    if (!window) return;
    // G-Sync rests while the game is in the back.
    DWORD front = 0; GetWindowThreadProcessId(GetForegroundWindow(), &front);
    if (front != GetCurrentProcessId()) return;
    if (!g_tried) {
        g_tried = true;
        // The driver has loaded it when there is a card of theirs.
        HMODULE m = GetModuleHandleW(L"nvapi.dll");
        QueryFn query = m ? (QueryFn)(void*)GetProcAddress(m, "nvapi_QueryInterface") : nullptr;
        InitializeFn initialize = query ? (InitializeFn)query(0x0150E828) : nullptr;
        if (initialize && !initialize()) {
            g_displayId = (DisplayIdFn)query(0xAE457190);
            g_vrrInfo = (VrrInfoFn)query(0xDF8FDA57);
            LogPanel(query);
        }
    }
    if (!g_displayId || !g_vrrInfo) return;
    MONITORINFOEXA mi; mi.cbSize = sizeof(mi);
    DWORD display = 0;
    VrrInfo info = {kVersion, 0, {}};
    if (!GetMonitorInfoA(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &mi) || g_displayId(mi.szDevice, &display)) return;
    const int result = g_vrrInfo(display, &info);
    const DWORD now = result ? 0x80000000u | (DWORD)result : info.flags & 31;
    if (now == g_last) return;
    g_last = now;
    if (result) { LogLine("G-Sync: o driver nao respondeu (%d)", result); return; }
    const VrrState s = VrrFrom(info.flags);
    LogLine("G-Sync: %s; possivel %d, pedido %d, monitor no modo %d", s.active ? "ativo, o monitor acompanha o fps" : "NAO esta ativo, o monitor fica em Hz fixos",
            s.possible, s.requested, s.inMode);
}
