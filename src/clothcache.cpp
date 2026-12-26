#include "clothcache.h"
#include "clothwire.h"
#include "gamecode.h"
#include "stats.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>
#include <emmintrin.h>

namespace {
typedef ClothDesc Desc;
typedef ClothKey Key;
struct GameArray { BYTE* data; int count, room; };
struct Stream { void* const* functions; GameArray* bytes; int position; };       // of the game
typedef const float*(__thiscall* ParamsFn)(void*);
typedef bool(__thiscall* CookFn)(void*, const Desc&, Stream&);
typedef Stream&(__thiscall* StoreFn)(Stream*, const void*, DWORD);
const int kCookSlot = 0x1C / 4, kStoreSlot = 12;

struct Entry { std::vector<BYTE> bytes; bool saved, fromHelper; };
const DWORD kMagic = 0x43534131;         // also the version of the file
const size_t kMost = 24 << 20, kMostOne = 4 << 20;      // bytes kept
const LONG kChecked = 2;                 // uses that are compared with what PhysX makes

CRITICAL_SECTION g_lock;
bool g_lockMade = (InitializeCriticalSection(&g_lock), true);
std::map<Key, Entry> g_entries;          // under g_lock; entries are never removed
size_t g_size;                           // under g_lock
std::wstring g_file;
const char* g_state;
CookFn g_cook;
void* const* g_streamFunctions;
DWORD g_cooking;                         // where the game keeps the object that prepares
uint64_t g_seed;
volatile bool g_off;
volatile LONG g_made, g_used, g_checks, g_helperChecks, g_unsaved, g_loaded;
volatile LONGLONG g_madeTime, g_usedTime;

struct Hash {
    Key k;
    void Add(const void* data, size_t n) {
        const BYTE* p = (const BYTE*)data;
        for (; n >= 4; p += 4, n -= 4) { DWORD v; memcpy(&v, p, 4); Mix(v); }
        DWORD last = 0x80;
        for (; n; n--) last = last << 8 | *p++;
        Mix(last);
    }
    void Mix(DWORD v) {
        k.a = (k.a ^ v) * 0x100000001B3ull; k.a ^= k.a >> 29;
        k.b = (k.b + v) * 0x9E3779B97F4A7C15ull; k.b ^= k.b >> 32;
    }
};

bool KeyOf(const Desc& d, Key& key) {
    if (!ClothSane(d)) return false;
    Hash h = {{0xCBF29CE484222325ull ^ g_seed, 0x2545F4914F6CDD1Dull + g_seed}};
    const DWORD fixed[] = {d.vertices, d.triangles, d.vertexStride, d.triangleStride, d.indices != nullptr, d.flags, d.masses ? d.massStride : 0, d.vertexFlags ? d.vertexFlagStride : 0};
    h.Add(fixed, sizeof(fixed));
    h.Add(&d.welding, 4);
    h.Add(d.points, (size_t)d.vertices * d.vertexStride);
    if (d.indices) h.Add(d.indices, (size_t)d.triangles * d.triangleStride);
    if (d.masses) h.Add(d.masses, (size_t)d.vertices * d.massStride);
    if (d.vertexFlags) h.Add(d.vertexFlags, (size_t)d.vertices * d.vertexFlagStride);
    key = h.k;
    return true;
}

void Keep(const Key& key, const BYTE* made, size_t n, bool fromHelper) {
    EnterCriticalSection(&g_lock);
    if (g_size + n <= kMost && !g_entries.count(key)) {
        Entry& to = g_entries[key];
        to.bytes.assign(made, made + n); to.saved = false; to.fromHelper = fromHelper;
        g_size += n;
        InterlockedIncrement(&g_unsaved);
    }
    LeaveCriticalSection(&g_lock);
}
bool Has(const Key& key) {
    EnterCriticalSection(&g_lock);
    const bool has = g_entries.count(key) != 0;
    LeaveCriticalSection(&g_lock);
    return has;
}

bool __thiscall H_Cook(void* self, const Desc& d, Stream& s) {
    Key key;
    if (g_off || s.functions != g_streamFunctions || !s.bytes || s.bytes->count < 0 || !KeyOf(d, key)) return g_cook(self, d, s);
    const LONGLONG t0 = Now();
    const int before = s.bytes->count;
    EnterCriticalSection(&g_lock);
    auto e = g_entries.find(key);
    const Entry* known = e == g_entries.end() ? nullptr : &e->second;      // stays where it is
    LeaveCriticalSection(&g_lock);
    if (known && (known->fromHelper ? g_helperChecks : g_checks) >= kChecked) {
        ((StoreFn)s.functions[kStoreSlot])(&s, &known->bytes[0], (DWORD)known->bytes.size());
        InterlockedIncrement(&g_used);
        g_usedTime += Now() - t0;
        return true;
    }
    if (!g_cook(self, d, s)) return false;
    InterlockedIncrement(&g_made);
    g_madeTime += Now() - t0;
    const int n = s.bytes->count - before;
    if (n <= 0 || !s.bytes->data) return true;
    const BYTE* made = s.bytes->data + before;
    if (known) {
        if ((size_t)n == known->bytes.size() && !memcmp(made, &known->bytes[0], n)) InterlockedIncrement(known->fromHelper ? &g_helperChecks : &g_checks);
        else { g_off = true; g_state = "desligados: o PhysX fez um resultado diferente do guardado"; LogLine("tecidos guardados %s", g_state); }
        return true;
    }
    if ((size_t)n > kMostOne) return true;
    Keep(key, made, n, false);
    return true;
}

// ---------------------------------------------------------------- ahead of time
// A cloth that shows up for the first time is not in the cache. The helper process prepares it with
// the same PhysX, while the game goes on: the object gets its cloth some frames later, through the
// same function that the game calls when it creates it.
typedef void(__thiscall* InitFn)(char* component, void* scene);
typedef int(__thiscall* PointsFn)(char* mesh, GameArray*, float scale, int);
typedef void(__cdecl* FreeFn)(void*);
InitFn g_init;
PointsFn g_points;
FreeFn g_free;
DWORD g_world;                           // where the game keeps its world
struct Waiting { char* component; int index; char* mesh; void* scene; Key key; LONGLONG since; };
std::vector<Waiting> g_waiting;          // main thread
std::vector<std::vector<BYTE>> g_requests;               // under g_lock: a ClothRequest and its lists
std::map<Key, bool> g_asked;             // main thread
HANDLE g_request, g_helper;
enum { NONE, STARTING, READY, FAILED };
volatile LONG g_helperState;
std::wstring g_helperExe;
volatile LONG g_ahead, g_late;
LONGLONG g_longestWait, g_second;
const LONGLONG kPatience = 2;            // seconds, then the game prepares it itself

std::wstring FileOf(const void* code) {
    HMODULE m = nullptr;
    wchar_t p[MAX_PATH];
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)code, &m)) return L"";
    const DWORD n = GetModuleFileNameW(m, p, MAX_PATH);
    return n && n < MAX_PATH ? std::wstring(p, n) : L"";
}

