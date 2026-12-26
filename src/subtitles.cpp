#include "subtitles.h"
#include "gamecode.h"
#include "crispfont.h"
#include "stats.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {
struct Rect { int minX, minY, maxX, maxY; };
struct Color { float r, g, b, a; };
struct TextArray { void* data; int count, room; };       // TArray
struct Line { const wchar_t* text; int count, room; int rest[4]; };   // 28 bytes; an FString first
struct Canvas;
struct Font;
struct Manager;

// Offsets of the game's functions and data, filled in by Find.
DWORD g_atTrim, g_atSplit, g_atDraw, g_atMovie, g_atWrap, g_atFree, g_atDrawString, g_atStringSize, g_atLargeFont, g_atEngine, g_atBlack;
DWORD g_atBatch, g_atVertex, g_atTriangle;       // 0 when the letters of the game have to do
const DWORD kSmallFontInEngine = 0x74, kBottomInManager = 0x48;

bool Find() {
    for (Place p : {P_TRIM_CALL, P_SPLIT_CALL, P_DRAW_CALL, P_MOVIE_CALL0, P_MOVIE_CALL1, P_TRIM, P_SPLIT, P_DRAW, P_MOVIE, P_WRAP, P_DRAW_STRING, P_STRING_SIZE, P_LARGE_FONT})
        if (!PlaceOf(p)) return false;
    g_atTrim = PlaceOf(P_TRIM); g_atSplit = PlaceOf(P_SPLIT); g_atDraw = PlaceOf(P_DRAW); g_atMovie = PlaceOf(P_MOVIE); g_atWrap = PlaceOf(P_WRAP);
    g_atDrawString = PlaceOf(P_DRAW_STRING); g_atStringSize = PlaceOf(P_STRING_SIZE); g_atLargeFont = PlaceOf(P_LARGE_FONT);
    if (CallTarget(PlaceOf(P_TRIM_CALL)) != g_atTrim || CallTarget(PlaceOf(P_SPLIT_CALL)) != g_atSplit || CallTarget(PlaceOf(P_DRAW_CALL)) != g_atDraw) return false;
    if (CallTarget(PlaceOf(P_MOVIE_CALL0)) != g_atMovie || CallTarget(PlaceOf(P_MOVIE_CALL1)) != g_atMovie) return false;
    // The one that frees the lines has many twins, so it is taken from where the game uses it.
    if (CallTarget(g_atMovie + 0xC2) != g_atWrap || !(g_atFree = CallTarget(g_atMovie + 0x2BA)) || !CodeIs(g_atFree, "\x6A\xFF\x68", 3)) return false;
    // cmp [engine], 0; ... push black; push edi; also small font and bottom line, by their distances
    if (CallTarget(g_atDraw + 0x67) != g_atLargeFont || !CodeIs(g_atDraw + 0x70, "\x8B\x79\x74", 3) || !CodeIs(g_atDraw + 0x8B, "\x68", 1) || !CodeIs(g_atDraw + 0xA0, "\xF3\x0F\x11\x43\x48", 5)) return false;
    g_atEngine = AddressIn(g_atDraw + 2); g_atBlack = AddressIn(g_atDraw + 0x8C);
    // What the game's own text drawing calls for each letter: the list to add to, a corner, a triangle.
    g_atBatch = CallTarget(g_atDrawString + 0x2AD); g_atVertex = CallTarget(g_atDrawString + 0x3B2); g_atTriangle = CallTarget(g_atDrawString + 0x575);
    if (!g_atBatch || !g_atVertex || !g_atTriangle || !CodeIs(g_atVertex, "\x56\x8B\xB1\x40\x01\x00\x00", 7) || !CodeIs(g_atTriangle, "\x51\x53\x55\x56\x33\xED\x33\xF6\x39\x69\x64", 11) ||
        !CodeIs(g_atBatch, "\x6A\xFF\x68", 3) || !CodeIs(g_atBatch + 0x26, "\x6A\x00\x8D\x4E\x18", 5) || !CodeIs(g_atBatch + 0x3A, "\x6A\x00\x8D\x4E\x24", 5) || !CodeIs(g_atDrawString + 0x289, "\x8B\x86\xAC\x00\x00\x00", 6)) g_atBatch = 0;
    return true;
}

