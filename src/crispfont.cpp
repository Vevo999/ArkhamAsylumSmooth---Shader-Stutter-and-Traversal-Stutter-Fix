#include "crispfont.h"
#include "stats.h"
#include "subtitle_font.h"
#include <d3d9.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
// Height of the letters at scale 1: capitals as high as those of the game (14 points, of which
// the outermost are half covered).
const double kPointsPerEm = 13.5 / 0.583;
const int kMaxTexture = 4096;

struct Made { CrispFont* font; BYTE* pixels; };
CRITICAL_SECTION g_lock;
bool g_lockMade = (InitializeCriticalSection(&g_lock), true);
double g_wanted, g_making, g_failed;      // under g_lock
bool g_running;                           // under g_lock
Made g_made;                              // under g_lock
CrispFont* volatile g_font;
struct Old { IDirect3DTexture9* texture; int frames; };
std::vector<Old> g_old;                   // render thread

struct Shape { int w, h, x, y; std::vector<BYTE> a; };       // y: from the baseline to the top row, downwards

// The dark edge: everything within the radius of the letter.
Shape Widen(const Shape& s, double radius) {
    const int r = (int)std::ceil(radius + 0.5);
    struct Dot { int x, y; int a; };
    std::vector<Dot> dots;
    for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++) {
        const double a = std::min(1.0, radius + 0.5 - std::sqrt((double)(x * x + y * y)));
        if (a > 0) dots.push_back({x, y, (int)(a * 256)});
    }
    Shape o = {s.w + 2 * r, s.h + 2 * r, s.x - r, s.y - r, {}};
    o.a.resize(o.w * o.h);
    for (int y = 0; y < s.h; y++) for (int x = 0; x < s.w; x++) {
        const int c = s.a[y * s.w + x];
        if (!c) continue;
        // Points inside the letter reach nothing that the points around them do not reach.
        if (c == 255 && x && y && x + 1 < s.w && y + 1 < s.h && s.a[y * s.w + x - 1] == 255 && s.a[y * s.w + x + 1] == 255 && s.a[(y - 1) * s.w + x] == 255 && s.a[(y + 1) * s.w + x] == 255) {
            o.a[(y + r) * o.w + x + r] = 255;
            continue;
        }
        for (const Dot& d : dots) {
            BYTE& to = o.a[(y + r + d.y) * o.w + x + r + d.x];
            const int v = c * d.a >> 8;
            if (v > to) to = (BYTE)v;
        }
    }
    return o;
}

DWORD WINAPI Make(void*) {
    for (;;) {
        EnterCriticalSection(&g_lock);
        const double scale = g_making = g_wanted;
        g_wanted = 0;
        if (!scale) g_running = false;
        LeaveCriticalSection(&g_lock);
        if (!scale) return 0;
        LARGE_INTEGER f; QueryPerformanceFrequency(&f);
        const LONGLONG start = Now();
        CrispFont* font = new CrispFont();
        BYTE* pixels = nullptr;
        const bool ok = CrispDraw(scale, *font, pixels);
        if (ok) LogLine("legendas nitidas: %u letras para o tamanho %.2f em %.0f ms, imagem de %dx%d", (unsigned)font->letters.size(), scale, (Now() - start) * 1000.0 / f.QuadPart, font->width, font->height);
        else LogLine("legendas nitidas: o Windows nao desenhou as letras, ficam as do jogo");
        EnterCriticalSection(&g_lock);
        if (ok) { if (g_made.font) { delete g_made.font; free(g_made.pixels); } g_made = {font, pixels}; }
        else { g_failed = scale; delete font; }
        LeaveCriticalSection(&g_lock);
    }
}

IDirect3DTexture9* Upload(IDirect3DDevice9* device, const CrispFont& f, const BYTE* pixels) {
    IDirect3DTexture9* t = nullptr;
    if (FAILED(device->CreateTexture(f.width, f.height, 1, 0, D3DFMT_A8L8, D3DPOOL_MANAGED, &t, nullptr)) || !t) return nullptr;
    D3DLOCKED_RECT r;
    if (FAILED(t->LockRect(0, &r, nullptr, 0))) { t->Release(); return nullptr; }
    for (int y = 0; y < f.height; y++) {
        WORD* to = (WORD*)((BYTE*)r.pBits + y * r.Pitch);
        const BYTE* from = pixels + y * f.width;
        for (int x = 0; x < f.width; x++) to[x] = (WORD)(from[x] << 8 | 0xFF);
    }
    t->UnlockRect(0);
    return t;
}
}

