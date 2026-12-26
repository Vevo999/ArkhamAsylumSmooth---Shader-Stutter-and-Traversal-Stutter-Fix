#pragma once
#include <windows.h>
#include <cstdint>

// What the game passes to PhysX, from its own code (959b60): NxClothMeshDesc of PhysX 2.8.
struct ClothDesc {
    DWORD vertices, triangles, vertexStride, triangleStride;
    const BYTE *points, *indices;
    DWORD flags, massStride, vertexFlagStride;
    const BYTE *masses, *vertexFlags;
    float welding;
};
static_assert(sizeof(ClothDesc) == 48, "layout of the game");
struct ClothKey { uint64_t a, b; bool operator<(const ClothKey& o) const { return a != o.a ? a < o.a : b < o.b; } };

// The DLL and the helper process that prepares cloth talk through two pipes. A request is
// followed by the four lists of the description, in this order: points, indices, masses, flags.
const DWORD kClothMagic = 0x43534132;
struct ClothRequest {
    DWORD magic;
    WORD fpu; WORD unused; DWORD sse;    // rounding of the game's main thread, which changes the results
    float params[3];                     // NxCookingParams of the game
    ClothKey key;
    ClothDesc desc;
};
struct ClothReply { DWORD magic; DWORD size; ClothKey key; };     // size 0 = PhysX refused it

inline void ClothLists(const ClothDesc& d, DWORD size[4]) {
    size[0] = d.vertices * d.vertexStride;
    size[1] = d.indices ? d.triangles * d.triangleStride : 0;
    size[2] = d.masses ? d.vertices * d.massStride : 0;
    size[3] = d.vertexFlags ? d.vertices * d.vertexFlagStride : 0;
}
inline bool ClothSane(const ClothDesc& d) {
    return d.points && d.vertices && d.vertices <= 200000 && d.triangles <= 400000 && d.vertexStride >= 12 && d.vertexStride <= 256
        && d.triangleStride <= 64 && d.massStride <= 64 && d.vertexFlagStride <= 64;
}
inline bool PipeRead(HANDLE h, void* to, DWORD n) {
    for (DWORD got; n; n -= got, to = (BYTE*)to + got) if (!ReadFile(h, to, n, &got, nullptr) || !got) return false;
    return true;
}
inline bool PipeWrite(HANDLE h, const void* from, DWORD n) {
    for (DWORD put; n; n -= put, from = (const BYTE*)from + put) if (!WriteFile(h, from, n, &put, nullptr) || !put) return false;
    return true;
}
