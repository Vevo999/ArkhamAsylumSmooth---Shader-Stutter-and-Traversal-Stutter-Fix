#pragma once
#include <windows.h>
#include <map>

// Letters for the subtitles, drawn from outlines for the size they have on the screen, so that
// one point of the letter is one point of the picture. The game itself only has small pictures
// of its letters, which get soft when they are enlarged.
struct IDirect3DDevice9;
struct IDirect3DTexture9;

struct CrispLetter {
    int advance;                          // to the next letter
    struct Part { int u, v, w, h, x, y; } fill, edge;     // place in the texture, size, and offset from the pen on the baseline
};
struct CrispFont {
    double scale;                         // 1 = the size that the letters of the game have
    int width, height;                    // of the texture
    IDirect3DTexture9* texture;
    std::map<wchar_t, CrispLetter> letters;
    void* forGame;                        // what subtitles.cpp makes of it for the game
};

// Any thread: letters of this size will be needed.
void CrispWant(double scale);
// Render thread, once per frame: puts the letters on the graphics card when they are ready.
void CrispFrame(IDirect3DDevice9* device);
// Before another device is created: the letters belong to the old one.
void CrispForget();
// Letters of exactly this size, or null while there are none. They stay valid.
CrispFont* CrispFor(double scale);

// The drawing itself, apart from the graphics card: 8-bit coverage, width * height.
bool CrispDraw(double scale, CrispFont& font, BYTE*& pixels);