DWORD WINAPI HelperThread(void*) {
    HMODULE loader = GetModuleHandleW(L"PhysXLoader.dll");
    const std::wstring loaderFile = loader ? FileOf(loader) : L"", cookingFile = FileOf((const void*)g_cook);
    SECURITY_ATTRIBUTES inherit = {sizeof(inherit), nullptr, TRUE};
    HANDLE theirs[2] = {}, to = nullptr, from = nullptr;
    PROCESS_INFORMATION pi = {};
    DWORD error = 0;
    if (!loaderFile.empty() && CreatePipe(&theirs[0], &to, &inherit, 1 << 20) && CreatePipe(&from, &theirs[1], &inherit, 1 << 20)) {
        SetHandleInformation(to, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(from, HANDLE_FLAG_INHERIT, 0);
        std::wstring cmd = L"\"" + g_helperExe + L"\" --cloth " + std::to_wstring((DWORD)(ULONG_PTR)theirs[0]) + L" " + std::to_wstring((DWORD)(ULONG_PTR)theirs[1]) + L" \"" + loaderFile + L"\" \"" + cookingFile + L"\"";
        // Only these two handles, not every inheritable one of the game.
        SIZE_T size = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        std::vector<BYTE> room(size);
        STARTUPINFOEXW si = {};
        si.StartupInfo.cb = sizeof(si);
        si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)room.data();
        if (InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &size)) {
            if (!UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, theirs, sizeof(theirs), nullptr, nullptr)
                || !CreateProcessW(g_helperExe.c_str(), &cmd[0], nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, nullptr, nullptr, &si.StartupInfo, &pi)) error = GetLastError();
            DeleteProcThreadAttributeList(si.lpAttributeList);
        }
    }
    for (HANDLE h : theirs) if (h) CloseHandle(h);
    if (pi.hThread) CloseHandle(pi.hThread);
    InterlockedExchangePointer(&g_helper, pi.hProcess);
    ClothReply r;
    bool good = pi.hProcess && PipeRead(from, &r, sizeof(r)) && r.magic == kClothMagic;
    if (good && InterlockedCompareExchange(&g_helperState, READY, STARTING) == STARTING) LogLine("tecidos novos preparados fora do jogo: ligado");
    while (good && g_helperState == READY) {
        std::vector<BYTE> q;
        EnterCriticalSection(&g_lock);
        if (!g_requests.empty()) { q.swap(g_requests.front()); g_requests.erase(g_requests.begin()); }
        LeaveCriticalSection(&g_lock);
        if (q.empty()) { WaitForSingleObject(g_request, INFINITE); continue; }
        std::vector<BYTE> made;
        good = PipeWrite(to, q.data(), (DWORD)q.size()) && PipeRead(from, &r, sizeof(r)) && r.magic == kClothMagic && r.size && r.size <= kMostOne;
        if (good) { made.resize(r.size); good = PipeRead(from, made.data(), r.size); }
        if (good) { Keep(r.key, made.data(), made.size(), true); InterlockedIncrement(&g_ahead); }
    }
    InterlockedExchange(&g_helperState, FAILED);
    DWORD code = 0;
    if (pi.hProcess) { if (WaitForSingleObject(pi.hProcess, 100) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code); else TerminateProcess(pi.hProcess, 1); }
    LogLine("tecidos novos preparados fora do jogo: desligado, codigo %lu, erro %lu", code, error);
    if (to) CloseHandle(to);
    if (from) CloseHandle(from);
    return 0;
}