bool CrispDraw(double scale, CrispFont& font, BYTE*& pixels) {
    DWORD count = 0;
    HANDLE file = AddFontMemResourceEx((void*)kSubtitleFont, sizeof(kSubtitleFont), nullptr, &count);
    if (!file) return false;
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT made = CreateFontW(-(int)std::floor(kPointsPerEm * scale + 0.5), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"ArkhamSmooth Subtitles");
    HGDIOBJ before = SelectObject(dc, made);
    wchar_t name[LF_FACESIZE] = L"";
    GetTextFaceW(dc, LF_FACESIZE, name);
    bool ok = !lstrcmpiW(name, L"ArkhamSmooth Subtitles");

    struct Job { Shape shape; CrispLetter::Part* part; };
    std::vector<Job> jobs;
    std::vector<wchar_t> codes;
    for (int c = 0x20; c < 0x180; c++) if (c < 0x7F || c >= 0xA0) codes.push_back((wchar_t)c);
    for (int c : {0x2013, 0x2014, 0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E, 0x2020, 0x2022, 0x2026, 0x2039, 0x203A, 0x20AC, 0x2122, 0x2212}) codes.push_back((wchar_t)c);
    const MAT2 same = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    std::vector<BYTE> raw;
    for (wchar_t c : codes) {
        if (!ok) break;
        WORD index = 0xFFFF;
        if (GetGlyphIndicesW(dc, &c, 1, &index, GGI_MARK_NONEXISTING_GLYPHS) != 1 || index == 0xFFFF) continue;
        GLYPHMETRICS m = {};
        const UINT how = GGO_GRAY8_BITMAP | GGO_GLYPH_INDEX | GGO_UNHINTED;
        const DWORD size = GetGlyphOutlineW(dc, index, how, &m, 0, nullptr, &same);
        if (size == GDI_ERROR) { ok = false; break; }
        CrispLetter& l = font.letters[c] = {};
        l.advance = m.gmCellIncX;
        if (!size) continue;                              // a space
        raw.assign(size, 0);
        if (GetGlyphOutlineW(dc, index, how, &m, size, &raw[0], &same) == GDI_ERROR) { ok = false; break; }
        Shape s = {(int)m.gmBlackBoxX, (int)m.gmBlackBoxY, m.gmptGlyphOrigin.x, -m.gmptGlyphOrigin.y, {}};
        const int pitch = (s.w + 3) & ~3;
        if ((DWORD)(pitch * s.h) > size) { ok = false; break; }
        s.a.resize(s.w * s.h);
        for (int y = 0; y < s.h; y++) for (int x = 0; x < s.w; x++) s.a[y * s.w + x] = (BYTE)std::min(255, raw[y * pitch + x] * 255 / 64);
        jobs.push_back({Widen(s, std::max(1.0, scale)), &l.edge});
        jobs.push_back({std::move(s), &l.fill});
    }
    SelectObject(dc, before);
    DeleteObject(made);
    DeleteDC(dc);
    RemoveFontMemResourceEx(file);
    if (!ok || jobs.size() < 100) return false;

    // Tallest first, in rows, with an empty point around each.
    std::stable_sort(jobs.begin(), jobs.end(), [](const Job& a, const Job& b) { return a.shape.h > b.shape.h; });
    int high = 0;
    for (font.width = 512; font.width <= kMaxTexture; font.width *= 2) {
        int x = 0, y = 0, row = 0;
        for (Job& j : jobs) {
            const int w = j.shape.w + 2, h = j.shape.h + 2;
            if (x + w > font.width) { x = 0; y += row; row = 0; }
            *j.part = {x + 1, y + 1, j.shape.w, j.shape.h, j.shape.x, j.shape.y};
            x += w; row = std::max(row, h);
        }
        high = y + row;
        if (high <= font.width) break;
    }
    if (font.width > kMaxTexture) return false;
    for (font.height = 256; font.height < high;) font.height *= 2;
    pixels = (BYTE*)calloc(font.width, font.height);
    if (!pixels) return false;
    for (const Job& j : jobs)
        for (int y = 0; y < j.shape.h; y++) memcpy(pixels + (j.part->v + y) * font.width + j.part->u, &j.shape.a[y * j.shape.w], j.shape.w);
    font.scale = scale;
    return true;
}

void CrispWant(double scale) {
    if (scale <= 1 || !g_lockMade) return;
    CrispFont* have = g_font;
    if (have && have->scale == scale) return;
    EnterCriticalSection(&g_lock);
    if (g_making != scale && g_wanted != scale && g_failed != scale && !(g_made.font && g_made.font->scale == scale)) {
        g_wanted = scale;
        if (!g_running) {
            HANDLE t = CreateThread(nullptr, 0, &Make, nullptr, 0, nullptr);
            if (t) { g_running = true; CloseHandle(t); } else { g_wanted = 0; g_failed = scale; }
        }
    }
    LeaveCriticalSection(&g_lock);
}

void CrispFrame(IDirect3DDevice9* device) {
    // What was drawn with older letters may still be on its way for a few frames.
    for (size_t i = 0; i < g_old.size();) {
        if (--g_old[i].frames > 0) { i++; continue; }
        g_old[i].texture->Release();
        g_old.erase(g_old.begin() + i);
    }
    if (!g_made.font || !TryEnterCriticalSection(&g_lock)) return;
    const Made m = g_made;
    g_made = {};
    LeaveCriticalSection(&g_lock);
    if (!m.font) return;
    m.font->texture = Upload(device, *m.font, m.pixels);
    free(m.pixels);
    if (!m.font->texture) {
        LogLine("legendas nitidas: a placa de video nao aceitou as letras, ficam as do jogo");
        EnterCriticalSection(&g_lock); g_failed = m.font->scale; LeaveCriticalSection(&g_lock);
        delete m.font;
        return;
    }
    CrispFont* old = g_font;
    g_font = m.font;
    if (old) g_old.push_back({old->texture, 300});
}

void CrispForget() {
    CrispFont* old = g_font;
    g_font = nullptr;
    if (old) old->texture->Release();
    for (Old& o : g_old) o.texture->Release();
    g_old.clear();
}

CrispFont* CrispFor(double scale) {
    CrispFont* f = g_font;
    return f && f->scale == scale ? f : nullptr;
}
