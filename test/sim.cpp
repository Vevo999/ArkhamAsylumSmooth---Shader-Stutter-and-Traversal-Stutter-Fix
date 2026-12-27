// Stand-in for the game: its own main loop and window, around the real code bytes of
// ShippingPC-BmGame.exe, which are read from the game's exe into the place they have there.
// argv: <game exe> <seconds> [shift]   shift: moves the code, as another version of the exe would
#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>
#include "gc.h"
__attribute__((section(".game"))) BYTE game[0x26d2000];           // 0x401000
#define V(va) ((BYTE*)(ULONG_PTR)((va) + g_shift))
static DWORD g_shift;
extern "C" { extern void* peekSlot __asm__("__imp__PeekMessageW@20"); extern IMAGE_DOS_HEADER __ImageBase; }
static int bad;
#define CHECK(x) do { bool ok_ = (x); printf("%s %s\n", ok_ ? "ok    " : "FAILED", #x); if (!ok_) bad++; } while (0)
static LONGLONG now() { LARGE_INTEGER q; QueryPerformanceCounter(&q); return q.QuadPart; }
static LONGLONG freq;
static void Jump(DWORD va, void* to) { BYTE* p = V(va); p[0] = 0xE9; DWORD d = (DWORD)to - (DWORD)(p + 5); memcpy(p + 1, &d, 4); }

// _CIpow of the game's C library, without the power: the base stays.
__attribute__((naked)) static void F_Pow() { __asm__("fstp %st(0)\n ret"); }
static float gotLimit; static int slices;
extern "C" void __cdecl FakeLoader(int, float l) { gotLimit = l; slices++; LONGLONG t = now(); while (now() - t < freq / 5000) {} }

struct Rect { int a, b, c, d; };
struct Target { void* const* vt; };
static int picW = 3840, picH = 2160;
static unsigned __thiscall SizeX(void*) { return picW; }
static unsigned __thiscall SizeY(void*) { return picH; }
static void __thiscall None(void*) {}
static void* const vt[] = {(void*)&None, (void*)&None, (void*)&SizeX, (void*)&SizeY};
struct Canvas { float alpha; Target* target; int a[3]; void* hit; int more[3]; void* stack; int count, room; };
struct Drawn { float x, y, s; std::wstring text; };
static std::vector<Drawn> drawn; static Rect splitRect; static int wrapWidth, freed, plain;
static char engine[0x200], font[0x200];
// Letters of the DLL: the game's three functions are replaced by ones that keep the corners.
struct Corner { float p[4], uv[2], c[4]; };
static std::vector<Corner> corners; static std::vector<int> order; static void* gameTexture; static int batches;
static float stack[1][20]; static BYTE rhiTexture[64], rhiSampler[64], ftexture[0x200], utexture[0x100];
extern "C" {
void __thiscall F_Trim(void*, Canvas*, Rect*) {}
void __thiscall F_Split(void*, Rect* r) { splitRect = *r; }
void __thiscall F_Draw(void*, Canvas*, const wchar_t*, Rect*, const void*) { plain++; }
struct Line { const wchar_t* t; int n, m, rest[4]; };
int __cdecl F_Wrap(const wchar_t* t, void*, int w, void* out) { static Line l[2]; l[0] = {L"um", 3, 3, {}}; l[1] = {t, 5, 5, {}}; wrapWidth = w; void** o = (void**)out; o[0] = l; ((int*)out)[1] = 2; return 2; }
void __thiscall F_Free(void*) { freed++; }
int __cdecl F_DrawString(void*, float x, float y, const wchar_t* t, void* f, const void*, float sx, float, float, void*) { if (f == font) drawn.push_back({x, y, sx, t}); return 0; }
void __cdecl F_StringSize(void*, int* w, int* h, const wchar_t*, const wchar_t* t) { *w = 10 * (int)wcslen(t); *h = 24; }
void* __thiscall F_Batch(void*, int element, void* texture, int blend) { if (element == 1 && blend == 2) { gameTexture = texture; batches++; } return &corners; }
int __thiscall F_Vertex(void*, const float* p, const float* uv, const float* c, DWORD) { Corner k; memcpy(k.p, p, 16); memcpy(k.uv, uv, 8); memcpy(k.c, c, 16); corners.push_back(k); return (int)corners.size() - 1; }
void __thiscall F_Triangle(void*, int a, int b, int c, void* t, int) { if (t == gameTexture) { order.push_back(a); order.push_back(b); order.push_back(c); } }
void* __thiscall F_LargeFont(void* e, int) { return e == engine ? font : nullptr; }
}
template <class F> F Site(DWORD va) { BYTE* p = V(va); DWORD d; memcpy(&d, p + 1, 4); return p[0] == 0xE8 ? (F)(p + 5 + d) : nullptr; }