float At(const char* p, int offset) { return *(const float*)(p + offset); }
int IntAt(const char* p, int offset) { return *(const int*)(p + offset); }
const BYTE* PointerAt(const char* p, int offset) { return *(const BYTE* const*)(p + offset); }

// The scale that the game passes, computed in the same order (62b5f6). False when the cloth
// would not be created at all.
bool ScaleOf(const char* c, float& scale) {
    __m128 v = _mm_mul_ps(_mm_setr_ps(At(c, 0x174), At(c, 0x178), At(c, 0x17C), 0), _mm_set1_ps(At(c, 0x170)));
    if (const char* owner = (const char*)PointerAt(c, 0x40))
        v = _mm_mul_ps(_mm_mul_ps(_mm_set1_ps(At(owner, 0x6C)), _mm_setr_ps(At(owner, 0x70), At(owner, 0x74), At(owner, 0x78), 0)), v);
    float f[4];
    _mm_storeu_ps(f, v);
    scale = f[0];
    return fabsf(f[0] - f[1]) < 0.0001f && fabsf(f[0] - f[2]) < 0.0001f;
}

// Builds the description that the game would build for this mesh and scale (959b60).
bool Describe(char* mesh, float scale, GameArray& points, std::vector<DWORD>& flags, Desc& d) {
    if (IntAt(mesh, 0xD0) <= 0 || !IntAt(mesh, 0x164) || !g_points(mesh, &points, scale, 0) || !points.data || points.count <= 0) return false;
    const bool welded = IntAt(mesh, 0x170) != 0;
    d = {(DWORD)points.count, (DWORD)IntAt(mesh, welded ? 0x180 : 0x194) / 3, 12, 12, points.data, PointerAt(mesh, welded ? 0x17C : 0x190), 0, 4, 4, nullptr, nullptr, 0};
    if ((mesh[0x200] & 1) && !welded) {
        d.flags = 0x100;
        flags.assign(points.count, 0);
        const char* list = (const char*)PointerAt(mesh, 0x1E4);
        for (int i = 0; i < IntAt(mesh, 0x1E8); i++, list += 0x18) {
            if (list[8] != 2) continue;
            const int* vertex = (const int*)PointerAt(list, 0xC);
            for (int k = 0; k < IntAt(list, 0x10); k++) if (vertex[k] >= 0 && vertex[k] < points.count) flags[vertex[k]] = 0x80;
            d.vertexFlags = (const BYTE*)flags.data();
        }
    }
    return true;
}

void Ask(const Key& key, const Desc& d) {
    ClothRequest r = {};
    r.magic = kClothMagic; r.key = key; r.desc = d;
    __asm__ __volatile__("fnstcw %0" : "=m"(r.fpu));
    r.sse = _mm_getcsr();
    void* cooking = *(void**)(GameBase() + g_cooking);
    memcpy(r.params, ((ParamsFn)(*(void***)cooking)[1])(cooking), sizeof(r.params));
    DWORD size[4];
    ClothLists(d, size);
    const BYTE* list[4] = {d.points, d.indices, d.masses, d.vertexFlags};
    std::vector<BYTE> q((const BYTE*)&r, (const BYTE*)(&r + 1));
    for (int i = 0; i < 4; i++) q.insert(q.end(), list[i], list[i] + size[i]);
    EnterCriticalSection(&g_lock);
    g_requests.push_back(std::move(q));
    LeaveCriticalSection(&g_lock);
    SetEvent(g_request);
}

