// The game's own search for the objects in use (1f6120, run as it is) over random objects, with
// and without the changes of the DLL. The game starts at base; its few helpers are replaced.
#pragma once
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>
namespace gc {
typedef unsigned U;
struct Array { void** data; int count, capacity; };
static U seed; static U rnd(U n) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed % n; }
static const U Unused = 2, Pending = 0x20000000, Linked = 0x4000000;
static void* __cdecl Realloc(void* p, U n, int) { return realloc(p, n); }
static void __cdecl Free(void* p) { free(p); }
static void __cdecl Assert() { printf("ASSERT from %p\n", __builtin_return_address(0)); ExitProcess(9); }
static void __thiscall Add(Array* a, void** p) { if (a->count + 1 > a->capacity) { a->capacity = a->count * 2 + 16; a->data = (void**)realloc(a->data, a->capacity * 4); } a->data[a->count++] = *p; }
static int __thiscall NotRooted(void*) { return 0; }
static void* __thiscall Linker(void*, char* o) { return *(char**)(o + 0x3C); }
static DWORD mainId;
// A class with references of its own.
static void __thiscall Own(char* o, Array* a) {
    if (GetCurrentThreadId() != mainId) { puts("WRONG THREAD"); ExitProcess(8); }
    char* t = *(char**)(o + 0x3C);
    if (t && (*(U*)(t + 12) & Unused)) { *(U*)(t + 12) &= ~Unused; void* q = t; Add(a, &q); }
}
static void __thiscall Nothing(void*, void*) {}
struct Class { char pad[0x1C4]; Array tokens; };
static U T(U ends, U kind, U off) { return ends | kind << 8 | off << 16; }
static char *heap, *arrays; static size_t used;
static const int SZ = 0x240;
static void* Block(size_t n) { void* p = arrays + used; used += (n + 7) & ~7; return p; }
static void Set(char* at, int n, void* d) { *(void**)at = d; ((int*)at)[1] = n; ((int*)at)[2] = n; }

