#include "distance.h"
#include "gamecode.h"
#include "stats.h"
#include <cstring>

namespace {
float g_draw = 1, g_drawInverse = 1, g_lodInverse = 1, g_lodInverseSquared = 1;
bool g_done;
volatile LONG g_height;
LONG g_heightSet;
DWORD g_points;             // where the game keeps its smallest object, 0 = left alone
float g_leastOriginal;

// Small pieces of code that the game's own code calls in place of one instruction.
BYTE* g_code;
unsigned g_used;
const unsigned kCodeSize = 4096;

struct Piece {
    BYTE bytes[48]; unsigned n = 0;
    Piece& Add(std::initializer_list<int> list) { for (int b : list) bytes[n++] = (BYTE)b; return *this; }
    Piece& Address(const float* p) { memcpy(bytes + n, &p, 4); n += 4; return *this; }
};

// Puts a call to the piece over the instruction of 6 to 8 bytes at an offset, in one write: the
// render thread may be running that code.
bool CallInstead(DWORD offset, unsigned length, const Piece& piece) {
    BYTE* const to = g_code + g_used;
    memcpy(to, piece.bytes, piece.n);
    g_used += (piece.n + 15) & ~15u;
    BYTE now[8];
    memcpy(now, GameBase() + offset, 8);
    const DWORD distance = (DWORD)(ULONG_PTR)to - (DWORD)(ULONG_PTR)(GameBase() + offset + 5);
    now[0] = 0xE8;
    memcpy(now + 1, &distance, 4);
    if (length == 6) now[5] = 0x90;
    if (length == 8) { now[5] = 0x0F; now[6] = 0x1F; now[7] = 0x00; }
    return WriteCode8(offset, now);
}

// movss xmmN, [view + 650h], how much the zoom enlarges the picture: as if everything was closer.
bool ScaleZoom(Place place, const float* by) {
    const DWORD at = PlaceOf(place);
    Piece p;
    memcpy(p.bytes, GameBase() + at, p.n = 8);
    const int xmm = p.bytes[3] >> 3 & 7;
    p.Add({0xF3, 0x0F, 0x59, 0x05 | xmm << 3}).Address(by).Add({0xC3});
    return CallInstead(at, 8, p);
}

bool SetNumber(DWORD offset, float value) {
    DWORD old;
    float* at = (float*)(GameBase() + offset);
    if (!VirtualProtect(at, 4, PAGE_READWRITE, &old)) return false;
    *at = value;
    VirtualProtect(at, 4, old, &old);
    return true;
}
float NumberAt(DWORD offset) { float v; memcpy(&v, GameBase() + offset, 4); return v; }

bool InstallDraw() {
    const DWORD limits = PlaceOf(P_DRAW_LIMITS), small = PlaceOf(P_SMALL_OBJECTS);
    if (!limits || !small || !PlaceOf(P_LOD_DYNAMIC)) return false;
    const DWORD points = AddressIn(small + 2);
    const float least = NumberAt(points);
    if (!(least > 1 && least < 200)) return false;
    // fld [ebx + 12Ch]: the farthest distance. 0 = no limit, and a negative one marks the sky.
    Piece far_;
    far_.Add({0xD9, 0x83, 0x2C, 1, 0, 0, 0x50, 0xD9, 0xE4, 0xDF, 0xE0, 0xF6, 0xC4, 0x41, 0x75, 6, 0xD8, 0x0D}).Address(&g_draw).Add({0x58, 0xC3});
    // fld [ebx + 124h]: the closest one. It moves as well, for the pairs where one object takes the place of the other.
    Piece near_;
    near_.Add({0xD9, 0x83, 0x24, 1, 0, 0, 0xD8, 0x0D}).Address(&g_draw).Add({0xC3});
    if (!(CallInstead(limits, 6, far_) && CallInstead(limits + 9, 6, near_) && ScaleZoom(P_LOD_DYNAMIC, &g_drawInverse))) return false;
    g_points = points;
    g_leastOriginal = least;
    return true;
}

// The game reads the number again for every picture, so it follows a change of resolution.
void FollowPicture() {
    const LONG height = g_height;
    if (!g_points || height == g_heightSet) return;
    g_heightSet = height;
    const float points = SmallObjectPoints(g_leastOriginal, g_draw, height);
    if (SetNumber(g_points, points)) LogLine("menor objeto desenhado: %.2f pontos com a imagem em %ld linhas, o jogo usa %.0f", points, height, g_leastOriginal);
}

bool InstallLod() {
    // The passes that pick the version of a mesh: all of them or none, so that a shadow and the
    // mesh that it falls on are the same one.
    const Place passes[] = {P_LOD_MESH, P_LOD_SHADOW0, P_LOD_SHADOW1, P_LOD_DEPTH, P_LOD_LIGHT};
    for (Place p : passes) if (!PlaceOf(p)) return false;
    const DWORD decal = PlaceOf(P_LOD_DECAL), character = PlaceOf(P_LOD_CHARACTER), tree = PlaceOf(P_LOD_TREE);
    if (!decal || !character || !tree) return false;
    const DWORD scale = AddressIn(character + 4);
    if (NumberAt(scale) != 1.0f) return false;
    for (Place p : passes) if (!ScaleZoom(p, &g_lodInverse)) return false;
    // movss xmm1, [esp + 40h], a squared distance; the call puts four more bytes on the stack.
    Piece p;
    p.Add({0xF3, 0x0F, 0x10, 0x4C, 0x24, 0x44, 0xF3, 0x0F, 0x59, 0x0D}).Address(&g_lodInverseSquared).Add({0xC3});
    // fmul [eax + 650h]: how solid a tree, bush or plant looks. Near the distance where its versions
    // change, one fades out while the other fades in. It has to follow the passes above: with the
    // original distance here, the detailed version is clear long before the simple one takes over,
    // and the plant only shows up when the player is close (versions 0.3.0 and 0.3.1).
    Piece fade;
    fade.Add({0xD8, 0x88, 0x50, 6, 0, 0, 0xD8, 0x0D}).Address(&g_lodInverse).Add({0xC3});
    return CallInstead(tree, 6, fade) && CallInstead(decal, 6, p) && SetNumber(scale, g_lodInverse);
}
}

