#include "borderless.h"
#include "config.h"
#include "stats.h"

namespace {
HWND volatile g_window;
int g_ticks;                          // worker thread only

bool MonitorOf(HWND w, RECT& r) {
    MONITORINFO mi; mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTOPRIMARY), &mi)) return false;
    r = mi.rcMonitor;
    return true;
}

// The program in front, without its folder.
std::string ProgramOf(HWND w) {
    DWORD id = 0; GetWindowThreadProcessId(w, &id);
    char path[MAX_PATH] = ""; DWORD n = sizeof(path);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    if (p) { if (!QueryFullProcessImageNameA(p, 0, path, &n)) *path = 0; CloseHandle(p); }
    const char* name = strrchr(path, '\\');
    return name ? name + 1 : "outro programa";
}
}

bool BorderlessRequest(D3DPRESENT_PARAMETERS& p, HWND w) {
    if (!g_cfg.borderlessWindow || p.Windowed || !w) return false;
    RECT r;
    if (!MonitorOf(w, r)) return false;
    const UINT width = r.right - r.left, height = r.bottom - r.top;
    // The mouse of the game counts in pixels of the window, so the picture has to have its size.
    if (p.BackBufferWidth != width || p.BackBufferHeight != height) {
        LogLine("janela sem bordas: a resolucao do jogo e %ux%u e a da tela %ux%u, fica a tela cheia comum", p.BackBufferWidth, p.BackBufferHeight, width, height);
        return false;
    }
    p.Windowed = TRUE;
    p.FullScreen_RefreshRateInHz = 0;    // has to be 0 for a window
    return true;
}

void BorderlessFit(HWND w) {
    RECT r;
    if (!MonitorOf(w, r)) return;
    const LONG style = GetWindowLongW(w, GWL_STYLE), ex = GetWindowLongW(w, GWL_EXSTYLE);
    const LONG plain = (style & ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) | WS_POPUP;
    const LONG plainEx = ex & ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE);
    if (plain != style) SetWindowLongW(w, GWL_STYLE, plain);
    if (plainEx != ex) SetWindowLongW(w, GWL_EXSTYLE, plainEx);
    // The thread of the window may be waiting for this one, so do not wait for it.
    const bool other = GetWindowThreadProcessId(w, nullptr) != GetCurrentThreadId();
    SetWindowPos(w, HWND_NOTOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top,
                 SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOOWNERZORDER | (other ? SWP_ASYNCWINDOWPOS : 0));
    LogLine("janela sem bordas: %ldx%ld em %ld,%ld", r.right - r.left, r.bottom - r.top, r.left, r.top);
    g_window = w;
}

// A window of the launcher may still be in front when the game opens. The exclusive mode took the
// front by itself. Windows refuses when the player has moved on to another program.
void BorderlessTick() {
    HWND w = g_window;
    if (!w || g_ticks > 5) return;
    HWND front = GetForegroundWindow();
    if (front == w) { g_ticks = 6; return; }
    if (g_ticks++ == 5) { LogLine("aviso: a janela do jogo nao ficou na frente"); return; }
    if (g_ticks == 1) LogLine("janela sem bordas: na frente estava %s", front ? ProgramOf(front).c_str() : "nenhum programa");
    if (IsWindowVisible(w)) SetForegroundWindow(w);
}
