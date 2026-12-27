// Stands for PhysX in the simulator. "Cooked" cloth is some of the input, and what may change a result:
// the rounding of the processor and the parameters.
#include <windows.h>
#include <xmmintrin.h>
struct S { void** f; };
#ifdef COOKING
extern "C" __declspec(dllexport) int cooked = 0;
static float params[3] = {1, 0.02f, 3};
static bool __thiscall Set(void*, const float* p) { memcpy(params, p, 12); return true; }
static const float* __thiscall Get(void*) { return params; }
static bool __thiscall Yes(void*, void*, void*) { return true; }
static bool __thiscall Cook(void*, const DWORD* d, S& s) {
    typedef S&(__thiscall* Store)(S*, const void*, DWORD); Store put = (Store)s.f[12]; cooked++;
    for (DWORD i = 0; i < d[0]; i++) put(&s, (const char*)d[4] + i * d[2], 8);
    WORD fpu; __asm__ __volatile__("fnstcw %0" : "=m"(fpu)); DWORD more[2] = {fpu, _mm_getcsr() & ~0x3Fu}; put(&s, more, 8); put(&s, params, 12);
    if (d[10]) put(&s, (void*)d[10], d[0] * d[8]);
    return true;
}
static void* f[8] = {(void*)&Set, (void*)&Get, 0, (void*)&Yes, 0, 0, 0, (void*)&Cook}; static void** object = f;
extern "C" __declspec(dllexport) void* __cdecl NxGetCookingLib(DWORD) { return &object; }
#else
extern "C" __declspec(dllexport) void* __cdecl NxGetCookingLib(DWORD v) { return ((void*(__cdecl*)(DWORD))GetProcAddress(LoadLibraryW(L"PhysXCooking.dll"), "NxGetCookingLib"))(v); }
#endif
#ifndef COOKING
// A thread that starts here, like those of PhysX, for the profile in the log.
static DWORD WINAPI Work(void*) { for (;;) { LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); do QueryPerformanceCounter(&b); while (b.QuadPart - a.QuadPart < f.QuadPart / 1000); Sleep(3); } }
static struct Starter { Starter() { CreateThread(0, 0, Work, 0, 0, 0); } } starter;
#endif