void DistancePicture(unsigned height) { InterlockedExchange(&g_height, (LONG)height); }

void DistanceInit(unsigned drawPercent, unsigned lodPercent) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    if (!drawPercent) drawPercent = DistanceFor(si.dwNumberOfProcessors, false);
    if (!lodPercent) lodPercent = DistanceFor(si.dwNumberOfProcessors, true);
    g_draw = drawPercent / 100.0f;
    g_drawInverse = 1 / g_draw;
    g_lodInverse = 100.0f / lodPercent;
    g_lodInverseSquared = g_lodInverse * g_lodInverse;
}

void DistanceInstall() {
    if (g_done) { FollowPicture(); return; }
    g_done = true;
    g_heightSet = -1;
    const bool draw = g_draw != 1, lod = g_lodInverse != 1;
    if (!draw && !lod) return;
    g_code = (BYTE*)VirtualAlloc(nullptr, kCodeSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!g_code) return;
    const char* const other = "original: o jogo tem outro codigo ali";
    char a[32], b[32];
    wsprintfA(a, "%d%%", (int)(g_draw * 100 + 0.5f));
    wsprintfA(b, "%d%%", (int)(100 / g_lodInverse + 0.5f));
    const char* drawn = !draw ? "original" : InstallDraw() ? a : other;
    const char* detail = !lod ? "original" : InstallLod() ? b : other;
    DWORD old;
    VirtualProtect(g_code, kCodeSize, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), g_code, kCodeSize);
    LogLine("distancia em que os objetos aparecem: %s; em que os modelos ficam simples: %s", drawn, detail);
}