template <class T> T At(DWORD offset) { return (T)(void*)(GameBase() + offset); }

typedef void(__thiscall* TrimFn)(Manager*, Canvas*, Rect*);
typedef void(__thiscall* SplitFn)(Manager*, Rect*);
typedef void(__thiscall* DrawFn)(Manager*, Canvas*, const wchar_t*, Rect*, const Color*);
typedef int(__cdecl* WrapFn)(const wchar_t*, Font*, int, TextArray*);
typedef void(__thiscall* FreeFn)(TextArray*);
typedef int(__cdecl* DrawStringFn)(Canvas*, float, float, const wchar_t*, Font*, const Color*, float, float, float, void*);
typedef void(__cdecl* StringSizeFn)(Font*, int*, int*, const wchar_t*, const wchar_t*);
typedef Font*(__thiscall* LargeFontFn)(void*, int);

unsigned g_percent;
const char* g_state;
volatile LONG g_lines, g_movieLines, g_crispLines, g_lastWidth, g_lastHeight;

struct Size { int width, height; };
// The picture that a canvas draws on, asked in the way the game's own trimming does.
Size PictureOf(Canvas* canvas) {
    typedef unsigned(__thiscall * SizeFn)(void*);
    void* target = *(void**)((BYTE*)canvas + 4);
    void* const* functions = *(void* const**)target;
    return {(int)((SizeFn)functions[2])(target), (int)((SizeFn)functions[3])(target)};
}

Font* FontFor(int width) {
    BYTE* engine = *At<BYTE**>(g_atEngine);
    if (!engine) return nullptr;
    return width >= 800 ? At<LargeFontFn>(g_atLargeFont)(engine, 0) : *(Font**)(engine + kSmallFontInEngine);
}

// ---------------------------------------------------------------- letters of our own
struct Vec4 { float x, y, z, w; };
struct Vec2 { float x, y; };
struct Glyph { int u, v, w, h; BYTE texture, unused[3]; int y; };       // of the game's fonts
typedef void*(__thiscall* BatchFn)(Canvas*, int, void*, int);
typedef int(__thiscall* VertexFn)(void*, const Vec4*, const Vec2*, const Color*, DWORD);
typedef void(__thiscall* TriangleFn)(void*, int, int, int, void*, int);

template <class T> T& Field(void* object, DWORD offset) { return *(T*)((BYTE*)object + offset); }

// The font that comes with the game, known by the places of its letters. Translations made by
// fans put other letters in those places, and then only the font itself knows what they are.
bool IsOriginal(Font* font) {
    static Font* volatile seen; static volatile bool original;
    if (seen == font) return original;
    const TextArray& glyphs = Field<TextArray>(font, 0x30);
    bool same = glyphs.count == 276 && glyphs.data;
    if (same) {
        DWORD h = 2166136261u;
        for (int i = 0; i < glyphs.count; i++) {
            const Glyph& g = ((const Glyph*)glyphs.data)[i];
            for (DWORD v : {(DWORD)g.u, (DWORD)g.v, (DWORD)g.w, (DWORD)g.h, (DWORD)g.texture, (DWORD)g.y}) h = (h ^ v) * 16777619u;
        }
        same = h == 0x6C4E8F2E;
    }
    original = same; seen = font;
    static volatile LONG told;
    if (!same && !InterlockedExchange(&told, 1)) LogLine("legendas nitidas: a fonte do jogo foi trocada, as letras dela ficam");
    return same;
}