// True when the cloth of this component is being prepared and has to wait.
bool Postpone(char* c, void* scene) {
    char* mesh = (char*)PointerAt(c, 0x1B0);
    float scale;
    if (g_off || g_size > kMost - kMostOne || g_helperState != READY || !mesh || !scene || IntAt(c, 0x39C) || !ScaleOf(c, scale)) return false;
    const int scales = IntAt(mesh, 0x14C);
    for (int i = 0; i < scales; i++) if (fabsf(scale - ((const float*)PointerAt(mesh, 0x154))[i]) <= 0.0001f) return false;
    GameArray points = {};
    std::vector<DWORD> flags;
    Desc d;
    Key key;
    const bool wait = Describe(mesh, scale, points, flags, d) && KeyOf(d, key) && !Has(key);
    if (wait) {
        if (g_asked.insert({key, true}).second) Ask(key, d);
        const Waiting w = {c, IntAt(c, 4), mesh, scene, key, Now()};
        bool there = false;
        for (Waiting& old : g_waiting) if (old.component == c) { old = w; there = true; }
        if (!there) g_waiting.push_back(w);
    }
    if (points.data) g_free(points.data);
    return wait;
}
void __thiscall H_Init(char* component, void* scene) {
    if (!Postpone(component, scene)) g_init(component, scene);
}

void GiveCloth() {
    const LONGLONG start = Now();
    for (size_t i = 0; i < g_waiting.size();) {
        const Waiting w = g_waiting[i];
        const LONGLONG waited = start - w.since;
        const bool late = waited > kPatience * g_second;
        if (g_helperState == READY && !late && !Has(w.key)) { i++; continue; }
        if (Now() - start > g_second / 1000) return;      // the rest in the next frame
        g_waiting.erase(g_waiting.begin() + i);
        if (late && g_helperState == READY) {
            InterlockedIncrement(&g_late);
            InterlockedExchange(&g_helperState, FAILED);
            if (g_helper) TerminateProcess(g_helper, 1);
            SetEvent(g_request);
        }
        const char* world = *(const char* const*)(GameBase() + g_world);
        if (!GameObjectAlive(w.component, w.index) || !world || *(void* const*)(world + 0x15C) != w.scene) continue;
        // Still in the world, with the same mesh, wanting cloth and without any.
        if (!(w.component[0x44] & 1) || (const char*)PointerAt(w.component, 0x1B0) != w.mesh || !(w.component[0x358] & 1) || IntAt(w.component, 0x39C)) continue;
        g_longestWait = std::max(g_longestWait, waited);
        g_init(w.component, w.scene);
    }
}

void StartAhead() {
    const DWORD call = PlaceOf(P_CLOTH_INIT), points = PlaceOf(P_CLOTH_POINTS), release = PlaceOf(P_CLOTH_FREE);
    const DWORD init = call ? CallTarget(call + 0x14) : 0, free = release ? CallTarget(release + 0x11) : 0;
    if (g_helperExe.empty() || !init || !points || !free || !PlaceOf(P_OBJECT_LIST) || GetFileAttributesW(g_helperExe.c_str()) == INVALID_FILE_ATTRIBUTES) {
        LogLine("tecidos novos preparados fora do jogo: desligado, falta uma parte");
        return;
    }
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    g_second = f.QuadPart;
    g_init = (InitFn)(GameBase() + init); g_points = (PointsFn)(GameBase() + points); g_free = (FreeFn)(GameBase() + free);
    g_world = AddressIn(call + 7);
    g_request = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_helperState = STARTING;
    HANDLE t = CreateThread(nullptr, 256 << 10, HelperThread, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (!t) { g_helperState = FAILED; return; }
    CloseHandle(t);
    RedirectCall(call + 0x14, (const void*)&H_Init);
}

struct Header { DWORD magic, size; Key key; uint64_t check; };
uint64_t CheckOf(const Key& k, const std::vector<BYTE>& b) { Hash h = {{k.b, k.a}}; h.Add(b.data(), b.size()); return h.k.a ^ h.k.b; }
}

void ClothCacheInit(const std::wstring& file, const std::wstring& helper) { g_file = file; g_helperExe = helper; }