// PhysX, as far as the game calls it to prepare cloth.
struct Bytes { BYTE* data; int count, room; };
struct Stream { void** functions; Bytes* bytes; int position; };
static int* cookedAt;
#define cooked (*cookedAt)
static Stream& __thiscall F_Store(Stream* s, const void* p, DWORD n) { Bytes& b = *s->bytes; b.data = (BYTE*)realloc(b.data, b.count + n); memcpy(b.data + b.count, p, n); b.count += n; return *s; }
// Creates the cloth mesh from the bytes: keeps them, so that they can be compared.
static std::vector<std::string> meshes;
static void* __thiscall F_CreateMesh(void*, Stream* s) { meshes.push_back(std::string((char*)s->bytes->data, s->bytes->count)); return (void*)meshes.size(); }
// The game's function that creates the cloth of a component, up to the mesh, which is the game's own code.
static void* __thiscall HeapRealloc_(void*, void* p, DWORD n, DWORD) { return realloc(p, n); }
static void __thiscall HeapFree_(void*, void* p) { free(p); }
static int inits;
static void __thiscall F_Init(char* c, void*) { inits++; float s = *(float*)(c + 0x170) * *(float*)(c + 0x174); *(void**)(c + 0x39C) = ((void*(__thiscall*)(void*, float))V(0xD59B60))(*(void**)(c + 0x1B0), s); }
// Areas.
static std::vector<char*> leaving; static int removed, ended; static bool endedAll; static char* actorsOf[4];
static void __thiscall F_End(char*, void*) { ended++; LONGLONG t = now(); while (now() - t < freq / 10000) {} }
static void __thiscall F_Remove(char*, char* s) { removed++; *(DWORD*)(s + 0x54) &= ~1; endedAll = ended >= 60; }
static void __thiscall F_Stream(char* world, void*); 
template <class F> static F SiteOf(DWORD va) { BYTE* p = V(va); int d; memcpy(&d, p + 1, 4); return (F)(p + 5 + d); }
static void __thiscall F_Stream(char* world, void*) { for (char* s : leaving) if (*(DWORD*)(s + 0x54) & 1) SiteOf<void(__thiscall*)(char*, char*)>(0x9D0EAF)(world, s); }
// Objects that go: the game's own cleaning, search by name and "begin destroy", over objects of ours.
namespace go {
static const int N = 6000; static char* o[N]; static int begunNow, attachedNow, freedAll, wrong; static gc::Array* list;
static void __thiscall Mark(void*, DWORD, DWORD) { for (int i = 0; i < N; i++) if (i % 6) *(DWORD*)(o[i] + 0xC) |= 2; }
static void Begin(char* p) { ((void(__thiscall*)(char*))V(0x5D7270))(p); }
static void __thiscall Resource(char* p) { begunNow++; Begin(p); }
static void __thiscall Clear(char* p, int) { if (p[0x50]) wrong++; p[0x50] = 1; LONGLONG t = now(); while (now() - t < freq / 200000) {} }
static void __thiscall Linker(char*, int, int) {}
static int __thiscall Ready(char*) { return 1; }
static void __thiscall Finish(char* p) { if (!(*(DWORD*)(p + 8) & 0x8000)) wrong++; *(DWORD*)(p + 8) |= 0x10000; }
static void* __thiscall Delete(char* p, int) { list->data[*(int*)(p + 4)] = nullptr; freedAll++; *(DWORD*)(p + 0xC) = 0; return p; }
static void __thiscall Detach(char* p, int) { attachedNow++; p[0x44] &= ~1; }
static void __thiscall Nothing(void*) {}
static void __thiscall Clear2(void*, int, int) {}
}
static LRESULT CALLBACK Proc(HWND w, UINT m, WPARAM a, LPARAM b) { return DefWindowProcW(w, m, a, b); }
extern "C" __declspec(dllimport) HRESULT WINAPI DirectInput8Create(HINSTANCE, DWORD, REFIID, void**, IUnknown*);
void* volatile keep = (void*)&DirectInput8Create;
// The game's own limit, at 200 fps: the DLL is told about the wait through the changed instruction.
static LONGLONG limitStart; static int limitWrong;
__attribute__((target("sse2"), noinline)) static void GameLimit() {
    if (V(0x15064AB)[0] == 0xE9 || V(0x150649E)[0] != 0xE8) { limitStart = now(); return; }
    int d; memcpy(&d, V(0x150649F), 4); BYTE* const to = V(0x15064A3) + d;
    const LONGLONG t = now(); const float ask = std::max(0.f, (float)(1 / 200.0 - (double)(t - limitStart) / freq)); float back = -1, got = -1;
    __asm__ volatile("mov %%esp, %%edi\n sub $32, %%esp\n and $-8, %%esp\n movss %3, %%xmm0\n movss %%xmm0, 16(%%esp)\n xorps %%xmm0, %%xmm0\n call *%2\n movss %%xmm0, %0\n mov 16(%%esp), %%eax\n mov %%edi, %%esp\n mov %%eax, %1"
        : "=m"(got), "=m"(back) : "S"(to), "m"(ask) : "eax", "ecx", "edx", "edi", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7", "memory", "cc");
    if (got != back || (got != ask && got != 0)) limitWrong++;
    while (now() - t < got * freq) {}
    limitStart = now();
}
int main(int argc, char** argv) {
    LoadLibraryExW(L"APEX_Destructible.dll", nullptr, DONT_RESOLVE_DLL_REFERENCES);   // from your own copy of the game, if there
    setvbuf(stdout, 0, _IONBF, 0);
    LARGE_INTEGER q; QueryPerformanceFrequency(&q); freq = q.QuadPart;
    const double seconds = atof(argv[2]); g_shift = argc > 3 ? strtoul(argv[3], 0, 0) : 0;
    FILE* f = fopen(argv[1], "rb"); if (!f) return 9;
    std::vector<BYTE> exe(0x25d4000); fread(&exe[0], 1, exe.size(), f); fclose(f);     // raw offsets are the same as in memory
    DWORD old; VirtualProtect(game, sizeof(game), PAGE_EXECUTE_READWRITE, &old);
    if (g_shift) {
        // Relocated as a whole: every address in the image moves with it.
        IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)&exe[((IMAGE_DOS_HEADER*)&exe[0])->e_lfanew];
        std::vector<BYTE> all; f = fopen(argv[1], "rb"); fseek(f, 0, SEEK_END); all.resize(ftell(f)); fseek(f, 0, SEEK_SET); fread(&all[0], 1, all.size(), f); fclose(f);
        auto d = nt->OptionalHeader.DataDirectory[5];
        DWORD raw = 0; auto s = IMAGE_FIRST_SECTION(nt);
        for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) if (d.VirtualAddress >= s[i].VirtualAddress && d.VirtualAddress < s[i].VirtualAddress + s[i].SizeOfRawData) raw = d.VirtualAddress - s[i].VirtualAddress + s[i].PointerToRawData;
        for (DWORD o = 0; o + 8 < d.Size;) {
            auto b = (IMAGE_BASE_RELOCATION*)&all[raw + o]; if (!b->SizeOfBlock) break;
            WORD* w = (WORD*)(b + 1);
            for (DWORD i = 0; i < (b->SizeOfBlock - 8) / 2; i++) if (w[i] >> 12 == 3) { DWORD at = b->VirtualAddress + (w[i] & 0xFFF); if (at + 4 <= exe.size()) *(DWORD*)&exe[at] += g_shift; }
            o += b->SizeOfBlock;
        }
    }
    memcpy(game + g_shift, &exe[0x1000], exe.size() - 0x1000);

    // The game's own function that empties the queue, with the imports it uses. Peek goes through
    // this program's import table, which the DLL changed.
    *(void**)V(0x1e299a8) = peekSlot;
    *(void**)V(0x1e299ac) = (void*)&DispatchMessageW;
    *(void**)V(0x1e299b0) = (void*)&TranslateMessage;
    auto nt = (IMAGE_NT_HEADERS*)((BYTE*)&__ImageBase + __ImageBase.e_lfanew);
    VirtualProtect(nt, 4096, PAGE_READWRITE, &old);
    auto sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) if (!memcmp(sec[i].Name, ".game", 5)) sec[i].Characteristics |= IMAGE_SCN_MEM_EXECUTE;
    volatile LONG* lag = (volatile LONG*)V(0x26C0B8C); *lag = 1;
    auto pump = (void(__cdecl*)())V(0x5ECF90);

    // The loader is replaced only after the DLL has looked at it.
    WNDCLASSW wc = {}; wc.lpfnWndProc = Proc; wc.lpszClassName = L"sim"; RegisterClassW(&wc);
    HWND w = CreateWindowW(L"sim", L"sim", WS_POPUP | WS_VISIBLE, 0, 0, 320, 200, 0, 0, 0, 0);
    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION); if (!d3d) return 8;
    D3DPRESENT_PARAMETERS pp = {}; pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow = w; pp.BackBufferWidth = 320; pp.BackBufferHeight = 200; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    IDirect3DDevice9* dev = nullptr;
    HRESULT h = d3d->CreateDevice(0, D3DDEVTYPE_HAL, w, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &dev);
    printf("device %lx\n", h); if (FAILED(h)) return 7;
    // Before the DLL changes the search: what the game's own code leaves behind.
    const int kRounds = 12; gc::Bench bench; gc::U want[kRounds]; double plainMs[kRounds], msNow;
    bench.Init(V(0x400000), 60000, Jump); for (int i = 0; i < kRounds; i++) want[i] = bench.Run(i, plainMs[i]);
    HMODULE loader = LoadLibraryW(L"PhysXLoader.dll"); void** cooking = (void**)((void*(__cdecl*)(DWORD))GetProcAddress(loader, "NxGetCookingLib"))(0x2080100); void** cookFunctions = *(void***)cooking; void* const plainCook = cookFunctions[7]; cookedAt = (int*)GetProcAddress(GetModuleHandleW(L"PhysXCooking.dll"), "cooked"); *(void**)V(0x26B63E4) = cooking;
    Jump(0xA2B5C0, (void*)&F_Init); Jump(0x9D0780, (void*)&F_Remove); Jump(0x9D0BE0, (void*)&F_Stream);
    std::vector<double> gaps; LONGLONG t0 = now(), last = 0; bool stubbed = false;
    auto load = (void(__cdecl*)())V(0x5C7D15);
    // The main loop is known by the place that empties the queue, so there is one for all.
    struct Main { static __attribute__((noinline)) void Turn(void(__cdecl* p)()) { p(); __asm__ volatile(""); GameLimit(); } };
    while (now() - t0 < seconds * freq) {
        Main::Turn(pump);
        LONGLONG s = now(); if (last && s - t0 > freq * 3) gaps.push_back((s - last) * 1000.0 / freq); last = s;
        if (stubbed) load();
        LONGLONG work = now(); while (now() - work < freq / 1000) {}
        dev->Clear(0, 0, D3DCLEAR_TARGET, 0xff000000 | rand(), 1, 0); dev->Present(0, 0, 0, 0);
        if (!stubbed && s - t0 > freq) {
            stubbed = true;
            Jump(0x5761C0, (void*)&FakeLoader);       // then only: add esp, 8; ret
            V(0x5C7D26)[0] = 0x83; V(0x5C7D26)[1] = 0xC4; V(0x5C7D26)[2] = 8; V(0x5C7D26)[3] = 0xC3;
        }
    }
    { int same = 0; double before = 0, after = 0; CHECK(V(0x5F6559)[0] == 0xE8 && V(0x5F701A)[0] == 0xE8);
      for (int i = 0; i < kRounds; i++) { const bool ok = bench.Run(i, msNow) == want[i]; same += ok; if (i > 2) { before += plainMs[i]; after += msNow; } }
      printf("memory search: %.2f ms by the game, %.2f ms by the DLL; %d of %d the same\n", before / (kRounds - 3), after / (kRounds - 3), same, kRounds); CHECK(same == kRounds); }
    {
        // A loading screen: its video gives a picture every 33 ms, and the game goes on loading in between.
        const bool ours = V(0x15064AB)[0] == 0xE9;
        printf("limit: %s, %d wrong answers\n", ours ? "of the DLL" : "of the game", limitWrong);
        CHECK(ours ? *(int*)V(0x15064AC) == 0x8B && V(0x15064B0)[0] == 0x90 : V(0x150649E)[0] == 0xE8 && V(0x15064A3)[0] == 0x90 && !limitWrong);
        int rounds = 0, pictures = 0; float limit = 0; LONGLONG start = now(), next = start;
        while (pictures < 30) { Main::Turn(pump); load(); rounds++; if (now() >= next) { if (pictures == 15) { limit = gotLimit; rounds = 0; start = now(); } pictures++; next += freq / 30; dev->Present(0, 0, 0, 0); } }
        const double each = (now() - start) * 1000.0 / freq / rounds; printf("loading video: %.2f ms per round, slice limit %.1f ms\n", each, limit * 1000);
        CHECK(each > 1.9 && each < 2.6 && limit > 0.0049f);
        for (int i = 0; i < 20; i++) { Main::Turn(pump); load(); dev->Present(0, 0, 0, 0); }
        start = now(); for (int i = 0; i < 40; i++) { Main::Turn(pump); load(); Sleep(2); dev->Present(0, 0, 0, 0); }
        const double after = (now() - start) * 1000.0 / freq / 40; printf("after it: %.2f ms per frame, slice limit %.1f ms\n", after, gotLimit * 1000); CHECK(after > 4.8 && gotLimit < 0.0051f);
    }
    std::sort(gaps.begin(), gaps.end()); double sum = 0; for (double g : gaps) sum += g;
    if (!gaps.empty()) printf("frames %u, %.2f fps, 1%% %.3f ms, median %.3f ms, 99%% %.3f ms\n", (unsigned)gaps.size(), gaps.size() * 1000 / sum, gaps[gaps.size() / 100], gaps[gaps.size() / 2], gaps[gaps.size() * 99 / 100]);
    printf("frame lag switch now %ld\n", *lag);
    { // As soon as something is being loaded, the overlap of frames is back.
      volatile int* packages = (volatile int*)V(0x26A1CD8); *packages = 1; Main::Turn(pump); CHECK(*lag == 1); *packages = 0; dev->Present(0, 0, 0, 0); }
    { // A menu: next to no work in a frame, and the limit still holds.
      LONGLONG start = now(); for (int i = 0; i < 60; i++) { Main::Turn(pump); dev->Present(0, 0, 0, 0); }
      const double each = (now() - start) * 1000.0 / freq / 60; printf("menu: %.2f ms per frame\n", each); CHECK(each > 4.8 && each < 6); }
    printf("load slices %d, limit %.2f ms\n", slices, gotLimit * 1000);
    CHECK(slices > 10 && gotLimit > 0.0019f && gotLimit < 0.0051f);
    const double* step[5]; const DWORD at[5] = {0x9B07FB, 0x9D0012, 0x9D0087, 0x9D012E, 0x9D056A};
    for (int i = 0; i < 5; i++) memcpy(&step[i], V(at[i] + 2), 4);
    CHECK(step[0] != (double*)V(0x1E4AA08) && step[0] == step[4] && *step[0] >= (getenv("DXVK_CONFIG") ? 0.7 : 2) && *step[0] <= 5);
    printf("area step %.2f ms\n", *step[0]);
    { // Breakable things: a buffer is prepared and a block is read in one go, with the same result.
      std::vector<BYTE> a(4 << 20, 7); BYTE value = 0; DWORD array[3] = {}; CHECK(V(0x9E9E41)[0] == 0xE9);
      auto fill = [&](int n) { DWORD self = (DWORD)array, to = (DWORD)a.data(), by = (DWORD)&value; static DWORD go; go = (DWORD)V(0x9E9E41); __asm__ __volatile__("pushl %3\n pushl %2\n call 1f\n jmp 2f\n 1: pushl %%esi\n pushl %%edi\n movl %0, %%edi\n movl %2, %%esi\n movl %1, (%%edi)\n movl %4, %%eax\n jmp *%%eax\n 2:" : "+a"(self), "+c"(to), "+d"(n) : "b"(by), "m"(go) : "memory", "cc"); };
      LONGLONG t = now(); fill(a.size() - 5); const double fillMs = (now() - t) * 1000.0 / freq; bool same = true; for (size_t i = 0; i < a.size(); i++) same = same && a[i] == (i < a.size() - 5 ? 0 : 7); CHECK(same && array[1] == (DWORD)a.data() + a.size() - 5 && array[2] == array[1]); fill(0); CHECK(array[1] == (DWORD)a.data());
      BYTE* apex = (BYTE*)GetModuleHandleW(L"APEX_Destructible.dll");
      if (apex && !g_shift) {
        CHECK(apex[0x223D5] == 0xE9); static DWORD back; DWORD old; VirtualProtect(apex + 0x22400, 8, PAGE_EXECUTE_READWRITE, &old); apex[0x22400] = 0xFF; apex[0x22401] = 0x25; *(DWORD**)(apex + 0x22402) = &back;
        std::vector<BYTE> data(3 << 20), out(4 << 20); for (BYTE& b : data) b = rand();
        auto read = [&](DWORD at, DWORD n) { DWORD stream[4] = {0x1FA3F04, (DWORD)data.data(), (DWORD)data.size(), at}, vec[8] = {}; vec[4] = (DWORD)out.data(); std::fill(out.begin(), out.end(), 9); DWORD go = (DWORD)apex + 0x223D5, count = n;
          __asm__ __volatile__("pushl %%ebp\n subl $0x60, %%esp\n movl $0, 0x1C(%%esp)\n movl %2, 0x34(%%esp)\n movl $1f, %3\n jmp *%%eax\n 1: addl $0x60, %%esp\n popl %%ebp\n" : "+a"(go) : "b"(stream), "c"(count), "m"(back), "S"(vec) : "edx", "edi", "memory", "cc");
          bool ok = true; DWORD left = at < data.size() ? data.size() - at : 0; for (DWORD i = 0; i < out.size(); i++) ok = ok && out[i] == (i >= n ? 9 : i < left ? data[at + i] : 0); return ok && stream[3] == std::min<DWORD>(at + n, data.size()); };
        t = now(); CHECK(read(100, 2000000)); const double fast = (now() - t) * 1000.0 / freq; CHECK(read(0, 1) && read(5, 3 * 1024 * 1024 - 5)); CHECK(read(3000000, 1000000)); (void)fast;
        printf("breakable things checked, fill %.2f ms\n", fillMs);
      } else printf("no APEX_Destructible.dll here\n"); }
    { // Loading that waits for other threads: its last step ends the slice instead of asking again.
      auto last = (int(__thiscall*)(void*))V(0x56AED0); int package[32]; DWORD* const count = (DWORD*)V(0x26A1C90); const DWORD was = *count; *count = 5; *(int*)V(0x26B21D0) = 20;
      auto run = [&](int done, int limited, int up) { memset(package, 0, sizeof(package)); package[11] = 5; package[12] = done; package[14] = limited; package[15] = up; return last(package); };
      CHECK(V(0x56AFF4)[0] == 0xE9); CHECK(run(3, 1, 0) == 0 && package[15] == 1); CHECK(run(3, 0, 0) == 0 && package[15] == 0); CHECK(run(3, 1, 1) == 0 && package[15] == 1); CHECK(run(5, 1, 0) == 1 && package[15] == 0);
      *count = was; *(int*)V(0x26B21D0) = 0; printf("loading wait checked\n"); }

    {
        CHECK(cookFunctions[7] != plainCook);
        float points[600]; for (int i = 0; i < 600; i++) points[i] = i * 0.37f; WORD index[300] = {1, 2, 3}; DWORD desc[12] = {200, 50, 12, 6, (DWORD)points, (DWORD)index, 2, 4, 4, 0, 0, 0};
        void* functions[13] = {}; functions[12] = (void*)&F_Store; memcpy(V(0x1FB3850), functions, sizeof(functions));
        auto cook = [&] { Bytes b = {(BYTE*)malloc(4), 4, 4}; memcpy(b.data, "abcd", 4); Stream st = {(void**)V(0x1FB3850), &b, 0}; ((bool(__thiscall*)(void*, const DWORD*, Stream&))cookFunctions[7])(cooking, desc, st); std::string r((char*)b.data, b.count); free(b.data); return r; };
        std::string first = cook(); bool same = true; const int start = cooked; for (int i = 0; i < 9; i++) same = same && cook() == first; const int later = cooked - start;
        points[599] += 1; std::string other = cook(); printf("cloth: %d prepared of 10, %u bytes\n", start + later, (unsigned)first.size()); CHECK(same && later <= 2 && first.size() == 1624 && other.size() == 1624);
        Sleep(1500);      // the worker thread writes the file
        // New cloth: real meshes of the game's layout, whose points and mesh are made by its own code.
        Jump(0x1A37612, (void*)&memset); static void* heapFunctions[4] = {0, 0, (void*)&HeapRealloc_, (void*)&HeapFree_}; static void** heapObject = heapFunctions; *(void**)V(0x26667BC) = &heapObject;
        static void* sdkFunctions[0x60 / 4]; sdkFunctions[0x54 / 4] = (void*)&F_CreateMesh; static void** sdk = sdkFunctions; *(void**)V(0x26B63DC) = &sdk;
        static char world[0x200]; static char scene; *(void**)(world + 0x15C) = &scene; *(void**)V(0x26B62B8) = world;
        gc::Array* objects = (gc::Array*)V(0x26A1CA4);
        auto frames = [&](int n) { for (int i = 0; i < n; i++) { pump(); dev->Present(0, 0, 0, 0); } };
        auto init = SiteOf<void(__thiscall*)(char*, void*)>(0xA2CBFA); CHECK((void*)init != V(0xA2B5C0));
        const int kCloths = 6; char* parts[kCloths]; std::vector<std::string> plain;
        for (int k = 0; k < kCloths; k++) {
            char* mesh = (char*)calloc(1, 0x300); char* lod = (char*)calloc(1, 0x100); char* chunk = (char*)calloc(2, 0x34); const int n = 300;
            float* v = (float*)malloc(n * 32); for (int i = 0; i < n * 8; i++) v[i] = (i * 37 % 1001) * 0.013f + k;
            WORD dummy = 0; (void)dummy; int* idx = (int*)malloc(450 * 4); for (int i = 0; i < 450; i++) idx[i] = i * 7 % n;
            *(char***)(mesh + 0xCC) = (char**)malloc(4); **(char***)(mesh + 0xCC) = lod; *(int*)(mesh + 0xD0) = 1;
            *(char**)(lod + 0xC) = chunk; *(int*)(lod + 0x10) = 2; *(float**)(lod + 0xB8) = v; *(int*)(lod + 0xBC) = 32;
            *(int*)(chunk + 0x28) = 100; *(int*)(chunk + 0x2C) = 50; *(int*)(chunk + 0x34) = 150; *(int*)(chunk + 0x34 + 0x28) = 0; *(int*)(chunk + 0x34 + 0x2C) = 150;
            *(int**)(mesh + 0x190) = idx; *(int*)(mesh + 0x194) = 450; int* map = (int*)malloc(n * 4); for (int i = 0; i < n; i++) map[i] = n - 1 - i; *(int**)(mesh + 0x160) = map; *(int*)(mesh + 0x164) = n;
            if (k & 1) { *(int*)(mesh + 0x200) = 1; if (k & 2) { char* ties = (char*)calloc(2, 0x18); ties[0x18 + 8] = 2; int* tie = (int*)malloc(8); tie[0] = 3; tie[1] = 299; *(int**)(ties + 0x18 + 0xC) = tie; *(int*)(ties + 0x18 + 0x10) = 2; *(char**)(mesh + 0x1E4) = ties; *(int*)(mesh + 0x1E8) = 2; } }
            char* c = parts[k] = (char*)calloc(1, 0x500); *(int*)(c + 4) = 100 + k; objects->data[100 + k] = c; *(int*)(c + 0x44) = 1; *(int*)(c + 0x358) = 1; *(char**)(c + 0x1B0) = mesh;
            *(float*)(c + 0x170) = 1.5f; *(float*)(c + 0x174) = *(float*)(c + 0x178) = *(float*)(c + 0x17C) = 0.7f + k * 0.1f;
        }
        frames(30);
        const int before = cooked, started = inits;
        for (char* c : parts) init(c, &scene);
        CHECK(inits == started && cooked == before);       // all of them wait
        parts[5][0x44] = 0;                                // taken out of the world meanwhile
        frames(60);
        printf("new cloth: %d given, %d prepared inside the game\n", inits - started, cooked - before);
        CHECK(inits - started == 5 && cooked - before == 2 && *(int*)(parts[4] + 0x39C) && !*(int*)(parts[5] + 0x39C));
        // The same cloth without the DLL: straight to PhysX, with the game's own code.
        void* mine = cookFunctions[7]; DWORD old; VirtualProtect(cookFunctions, 64, PAGE_READWRITE, &old); std::vector<std::string> got(meshes); meshes.clear();
        for (int k = 0; k < 5; k++) { cookFunctions[7] = plainCook; *(int*)(*(char**)(parts[k] + 0x1B0) + 0x14C) = *(int*)(*(char**)(parts[k] + 0x1B0) + 0x158) = 0; F_Init(parts[k], &scene); }
        cookFunctions[7] = mine; std::sort(got.begin(), got.end()); std::sort(meshes.begin(), meshes.end()); CHECK(got == meshes && got.size() == 5);
        // An area that leaves: only in the pass of every frame it is split, and one that is wanted back is finished.
        auto pass = SiteOf<void(__thiscall*)(char*, void*)>(0x8A1567); auto stream = [&](char* w, void* v) { frames(1); pump(); pass(w, v); }; auto flush = (void(__thiscall*)(char*, void*))V(0x9D0BE0);
        static void* actorFunctions[0x240 / 4]; actorFunctions[0x23C / 4] = (void*)&F_End;
        auto area = [&](int id) { char* level = (char*)calloc(1, 0x200); char* st = (char*)calloc(1, 0x100); char** list = (char**)calloc(121, 4); for (int i = 1; i < 121; i++) { list[i] = (char*)calloc(1, 0x100); *(void**)list[i] = actorFunctions; *(DWORD*)(list[i] + 0x30) = i % 2 ? 8 : 0; }
            *(char***)(level + 0x30) = list; *(int*)(level + 0x34) = 121; *(char**)(st + 0x38) = level; *(DWORD*)(st + 0x54) = 1; *(int*)(st + 4) = id; objects->data[id] = st; return st; };
        leaving = {area(200)}; stream(world, nullptr); CHECK(!removed && ended > 5 && ended < 15);
        int passes = 1; while (!removed && passes < 50) { stream(world, nullptr); passes++; } printf("area out in %d frames\n", passes); CHECK(removed == 1 && endedAll && passes >= 5 && passes < 20);
        ended = 0; leaving = {area(201), area(202)}; stream(world, nullptr); CHECK(removed == 1); flush(world, nullptr); CHECK(removed == 3);
        ended = 0; leaving = {area(203)}; stream(world, nullptr); CHECK(removed == 3); leaving.clear(); stream(world, nullptr); CHECK(removed == 4);
        stream(world, nullptr); CHECK(removed == 4);
    }

    {
        using namespace go; list = (gc::Array*)V(0x26A1CA4);
        CHECK(V(0x9D0050)[0] == 0x6A && V(0x9D0050)[1] == 1 && V(0x9D00F7)[0] == 0x6A && V(0x9D00F7)[1] == 1 && V(0x82C8BB)[0] == 0x55);
        static void* f[4][0x400 / 4]; for (auto& t : f) { for (void*& p : t) p = (void*)&Nothing; t[8 / 4] = (void*)&Delete; t[0x24 / 4] = (void*)&Ready; t[0x28 / 4] = (void*)&Linker; t[0x310 / 4] = (void*)&Clear; t[0x11C / 4] = (void*)&Detach; }
        f[0][8] = V(0x5D7270); f[1][8] = V(0x757D70); f[2][8] = V(0x75E840); f[3][8] = (void*)&Resource;
        Jump(0x5DF5B0, (void*)&Nothing); Jump(0x715910, (void*)&Nothing); static void* trimFunctions[16]; trimFunctions[0x2C / 4] = (void*)&Clear2; static void** trimObject = trimFunctions; *(void**)V(0x26667BC) = &trimObject; Jump(0x5F6120, (void*)&Mark); Jump(0x5D2F80, (void*)&Finish);
        // Zero when the game starts; the file has something else there.
        memset(V(0x26957D0), 0, 0x8000); memset(V(0x268D7D0), 0, 0x8000); memset(V(0x26A1C40), 0, 0x24); memset(V(0x26A1CE0), 0, 12); memset(V(0x26A3630), 0, 0x58); *(int*)V(0x266E820) = 0; *(void**)V(0x266E848) = nullptr; *(int*)V(0x26A1BE8) = 0;
        *(void**)V(0x1E292C0) = (void*)&QueryPerformanceCounter; *(double*)V(0x266E7F8) = 1.0 / freq;
        list->data = (void**)calloc(N + 10, 4); list->count = list->capacity = N; *(int*)V(0x26A1C50) = 0;
        char *outer = (char*)calloc(1, 0x100), *cls = (char*)calloc(1, 0x300); *(int*)(outer + 4) = 0;
        for (int i = 0; i < N; i++) {
            o[i] = (char*)calloc(1, 0x100); *(void**)o[i] = f[i % 10 ? i % 3 : 3]; *(int*)(o[i] + 4) = i; list->data[i] = o[i]; *(char**)(o[i] + 0x1C) = outer; *(int*)(o[i] + 0x20) = i * 3 + 7; *(char**)(o[i] + 0x28) = cls; o[i][0x44] = i % 5 == 0;
            ((void(__thiscall*)(char*))V(0x5C7F50))(o[i]);
        }
        auto find = [&](int i, bool any) { return ((char*(__cdecl*)(void*, void*, int, int, int, int, DWORD, DWORD))V(0x5D85F0))(cls, any ? nullptr : outer, i * 3 + 7, 0, 1, any, 0, 0); };
        CHECK(find(7, false) == o[7] && find(12, false) == o[12] && find(6000, false) == nullptr);
        auto begun = [&] { int n = 0; for (char* p : o) n += (*(DWORD*)(p + 8) & 0x8000) != 0; return n; };
        auto purge = (void(__cdecl*)(int, float))V(0x5F1CF0); auto clean = (void(__cdecl*)(DWORD, DWORD, int))V(0x5F70F0);
        for (int round = 0; round < 2; round++) {          // spread over frames, then all at once
            begunNow = attachedNow = 0; const int freedBefore = freedAll;
            LONGLONG t = now(); clean(0, 0x4000000, 0); const double cleanMs = (now() - t) * 1000.0 / freq; const int first = begun(), waiting = N * 5 / 6 - first;
            CHECK(begunNow > 300 && attachedNow > 100 && first >= begunNow + attachedNow - 100 && waiting > 3500);
            bool hidden = true; for (int i = 0; i < N; i++) hidden = hidden && find(i, false) == (i % 6 ? nullptr : o[i]) && find(i, true) == (i % 6 ? nullptr : o[i]); CHECK(hidden);
            int frames = 0; double longest = 0;
            if (round) { purge(0, 0.002f); }
            else while (freedAll - freedBefore < N * 5 / 6 && frames < 1000) { Main::Turn(pump); t = now(); purge(1, 0.002f); longest = std::max(longest, (now() - t) * 1000.0 / freq); dev->Present(0, 0, 0, 0); frames++; if (freedAll > freedBefore && begun() < N * 5 / 6) wrong++; }
            printf("objects that go: %d at once in %.2f ms, %d later, freed in %d frames, longest %.2f ms\n", first, cleanMs, waiting, frames, longest);
            CHECK(freedAll - freedBefore == N * 5 / 6 && !wrong && (round || (frames > 4 && longest < 2.6)) && *(int*)V(0x26A1C48) == 0 && !*(int*)V(0x266E820));
            for (int i = 0; i < N; i++) if (i % 6) { *(DWORD*)(o[i] + 8) = 0; *(DWORD*)(o[i] + 0xC) = 0; o[i][0x50] = 0; o[i][0x44] = i % 5 == 0; list->data[i] = o[i]; ((void(__thiscall*)(char*))V(0x5C7F50))(o[i]); }
        }
        CHECK(find(7, false) == o[7]);
    }

    // Distances: the instructions that the DLL replaced, run on a view and a component of our own.
    {
        static float object[0x700 / 4]; float x1, x3; double top; const float zoom = 1.5f; object[0x650 / 4] = zoom;
        auto load = [&](DWORD va, float* limit) { object[0x12C / 4] = limit[0]; object[0x124 / 4] = limit[1]; BYTE* p = V(va); int d; memcpy(&d, p + 1, 4); void* to = p + 5 + d; if (p[0] != 0xE8 || p[5] != 0x90) return -12345.0;
            float* o = object; __asm__ volatile("pushl %%ebx\n movl %%edx, %%ebx\n call *%%ecx\n popl %%ebx" : "=t"(top) : "c"(to), "d"(o) : "eax"); return top; };
        auto seen = [&](DWORD va, int xmm) { BYTE* p = V(va); int d; memcpy(&d, p + 1, 4); void* to = p + 5 + d; if (p[0] != 0xE8 || p[5] != 0x0F || p[6] != 0x1F || p[7]) return -1.f;
            float* o = object; __asm__ volatile("pushl %%ebx\n movl %%edx, %%ebx\n movl %%edx, %%eax\n movl %%edx, %%esi\n movl %%edx, %%edi\n call *%%ecx\n popl %%ebx" : "=c"(d) : "c"(to), "d"(o) : "eax", "esi", "edi", "memory");
            __asm__ volatile("movss %%xmm1, %0\n movss %%xmm3, %1" : "=m"(x1), "=m"(x3)); return xmm == 1 ? x1 : x3; };
        // 200% by itself on a PC with few cores, or what the ini of this run says.
        const float k = 25 / *(float*)V(0x25DD388), lod = 1 / *(float*)V(0x25DB4C4); const auto near_ = [](float a, float b) { return std::fabs(a - b) < 0.001f * b; };
        char ini[MAX_PATH] = ""; GetPrivateProfileStringA("Main", "DrawDistance", "0", ini, 9, ".\\ArkhamSmooth.ini"); const int want = atoi(ini) ? atoi(ini) : 200;
        GetPrivateProfileStringA("Main", "LodDistance", "0", ini, 9, ".\\ArkhamSmooth.ini"); const int wantLod = atoi(ini) ? atoi(ini) : 200;
        printf("distances: %.2f and %.2f\n", k, lod); CHECK(near_(k * 100, want) && near_(lod * 100, wantLod));
        float some[2] = {3000, 700}, sky[2] = {-1, 0}, none[2] = {0, 50};
        CHECK(near_(load(0xADEC1E, some), 3000 * k) && near_(load(0xADEC27, some), 700 * k) && load(0xADEC1E, sky) == -1 && load(0xADEC1E, none) == 0 && load(0xADEC27, sky) == 0);
        CHECK(!memcmp(V(0xADEC24), "\xD9\x5D\x4C", 3) && !memcmp(V(0xADEC2D), "\xD9\x5D\x50", 3));
        CHECK(near_(seen(0xAEACB8, 1), zoom / lod) && near_(seen(0x6EA3B2, 1), zoom / k) && near_(seen(0xA9FF62, 3), zoom / lod) && near_(seen(0xAA0D42, 3), zoom / lod) && near_(seen(0xAF3679, 3), zoom / lod) && near_(seen(0xB4D829, 3), zoom / lod));
        // The whole function that says how solid a plant looks, on a plant that is solid from 1000 to
        // 6000 and fades over 1000: it has to change at the same distances as the pass 0xAEACB8.
        *(void**)V(0x1E294CC) = (void*)&F_Pow;
        { static float plant[0x60 / 4]; plant[0x54 / 4] = 1000; plant[0x58 / 4] = 6000; plant[0x5C / 4] = 1000; object[0x39C / 4] = 1; object[0x650 / 4] = 1;
          auto solid = [&](float distance) { object[0x390 / 4] = distance; float* o = object; float* l = plant; void* to = V(0xBB3FF0); __asm__ volatile("call *%%edx" : "=t"(top), "+a"(o), "+c"(l), "+d"(to) : : "memory"); return top; };
          const double a = solid(5900 * lod), b = solid(6500 * lod), c = solid(7100 * lod), d = solid(900 * lod), e = solid(6100);
          printf("plant: %.2f %.2f %.2f %.2f, at 6100 %.2f\n", a, b, c, d, e); CHECK(a == 1 && b > 0.49 && b < 0.51 && c == 0 && d > 0.85 && d < 1 && e == 1); object[0x650 / 4] = zoom; }
        { BYTE* p = V(0xAEB024); int d; memcpy(&d, p + 1, 4); void* to = p + 5 + d; CHECK(p[0] == 0xE8 && p[5] == 0x90 && p[6] == 0x0F && p[7] == 0x2F); const float square = 100;
          __asm__ volatile("subl $0x44, %%esp\n movss %1, %%xmm1\n movss %%xmm1, 0x40(%%esp)\n call *%%ecx\n addl $0x44, %%esp\n movss %%xmm1, %0" : "=m"(x1) : "m"(square), "c"(to)); CHECK(near_(x1, 100 / (lod * lod))); }
    }

    // Subtitles: the redirected calls, with the game's functions replaced after the DLL took them.
    auto trim = Site<void(__thiscall*)(void*, Canvas*, Rect*)>(0xD5DD08); auto split = Site<void(__thiscall*)(void*, Rect*)>(0xD5DD10);
    auto draw = Site<void(__thiscall*)(void*, Canvas*, const wchar_t*, Rect*, const void*)>(0xD5DDD1);
    auto film = Site<void(__thiscall*)(void*, Canvas*, const wchar_t*, Rect*, const void*)>(0x6B997E);
    CHECK((void*)trim != V(0xD476C0) && (void*)film == (void*)Site<void*>(0x6BA324) && (void*)film != V(0xD56060));
    Jump(0xD476C0, (void*)&F_Trim); Jump(0xD5A8C0, (void*)&F_Split); Jump(0xD45800, (void*)&F_Draw); Jump(0xD56060, (void*)&F_Draw); Jump(0xD55DE0, (void*)&F_Wrap); Jump(0xCCBF20, (void*)&F_Free);
    Jump(0xAA7ED0, (void*)&F_DrawString); Jump(0xA584B0, (void*)&F_StringSize); Jump(0xCBDF90, (void*)&F_LargeFont);
    *(void**)V(0x26C3CDC) = engine; memset(engine, 0, sizeof(engine));
    char manager[0x100]; Target tg = {vt}; Canvas c = {1, &tg, {}, nullptr, {}, stack, 1, 1}; float color[4] = {1, 1, 1, 1};
    CHECK(offsetof(Canvas, hit) == 0x14 && offsetof(Canvas, stack) == 0x24);
    Jump(0xAA48D0, (void*)&F_Batch); Jump(0xA7AC20, (void*)&F_Vertex); Jump(0xA90E30, (void*)&F_Triangle);
    static BYTE letters[276 * 24]; f = fopen("medium-font.bin", "rb"); fread(letters, 1, sizeof(letters), f); fclose(f);
    static void* pictures[1] = {utexture};
    *(void**)(font + 0x30) = letters; *(int*)(font + 0x34) = 276; *(void**)(font + 0x3C) = pictures; *(int*)(font + 0x40) = 1;
    *(void**)(utexture + 0xAC) = ftexture; *(void**)(ftexture + 0x14) = rhiTexture + 0xC; *(void**)(ftexture + 0x18) = rhiSampler + 8;
    ((DWORD*)rhiSampler)[5] = ((DWORD*)rhiSampler)[6] = ((DWORD*)rhiSampler)[7] = 3; *(DWORD*)rhiTexture = 0x1234;
    const int sizes[][2] = {{1280, 720}, {1920, 1080}, {2560, 1440}, {3440, 1440}, {3840, 2160}, {7680, 4320}, {800, 600}};
    int half = 0;
    for (auto& z : sizes) {
        picW = z[0]; picH = z[1]; half ^= 1;
        // The canvas as the game sets it up, once with and once without half a point.
        float* m = stack[0]; memset(stack, 0, sizeof(stack)); m[0] = 2.f / picW; m[5] = -2.f / picH; m[15] = 1; m[12] = -1 - half * 0.5f * m[0]; m[13] = 1 - half * 0.5f * m[5];
        const double s = std::max(1.0, picH / 720.0);
        for (int crisp = 0; crisp < 2; crisp++) {
            for (int i = 0; crisp && i < 150; i++) { dev->Present(0, 0, 0, 0); Sleep(5); }
            drawn.clear(); corners.clear(); order.clear(); plain = freed = batches = 0;
            Rect r = {picW / 10, picH / 10, picW * 9 / 10, picH * 9 / 10}, r2 = r; const int bottom = r.d;
            const wchar_t* text = crisp ? L"Voc\xEA n\xE3o pode me parar, Batman. Quer jogar? \x201C" L"A\xE7\xE3o\x201D 1939" : L"uma fala";
            DWORD sp0, sp1; __asm__("movl %%esp,%0" : "=r"(sp0));
            trim(manager, &c, &r); split(manager, &r); draw(manager, &c, text, &r, color);
            __asm__("movl %%esp,%0" : "=r"(sp1));
            printf("%dx%d %s: wraps at %d of %d, line height %d\n", picW, picH, crisp ? "own letters" : "game's letters", splitRect.c - splitRect.a, r.c - r.a, bottom - r.d);
            CHECK(sp0 == sp1);
            if (s == 1) { CHECK(plain == 1 && drawn.empty() && corners.empty()); continue; }
            CHECK(std::fabs((splitRect.c - splitRect.a) * s - (r.c - r.a)) < 4);
            if (!crisp && picW == 3440) continue;       // the same letters as at 2560x1440: they are there already
            if (!crisp) {
                // Two words, eight dark and one light, without the space between them.
                CHECK(corners.empty() && drawn.size() == 18 && drawn[16].text == L"uma" && drawn[17].text == L"fala" && std::fabs(drawn[17].s - s) < 0.01 && std::fabs(drawn[17].x - drawn[16].x - 40 * s) < 0.01 && std::fabs(drawn[16].x + 40 * s - (r.a + r.c) / 2.0) < 1.5);
                drawn.clear(); film(manager, &c, L"filme", &r2, color);
                CHECK(drawn.size() == 18 && freed == 1 && drawn[8].text == L"filme" && drawn[17].text == L"um" && drawn[17].y < drawn[8].y);
                continue;
            }
            CHECK(drawn.empty() && batches == 1 && corners.size() == 2 * 4 * (size_t)std::count_if(text, text + wcslen(text), [](wchar_t k) { return k != L' '; }) && order.size() == corners.size() / 4 * 6);
            if (corners.empty()) continue;
            DWORD* t = *(DWORD**)((BYTE*)gameTexture + 0x14); DWORD* smp = *(DWORD**)((BYTE*)gameTexture + 0x18);
            CHECK(t[-3] == 0x1234 && !(t[0] & 1) && t[-2] > 1000 && smp[0] == 2 && smp[1] == 2 && smp[2] == 0 && smp[3] == 3);
            // Draws it on a plain picture and keeps a strip of that for looking at.
            const int stripH = (int)(60 * s); const float top = (float)(r.d - (int)(15 * s));
            IDirect3DSurface9 *rt, *back, *mem; dev->GetRenderTarget(0, &back);
            CHECK(SUCCEEDED(dev->CreateRenderTarget(picW, stripH, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &rt, 0)) && SUCCEEDED(dev->CreateOffscreenPlainSurface(picW, stripH, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &mem, 0)));
            struct V { float x, y, z, w; DWORD c; float u, v; }; std::vector<V> list;
            float low = 1e9f, high = -1e9f;
            for (int i : order) {
                const Corner& k = corners[i];
                const float x = (k.p[0] * m[0] + m[12] + 1) * picW / 2, y = (1 - (k.p[1] * m[5] + m[13])) * picH / 2;
                low = std::min(low, x); high = std::max(high, x);
                list.push_back({x, y - top, 0, 1, k.c[0] > 0.5f ? 0xFFFFFFFF : 0xFF000000, k.uv[0], k.uv[1]});
            }
            CHECK(std::fabs((low + high) / 2 - picW / 2) < 3 * s && low > picW * 0.1 && std::fabs(low + 0.5f - std::floor(low + 0.5f + 0.01f)) < 0.01f);
            for (int again = 0; again < (picH == 1080 ? 60 : 3); again++) { dev->SetRenderTarget(0, rt); dev->Clear(0, 0, D3DCLEAR_TARGET, 0xFF5A6E82, 1, 0); dev->BeginScene();
            dev->SetTexture(0, (IDirect3DTexture9*)t[-1]); dev->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
            dev->SetSamplerState(0, D3DSAMP_MAGFILTER, smp[0]); dev->SetSamplerState(0, D3DSAMP_MINFILTER, smp[1]); dev->SetSamplerState(0, D3DSAMP_ADDRESSU, smp[3]);
            dev->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE); dev->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            dev->SetRenderState(D3DRS_LIGHTING, FALSE); dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE); dev->SetRenderState(D3DRS_ZENABLE, FALSE);
            dev->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE); dev->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA); dev->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, (UINT)list.size() / 3, &list[0], sizeof(V)); dev->EndScene(); dev->SetRenderTarget(0, back); dev->Present(0, 0, 0, 0); Sleep(20); }   // the first draw may wait for its shader
            back->Release(); dev->GetRenderTargetData(rt, mem);
            D3DLOCKED_RECT lock; mem->LockRect(&lock, 0, D3DLOCK_READONLY);
            char name[64]; sprintf(name, "subtitles-%d.ppm", picH); FILE* o = fopen(name, "wb"); fprintf(o, "P6\n%d %d\n255\n", picW, stripH);
            for (int y = 0; y < stripH; y++) for (int x = 0; x < picW; x++) { BYTE* q = (BYTE*)lock.pBits + y * lock.Pitch + x * 4; BYTE rgb[3] = {q[2], q[1], q[0]}; fwrite(rgb, 1, 3, o); }
            fclose(o); mem->UnlockRect(); mem->Release(); rt->Release();
        }
    }
    {   // Full screen as a window: at the size of the monitor, and then at another one, which stays exclusive.
        const int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
        auto settle = [&] { for (int i = 0; i < 20; i++) { MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m); dev->Clear(0, 0, D3DCLEAR_TARGET, 0xff203040, 1, 0); dev->Present(0, 0, 0, 0); Sleep(10); } };
        auto windowed = [&] { IDirect3DSwapChain9* c = nullptr; D3DPRESENT_PARAMETERS q = {}; dev->GetSwapChain(0, &c); c->GetPresentParameters(&q); c->Release(); return q.Windowed != 0; };
        SetWindowLongW(w, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE); SetWindowPos(w, 0, 40, 40, 500, 400, SWP_FRAMECHANGED | SWP_NOZORDER);
        D3DPRESENT_PARAMETERS full = {}; full.Windowed = FALSE; full.SwapEffect = D3DSWAPEFFECT_DISCARD; full.hDeviceWindow = w; full.BackBufferWidth = sw; full.BackBufferHeight = sh; full.BackBufferFormat = D3DFMT_X8R8G8B8; full.BackBufferCount = 1;
        D3DPRESENT_PARAMETERS p = full; HRESULT h = dev->Reset(&p); settle();
        RECT r, c; GetWindowRect(w, &r); GetClientRect(w, &c); printf("full screen %lx: window %ld,%ld %ldx%ld, picture area %ldx%ld\n", h, r.left, r.top, r.right - r.left, r.bottom - r.top, c.right, c.bottom);
        CHECK(SUCCEEDED(h) && windowed() && !p.Windowed && !r.left && !r.top && r.right == sw && r.bottom == sh && c.right == sw && c.bottom == sh);
        CHECK(!(GetWindowLongW(w, GWL_STYLE) & WS_CAPTION) && !(GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_TOPMOST));
        CHECK(SUCCEEDED(dev->TestCooperativeLevel()));
        // The game opens a plain window from its menu.
        p = full; p.Windowed = TRUE; p.BackBufferWidth = 640; p.BackBufferHeight = 360; h = dev->Reset(&p); SetWindowPos(w, 0, 10, 10, 640, 360, SWP_NOZORDER); settle(); GetWindowRect(w, &r);
        CHECK(SUCCEEDED(h) && windowed() && r.left == 10 && r.right == 650);
        p = full; p.BackBufferWidth = 1280; p.BackBufferHeight = 720; h = dev->Reset(&p); printf("another size: %lx\n", h); CHECK(FAILED(h) || !windowed());
    }
    puts(bad ? "WRONG" : "ALL OK");
    dev->Release(); d3d->Release();
    return bad;
}