// The game draws with a texture object of its own. This is a copy of the one of its font, which
// points to our texture and stays forever, so nothing ever counts it down to zero.
struct TextureForGame {
    BYTE object[0x100];                   // +0x14 texture, +0x18 sampler
    DWORD texture[16], sampler[16];       // [0] functions, [1] references, then the contents
};
void* ForGame(CrispFont* crisp, Font* font) {
    if (crisp->forGame) return crisp->forGame;
    const TextArray& textures = Field<TextArray>(font, 0x3C);
    void* picture = textures.count > 0 ? *(void**)textures.data : nullptr;
    BYTE* object = picture ? Field<BYTE*>(picture, 0xAC) : nullptr;
    if (!object) return nullptr;
    BYTE *texture = Field<BYTE*>(object, 0x14), *sampler = Field<BYTE*>(object, 0x18);
    if (!texture || !sampler) return nullptr;
    TextureForGame* t = (TextureForGame*)calloc(1, sizeof(TextureForGame));
    if (!t) return nullptr;
    memcpy(t->object, object, sizeof(t->object));
    memcpy(t->texture, texture - 0xC, 16);
    memcpy(t->sampler, sampler - 8, 0x24);
    t->texture[1] = t->sampler[1] = 0x40000000;
    t->texture[2] = (DWORD)(ULONG_PTR)crisp->texture;
    t->texture[3] &= ~1u;                 // the letters are not in sRGB
    t->sampler[2] = t->sampler[3] = 2;    // linear, larger and smaller
    t->sampler[4] = 0;                    // there are no smaller versions
    *(void**)(t->object + 0x14) = &t->texture[3];
    *(void**)(t->object + 0x18) = &t->sampler[2];
    // Two threads may get here together; one of the copies is then left unused.
    void* first = InterlockedCompareExchangePointer(&crisp->forGame, t->object, nullptr);
    if (first) free(t);
    return first ? first : t->object;
}

// Where a point has to be on the canvas for the middle of a letter's points to fall on the
// middle of the points of the picture. Read from the canvas, which may or may not move
// everything by half a point.
bool HalfPoint(Canvas* canvas, Vec2& shift) {
    const TextArray& stack = Field<TextArray>(canvas, 0x24);
    const Size z = PictureOf(canvas);
    if (!stack.data || stack.count < 1 || z.width <= 0 || z.height <= 0) return false;
    const float* m = (const float*)((BYTE*)stack.data + (stack.count - 1) * 0x50);
    if (m[1] || m[4] || std::fabs(m[0] * z.width / 2 - 1) > 1e-3 || std::fabs(m[5] * z.height / 2 + 1) > 1e-3 || std::fabs(m[15] - 1) > 1e-3) return false;
    const double x = (m[12] + 1.0) * z.width / 2, y = (1.0 - m[13]) * z.height / 2;
    if (std::fabs(x) > 4 || std::fabs(y) > 4) return false;
    shift = {(float)(-0.5 - x), (float)(-0.5 - y)};
    return true;
}