void ClothCacheLoad() {
    if (g_file.empty()) return;
    HANDLE f = CreateFileW(g_file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    Header h;
    DWORD n;
    bool good = true;
    while (ReadFile(f, &h, sizeof(h), &n, nullptr) && n == sizeof(h)) {
        std::vector<BYTE> b;
        good = h.magic == kMagic && h.size && h.size <= kMostOne;
        if (!good) break;
        b.resize(h.size);
        good = ReadFile(f, &b[0], h.size, &n, nullptr) && n == h.size && CheckOf(h.key, b) == h.check;
        if (!good) break;
        EnterCriticalSection(&g_lock);
        if (g_size + b.size() <= kMost && !g_entries.count(h.key)) { g_size += b.size(); Entry& e = g_entries[h.key]; e.bytes.swap(b); e.saved = true; e.fromHelper = false; g_loaded++; }
        LeaveCriticalSection(&g_lock);
    }
    CloseHandle(f);
    // A piece that was cut off while it was written, or another version: starts over.
    if (!good) {
        DeleteFileW(g_file.c_str());
        EnterCriticalSection(&g_lock);
        for (auto& e : g_entries) if (e.second.saved) { e.second.saved = false; g_unsaved++; }
        LeaveCriticalSection(&g_lock);
    }
}

void ClothCacheSave() {
    if (g_file.empty() || !g_unsaved || g_off) return;
    std::vector<const std::pair<const Key, Entry>*> list;
    EnterCriticalSection(&g_lock);
    for (auto& e : g_entries) if (!e.second.saved) { list.push_back(&e); e.second.saved = true; }
    g_unsaved = 0;
    LeaveCriticalSection(&g_lock);
    HANDLE f = CreateFileW(g_file.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    for (auto* e : list) {
        const std::vector<BYTE>& b = e->second.bytes;
        std::vector<BYTE> out(sizeof(Header) + b.size());
        const Header h = {kMagic, (DWORD)b.size(), e->first, CheckOf(e->first, b)};
        memcpy(&out[0], &h, sizeof(h)); memcpy(&out[sizeof(h)], &b[0], b.size());
        DWORD n;
        if (!WriteFile(f, &out[0], (DWORD)out.size(), &n, nullptr) || n != out.size()) break;
    }
    CloseHandle(f);
}

void ClothCacheFrame() {
    DWORD& where = g_cooking;
    if (!g_waiting.empty()) GiveCloth();
    if (g_state || g_file.empty()) return;
    if (!where) {
        const DWORD at = PlaceOf(P_CLOTH_COOK);
        if (!at) { g_state = "desligados: o jogo tem outro codigo ali"; LogLine("tecidos guardados %s", g_state); return; }
        where = AddressIn(at + 0x12);
        g_streamFunctions = (void* const*)(GameBase() + AddressIn(at + 4));
    }
    // The game asks PhysX for this object while it starts.
    void*** object = *(void****)(GameBase() + where);
    if (!object) return;
    void** slot = *object + kCookSlot;
    HMODULE m = nullptr;
    DWORD old;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)*slot, &m) || !VirtualProtect(slot, 4, PAGE_READWRITE, &old)) {
        g_state = "desligados: o PhysX nao e o esperado";
        LogLine("tecidos guardados %s", g_state);
        return;
    }
    // Another version of PhysX makes other results.
    auto nt = (const IMAGE_NT_HEADERS*)((const BYTE*)m + ((const IMAGE_DOS_HEADER*)m)->e_lfanew);
    g_seed = (uint64_t)nt->FileHeader.TimeDateStamp << 32 | nt->OptionalHeader.SizeOfImage;
    g_cook = (CookFn)*slot;
    InterlockedExchangePointer(slot, (void*)&H_Cook);
    VirtualProtect(slot, 4, old, &old);
    g_state = "ligados";
    LogLine("tecidos do PhysX guardados: ligados, %ld de outras vezes", g_loaded);
    StartAhead();
}

void ClothCacheReport() {
    if (!g_made && !g_used) return;
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    const double ms = 1000.0 / f.QuadPart;
    LogLine("tecidos do PhysX %s: %ld preparados em %.1f ms cada, %ld reaproveitados em %.2f ms cada, %ld conferidos, %u KB guardados; %ld preparados fora do jogo em ate %.0f ms, %ld atrasados",
            g_state, g_made, g_made ? g_madeTime * ms / g_made : 0, g_used, g_used ? g_usedTime * ms / g_used : 0, g_checks + g_helperChecks, (unsigned)(g_size >> 10), g_ahead, g_longestWait * ms, g_late);
}
