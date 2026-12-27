// Managed textures with the d3d9.dll of this package: they must reach the video card before their
// first draw, a little in each frame, and look the same as when a draw uploads them.
#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <vector>
struct Stats { UINT32 size, ahead, parts, time, longest, atDraw, atDrawTime, frameDraw, longestDraw, pending; };
static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAILED %s\n", #x); failed++; } } while (0)
static DWORD Colour(int t, int level) { return 0xff000000 | (t * 37 & 255) << 16 | (t * 91 & 255) << 8 | (level * 50 + t & 255); }
static void Fill(IDirect3DTexture9* x, int t, int size, int levels, int from = 0) {
    for (int l = from; l < levels; l++) {
        D3DLOCKED_RECT r; if (FAILED(x->LockRect(l, &r, 0, 0))) { failed++; continue; }
        for (int y = 0; y < size >> l; y++) for (int i = 0; i < size >> l; i++) ((DWORD*)((char*)r.pBits + y * r.Pitch))[i] = Colour(t, l);
        x->UnlockRect(l);
    }
}
int main() {
    setvbuf(stdout, 0, _IONBF, 0);
    WNDCLASSW wc = {}; wc.lpfnWndProc = DefWindowProcW; wc.lpszClassName = L"t"; RegisterClassW(&wc);
    HWND w = CreateWindowW(L"t", L"t", WS_POPUP | WS_VISIBLE, 0, 0, 64, 64, 0, 0, 0, 0);
    HMODULE m = LoadLibraryW(L"d3d9.dll"); auto uploads = (void(__cdecl*)(Stats*))GetProcAddress(m, "ArkhamSmoothUploads");
    IDirect3D9* d3d = ((IDirect3D9*(WINAPI*)(UINT))GetProcAddress(m, "Direct3DCreate9"))(D3D_SDK_VERSION); if (!uploads || !d3d) { printf("FAILED no renderer\n"); return 2; }
    D3DPRESENT_PARAMETERS pp = {}; pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow = w; pp.BackBufferWidth = pp.BackBufferHeight = 64; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    IDirect3DDevice9* dev = nullptr; if (FAILED(d3d->CreateDevice(0, D3DDEVTYPE_HAL, w, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &dev))) { printf("FAILED device\n"); return 3; }
    IDirect3DSurface9 *rt, *sys; dev->CreateRenderTarget(16, 16, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &rt, 0); dev->CreateOffscreenPlainSurface(16, 16, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &sys, 0);
    auto look = [&](IDirect3DTexture9* x, int level) {
        IDirect3DSurface9* back; dev->GetRenderTarget(0, &back); dev->SetRenderTarget(0, rt); dev->BeginScene();
        dev->SetTexture(0, x); dev->SetSamplerState(0, D3DSAMP_MAXMIPLEVEL, level); dev->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
        dev->SetRenderState(D3DRS_LIGHTING, 0); dev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1); dev->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
        const float s = 16 * 256.f / 65536; (void)s; const float v[4][6] = {{0, 0, 0, 1, 0, 0}, {16, 0, 0, 1, .01f, 0}, {0, 16, 0, 1, 0, .01f}, {16, 16, 0, 1, .01f, .01f}};
        dev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, 24); dev->EndScene(); dev->SetRenderTarget(0, back); back->Release();
        dev->GetRenderTargetData(rt, sys); D3DLOCKED_RECT r; sys->LockRect(&r, 0, D3DLOCK_READONLY); const DWORD c = ((DWORD*)r.pBits)[5] | 0xff000000; sys->UnlockRect(); dev->SetTexture(0, 0); return c; };
    const int N = 48, S = 1024, L = 5; std::vector<IDirect3DTexture9*> x(N); Stats a = {sizeof(a)};
    for (int t = 0; t < N; t++) { CHECK(SUCCEEDED(dev->CreateTexture(S, S, L, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &x[t], 0))); Fill(x[t], t, S, L); }
    D3DLOCKED_RECT held; x[3]->LockRect(1, &held, 0, 0);             // open while the frames go by
    x[5]->Release(); x[5] = nullptr;                                 // gone before it was sent
    int frames = 0; do { dev->Present(0, 0, 0, 0); Sleep(5); uploads(&a); frames++; } while (a.pending > 1 && frames < 3000);
    printf("%u textures ahead in %d frames, %u parts, %.1f ms, longest %.2f ms, %u waiting, %u at a draw\n", a.ahead, frames, a.parts, a.time / 1000., a.longest / 1000., a.pending, a.atDraw);
    CHECK(a.ahead == N - 2 && a.pending == 1 && a.atDraw == 0 && frames > 10);
    x[3]->UnlockRect(1); dev->Present(0, 0, 0, 0);
    // The first draws are left out while their pipeline is made in the background.
    for (int i = 0; i < 1000 && look(x[1], 0) != Colour(1, 0); i++) { dev->Present(0, 0, 0, 0); Sleep(5); }
    int wrong = 0; for (int t = 0; t < N; t++) if (x[t]) for (int l = 0; l < L; l += 2) { const DWORD c = look(x[t], l); if (c != Colour(t, l) && ++wrong <= 6) printf("texture %d level %d: %08lx, not %08lx\n", t, l, c, Colour(t, l)); }
    uploads(&a); printf("wrong colours %d, %u at a draw\n", wrong, a.atDraw); CHECK(!wrong && a.atDraw <= 1);
    // Changed again, and drawn at once; then changed in one level only and sent ahead.
    Fill(x[7], 99, S, L); CHECK(look(x[7], 0) == Colour(99, 0)); uploads(&a); CHECK(a.atDraw >= 1);
    Fill(x[8], 55, S, 3, 2); for (int i = 0; i < 20; i++) dev->Present(0, 0, 0, 0); const UINT32 before = (uploads(&a), a.atDraw);
    CHECK(look(x[8], 2) == Colour(55, 2) && look(x[8], 0) == Colour(8, 0)); uploads(&a); CHECK(a.atDraw == before && a.pending == 0);
    for (auto t : x) if (t) t->Release();
    dev->Release(); printf(failed ? "%d failed\n" : "ALL OK\n", failed); return failed;
}