bool DrawCrisp(Canvas* canvas, const wchar_t* text, Font* font, const Rect& r, const Color* color, double scale) {
    CrispFont* crisp = g_atBatch ? CrispFor(scale) : nullptr;
    if (!crisp || !IsOriginal(font)) return false;
    int width = 0;
    for (const wchar_t* c = text; *c; c++) {
        auto l = crisp->letters.find(*c);
        if (l == crisp->letters.end()) return false;
        width += l->second.advance;
    }
    Vec2 shift;
    void* texture = HalfPoint(canvas, shift) ? ForGame(crisp, font) : nullptr;
    if (!texture) return false;
    const float left = (float)std::floor((r.minX + r.maxX - width) / 2.0) + shift.x, base = (float)std::floor(r.maxY + 22 * scale + 0.5) + shift.y;
    void* batch = At<BatchFn>(g_atBatch)(canvas, 1, texture, 2);
    if (!batch) return false;
    const VertexFn vertex = At<VertexFn>(g_atVertex);
    const TriangleFn triangle = At<TriangleFn>(g_atTriangle);
    const BYTE* hit = Field<BYTE*>(canvas, 0x14);
    const DWORD id = hit ? *(const DWORD*)(hit + 0xC) : 0xFFFFFFFF;
    const float alpha = Field<float>(canvas, 0);
    for (int pass = 0; pass < 2; pass++) {
        Color c = pass ? *color : *At<const Color*>(g_atBlack);
        c.a *= alpha;
        float pen = left;
        for (const wchar_t* t = text; *t; t++) {
            const CrispLetter& l = crisp->letters.find(*t)->second;
            const CrispLetter::Part& p = pass ? l.fill : l.edge;
            if (p.w) {
                const float x0 = pen + p.x, y0 = base + p.y, x1 = x0 + p.w, y1 = y0 + p.h;
                const float u0 = (float)p.u / crisp->width, v0 = (float)p.v / crisp->height, u1 = (float)(p.u + p.w) / crisp->width, v1 = (float)(p.v + p.h) / crisp->height;
                const Vec4 at[4] = {{x0, y0, 0, 1}, {x0, y1, 0, 1}, {x1, y0, 0, 1}, {x1, y1, 0, 1}};
                const Vec2 uv[4] = {{u0, v0}, {u0, v1}, {u1, v0}, {u1, v1}};
                int v[4];
                for (int i = 0; i < 4; i++) v[i] = vertex(batch, &at[i], &uv[i], &c, id);
                triangle(batch, v[0], v[2], v[3], texture, 2);
                triangle(batch, v[0], v[3], v[1], texture, 2);
            }
            pen += l.advance;
        }
    }
    return true;
}

// The space of the game's font has a corner of the letters below it in its picture. Enlarged, it
// shows as dots under the line, so every word is drawn by itself and the spaces are not drawn.
void DrawWords(Canvas* canvas, const wchar_t* text, Font* font, float x, float y, const Color* color, float s) {
    const DrawStringFn draw = At<DrawStringFn>(g_atDrawString);
    std::wstring all = text;
    for (size_t at = 0; (at = all.find_first_not_of(L' ', at)) != all.npos;) {
        const size_t end = std::min(all.find(L' ', at), all.size());
        int before = 0, h = 0;
        if (at) At<StringSizeFn>(g_atStringSize)(font, &before, &h, L"%s", all.substr(0, at).c_str());
        draw(canvas, x + before * s, y, all.substr(at, end - at).c_str(), font, color, s, s, 0, nullptr);
        at = end;
    }
}