// run(): once per round, with the same objects each time a round number comes back. Returns the
// flags and references that were left, as one number, and the milliseconds.
struct Bench {
    BYTE* base; int N; std::vector<Class*> classes; Array* objects; void *v0[80], *v1[80], *v2[80];
    template <class J> void Init(BYTE* b, int n, J jump) {
        base = b; N = n; mainId = GetCurrentThreadId();
        jump(0x53DF70, (void*)&Realloc); jump(0x53DFA0, (void*)&Free); jump(0x6311E0, (void*)&Assert); jump(0x545F60, (void*)&Add); jump(0x5D7190, (void*)&Linker);
        for (int i = 0; i < 80; i++) { v0[i] = (void*)&Nothing; v1[i] = (void*)&Own; v2[i] = base + 0x1EF730; }
        v0[0x38 / 4] = v1[0x38 / 4] = v2[0x38 / 4] = (void*)&NotRooted;
        auto add = [&](std::vector<U> t) { Class* c = (Class*)calloc(1, sizeof(Class)); c->tokens.count = c->tokens.capacity = (int)t.size(); c->tokens.data = (void**)malloc(t.size() * 4); memcpy(c->tokens.data, t.data(), t.size() * 4); classes.push_back(c); };
        add({T(0, 1, 0x10), T(0, 1, 0x14), T(0, 6, 0)});
        add({T(0, 1, 0x10), T(0, 3, 0x40), T(0, 2, 0x18), T(0, 6, 0)});
        add({T(0, 4, 0x40), 20, (3u << 8) | 0, T(0, 1, 0), T(1, 3, 4), T(0, 1, 0x1C), T(0, 6, 0)});
        add({T(0, 4, 0x40), 20, (7u << 8) | 1, T(0, 1, 0), T(0, 4, 4), 8, (3u << 8) | 0, T(0, 1, 0), T(2, 1, 4), T(0, 1, 0x1C), T(0, 6, 0)});
        add({T(0, 5, 0), 16, 5, T(0, 1, 0x100), T(1, 3, 0x104), T(0, 7, 0x60), T(0, 1, 0x20), T(0, 6, 0)});
        heap = (char*)VirtualAlloc(0, (size_t)N * SZ, MEM_COMMIT | MEM_RESERVE, 4); arrays = (char*)VirtualAlloc(0, (size_t)N * 400 + (32 << 20), MEM_COMMIT | MEM_RESERVE, 4);
        objects = (Array*)(base + 0x22A1CA4); objects->data = (void**)malloc(N * 4); objects->count = objects->capacity = N;
        *(void**)(base + 0x2288448) = classes[0] - 1;           // the class of classes: none of these
    }
    U Run(int round, double& ms) {
        seed = 12345 + round * 777; memset(arrays, 0, used); used = 0; memset(heap, 0, (size_t)N * SZ);
        const int first = N / 50, reach = round % 3 == 0 ? N : round % 3 == 1 ? N / 3 : 2000;
        *(int*)(base + 0x22A1C50) = first; *(char**)(base + 0x22A1C58) = heap; *(char**)(base + 0x22A1C5C) = heap + (size_t)first * SZ;
        for (int i = 0; i < N; i++) {
            char* o = heap + (size_t)i * SZ; objects->data[i] = o; const int k = rnd((U)classes.size());
            *(void**)o = rnd(100) < (round % 2 ? 3u : 0u) ? (void*)v1 : rnd(10) ? (void*)v2 : (void*)v0; *(Class**)(o + 0x28) = classes[k];
            *(U*)(o + 8) = (rnd(400) == 0 ? 0x4000 : 0) | (rnd(30) == 0 ? Linked : 0); *(U*)(o + 12) = rnd(50) == 0 && !(*(U*)(o + 8) & 0x4000) ? Pending : 0;
            auto p = [&]() -> char* { return rnd(100) < 25 ? nullptr : heap + (size_t)rnd(reach) * SZ; };
            for (int at : {0x10, 0x18, 0x1C, 0x20, 0x3C, 0x60}) *(char**)(o + at) = p();
            *(char**)(o + 0x14) = k ? nullptr : p(); *(LONGLONG*)(o + 0x64) = 0x1122334455667788LL;
            if (k == 1) { int n = rnd(12); char** a = (char**)Block(n * 4); for (int j = 0; j < n; j++) a[j] = p(); Set(o + 0x40, n, a); }
            if (k == 2 || k == 3) { int n = rnd(6); char* a = (char*)Block(n * 20); for (int j = 0; j < n; j++) { *(char**)(a + j * 20) = p(); *(int*)(a + j * 20 + 16) = 0; int m = rnd(5); char** b = (char**)Block(m * 8); for (int l = 0; l < m * (k == 3 ? 2 : 1); l++) b[l] = p(); Set(a + j * 20 + 4, m, b); } Set(o + 0x40, n, a); }
            if (k == 4) for (int j = 0; j < 5; j++) { *(char**)(o + 0x100 + j * 16) = p(); int m = rnd(4); char** b = (char**)Block(m * 4); for (int l = 0; l < m; l++) b[l] = p(); Set(o + 0x104 + j * 16, m, b); }
        }
        Array found[2] = {};
        LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
        ((void(__thiscall*)(void*, U, U))(base + 0x1F6120))(found, 0, 0);
        QueryPerformanceCounter(&b); ms = (b.QuadPart - a.QuadPart) * 1e3 / f.QuadPart; free(found[0].data);
        U h = 2166136261u; for (size_t i = 0; i < (size_t)N * SZ; i += 4) h = (h ^ *(U*)(heap + i)) * 16777619u; for (size_t i = 0; i < used; i += 4) h = (h ^ *(U*)(arrays + i)) * 16777619u;
        return h;
    }
};
}
