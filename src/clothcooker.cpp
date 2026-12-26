#include "clothcooker.h"
#include "clothwire.h"
#include <cstdlib>
#include <vector>
#include <xmmintrin.h>

namespace {
const DWORD kPhysX281 = 0x02080100;      // the version that the game asks for
const DWORD kMostOne = 4 << 20;

// NxStream of PhysX 2.8, of which preparing only uses the part that stores.
struct Stream {
    std::vector<BYTE> bytes;
    virtual void __thiscall Destroy() {}
    virtual BYTE __thiscall ReadByte() { return 0; }
    virtual WORD __thiscall ReadWord() { return 0; }
    virtual DWORD __thiscall ReadDword() { return 0; }
    virtual float __thiscall ReadFloat() { return 0; }
    virtual double __thiscall ReadDouble() { return 0; }
    virtual void __thiscall ReadBuffer(void*, DWORD) {}
    virtual Stream& __thiscall StoreByte(BYTE v) { return StoreBuffer(&v, 1); }
    virtual Stream& __thiscall StoreWord(WORD v) { return StoreBuffer(&v, 2); }
    virtual Stream& __thiscall StoreDword(DWORD v) { return StoreBuffer(&v, 4); }
    virtual Stream& __thiscall StoreFloat(float v) { return StoreBuffer(&v, 4); }
    virtual Stream& __thiscall StoreDouble(double v) { return StoreBuffer(&v, 8); }
    virtual Stream& __thiscall StoreBuffer(const void* p, DWORD n) { bytes.insert(bytes.end(), (const BYTE*)p, (const BYTE*)p + n); return *this; }
};
// NxCookingInterface: set and get the parameters, platform check, start, end, triangle mesh, convex mesh, cloth.
typedef bool(__thiscall* SetParamsFn)(void*, const float*);
typedef bool(__thiscall* StartFn)(void*, void*, void*);
typedef bool(__thiscall* CookFn)(void*, const ClothDesc&, Stream&);
}

int ClothCooker(wchar_t** args) {
    const HANDLE in = (HANDLE)(ULONG_PTR)wcstoul(args[0], nullptr, 10), out = (HANDLE)(ULONG_PTR)wcstoul(args[1], nullptr, 10);
    HMODULE loader = LoadLibraryExW(args[2], nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    auto get = (void*(__cdecl*)(DWORD))(void*)(loader ? GetProcAddress(loader, "NxGetCookingLib") : nullptr);
    void** cooking = get ? (void**)get(kPhysX281) : nullptr;
    if (!cooking) return 2;
    // It has to be the very same file, as another version makes other results.
    HMODULE m = nullptr;
    wchar_t path[MAX_PATH] = L"";
    void* const* functions = *(void* const**)cooking;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)functions[7], &m);
    if (!m || !GetModuleFileNameW(m, path, MAX_PATH) || _wcsicmp(path, args[3])) return 3;
    if (!((StartFn)functions[3])(cooking, nullptr, nullptr)) return 4;
    const ClothReply ready = {kClothMagic, 0, {0, 0}};
    if (!PipeWrite(out, &ready, sizeof(ready))) return 5;
    ClothRequest r;
    while (PipeRead(in, &r, sizeof(r))) {
        DWORD size[4];
        if (r.magic != kClothMagic || !ClothSane(r.desc)) return 6;
        ClothLists(r.desc, size);
        std::vector<BYTE> data((size_t)size[0] + size[1] + size[2] + size[3]);
        if (!PipeRead(in, data.data(), (DWORD)data.size())) return 7;
        const BYTE* at = data.data();
        const BYTE** list[4] = {&r.desc.points, &r.desc.indices, &r.desc.masses, &r.desc.vertexFlags};
        for (int i = 0; i < 4; i++) { *list[i] = size[i] ? at : nullptr; at += size[i]; }
        Stream s;
        ((SetParamsFn)functions[0])(cooking, r.params);
        __asm__ __volatile__("fldcw %0" : : "m"(r.fpu));
        _mm_setcsr(r.sse & ~0x3Fu);
        const bool good = ((CookFn)functions[7])(cooking, r.desc, s) && s.bytes.size() <= kMostOne;
        _mm_setcsr(0x1F80);
        __asm__ __volatile__("fninit");
        const ClothReply reply = {kClothMagic, good ? (DWORD)s.bytes.size() : 0, r.key};
        if (!PipeWrite(out, &reply, sizeof(reply)) || !PipeWrite(out, s.bytes.data(), reply.size)) return 8;
    }
    return 0;
}