void DrawLine(Canvas* canvas, const wchar_t* text, Font* font, const Rect& r, const Color* color, double scale) {
    if (DrawCrisp(canvas, text, font, r, color, scale)) { InterlockedIncrement(&g_crispLines); return; }
    int w = 0, h = 0;
    At<StringSizeFn>(g_atStringSize)(font, &w, &h, L"%s", text);
    const float s = (float)scale;
    const float x = (float)std::floor((r.minX + r.maxX) / 2.0 - w * scale / 2), y = (float)r.maxY;
    const float o = (float)std::max(1.0, std::floor(scale + 0.5));
    const Color* black = At<const Color*>(g_atBlack);
    // The game draws four dark copies one pixel away. Larger letters also need the sides.
    static const signed char around[8][2] = {{-1, -1}, {-1, 1}, {1, 1}, {1, -1}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (auto& a : around) DrawWords(canvas, text, font, x + a[0] * o, y + a[1] * o, black, s);
    DrawWords(canvas, text, font, x, y, color, s);
}

// ---------------------------------------------------------------- spoken lines
// These three calls follow each other in one function on the main thread.
double g_scale = 1;

void __thiscall H_Trim(Manager* m, Canvas* canvas, Rect* r) {
    At<TrimFn>(g_atTrim)(m, canvas, r);
    const Size z = PictureOf(canvas);
    g_scale = SubtitleScaleFor(z.width, z.height, g_percent);
    CrispWant(g_scale);
    InterlockedExchange(&g_lastWidth, z.width);
    InterlockedExchange(&g_lastHeight, z.height);
}

void __thiscall H_Split(Manager* m, Rect* r) {
    // The text is cut into lines that fit the width, measured with letters of the normal size.
    Rect narrow = *r;
    const int width = r->maxX - r->minX, cut = width - (int)(width / g_scale);
    narrow.minX += cut / 2;
    narrow.maxX -= cut - cut / 2;
    At<SplitFn>(g_atSplit)(m, &narrow);
}

void __thiscall H_Draw(Manager* m, Canvas* canvas, const wchar_t* text, Rect* r, const Color* color) {
    const double scale = g_scale;
    const int width = r->maxX - r->minX;
    Font* font = scale > 1 ? FontFor(width) : nullptr;
    if (!font) { At<DrawFn>(g_atDraw)(m, canvas, text, r, color); return; }
    r->maxY -= (int)std::ceil((width >= 800 ? 26 : 18) * scale);
    *(float*)((BYTE*)m + kBottomInManager) = (float)r->maxY;
    DrawLine(canvas, text, font, *r, color, scale);
    InterlockedIncrement(&g_lines);
}

// ---------------------------------------------------------------- lines of the films
// Render thread. The game has already taken one line of the normal height off the bottom.
void __thiscall H_Movie(Manager* m, Canvas* canvas, const wchar_t* text, Rect* r, const Color* color) {
    const int width = r->maxX - r->minX, line = width >= 800 ? 26 : 18;
    const Size z = PictureOf(canvas);
    const double scale = SubtitleScaleFor(z.width, z.height, g_percent);
    CrispWant(scale);
    Font* font = scale > 1 && text ? FontFor(width) : nullptr;
    if (!font) { At<DrawFn>(g_atMovie)(m, canvas, text, r, color); return; }
    TextArray lines = {nullptr, 0, 0};
    At<WrapFn>(g_atWrap)(text, font, (int)(width / scale), &lines);
    for (int i = lines.count - 1; i >= 0; i--) {
        r->maxY -= (int)std::ceil(line * scale);
        const Line& l = ((const Line*)lines.data)[i];
        if (l.count > 0 && l.text) DrawLine(canvas, l.text, font, *r, color, scale);
        InterlockedIncrement(&g_movieLines);
    }
    At<FreeFn>(g_atFree)(&lines);
}
}

double SubtitleScaleFor(int width, int height, unsigned percent) {
    if (!percent || width <= 0 || height <= 0) return 1;
    // The width counts too, so that narrow pictures keep room for the text. Asking for more
    // than the normal size never leaves less than 800 pixels, where the game changes its font.
    double s = std::min(height / 720.0, width / 1280.0) * percent / 100;
    s = std::min(s, width / 1000.0);
    return s < 1.02 ? 1 : std::min(s, 12.0);
}

void SubtitlesInit(unsigned percent) { g_percent = percent; }

void SubtitlesInstall() {
    if (!g_percent || g_state) return;
    g_state = "desligadas";
    if (!Find()) { LogLine("legendas maiores desligadas: o jogo tem outro codigo ali"); return; }
    bool ok = RedirectCall(PlaceOf(P_TRIM_CALL), (void*)&H_Trim) && RedirectCall(PlaceOf(P_SPLIT_CALL), (void*)&H_Split) && RedirectCall(PlaceOf(P_DRAW_CALL), (void*)&H_Draw);
    for (Place p : {P_MOVIE_CALL0, P_MOVIE_CALL1}) ok = RedirectCall(PlaceOf(p), (void*)&H_Movie) && ok;
    g_state = ok ? "ligadas" : "incompletas";
    LogLine("legendas maiores %s: %u%% do tamanho de 1280x720", g_state, g_percent);
}

void SubtitlesPicture(int width, int height) { CrispWant(SubtitleScaleFor(width, height, g_percent)); }

void SubtitlesReport() {
    if (g_lines || g_movieLines)
        LogLine("legendas maiores %s: imagem %ldx%ld, %ld linhas de fala e %ld de filme desenhadas, %ld com as letras nitidas", g_state, g_lastWidth, g_lastHeight, g_lines, g_movieLines, g_crispLines);
}
