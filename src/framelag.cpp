#include "framelag.h"
#include "gamecode.h"
#include "stats.h"
#include <algorithm>

namespace {
// mov ecx, [switch]; push ecx; mov ecx, <frame end>; call <wait for the drawing>
volatile LONG* g_switch;
bool g_on, g_ready, g_tried;
LagRule g_rule;
LONGLONG g_freq;
LONG g_direct, g_overlapped, g_changes;
bool g_last = true;
}

bool LagRule::Next(LONGLONG busy, LONGLONG interval, LONGLONG now, LONGLONG frequency) {
    // A loading screen or a pause says nothing about the usual frame.
    if (busy <= 0 || busy > frequency / 20) return overlap;
    const double share = (double)busy / interval;
    load = frames ? load + (share - load) / std::min(frames + 1, 32) : share;
    frames++;
    if (overlap) {
        if (now < retryAt || frames < 64 || load > 0.7) return overlap;
        overlap = false;
    } else {
        if (frames < 16 || load < 0.92) {
            if (frames > 2000) pause = 0;        // it has worked well for a while
            return overlap;
        }
        overlap = true;
        pause = pause ? std::min(pause * 2, 120 * frequency) : 5 * frequency;
        retryAt = now + pause;
    }
    frames = 0;
    return overlap;
}

void LagRule::Hold(LONGLONG until) {
    retryAt = std::max(retryAt, until);
    if (overlap) return;
    overlap = true;
    frames = 0;
}

void FrameLagStreaming() {
    if (!g_ready) return;
    g_rule.Hold(Now() + 8 * g_freq);
    // The game looks at it at the end of the frame, so this one counts already.
    if (!*g_switch) *g_switch = 1;
}

void FrameLagInit(bool enabled) {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    g_freq = f.QuadPart;
    g_on = enabled;
}

void FrameLagFrame(LONGLONG busy, LONGLONG interval) {
    if (!g_on) return;
    if (!g_tried) {
        g_tried = true;
        const DWORD sync = PlaceOf(P_FRAME_SYNC);
        if (sync) g_switch = (volatile LONG*)(GameBase() + AddressIn(sync + 2));
        g_ready = sync && (*g_switch == 0 || *g_switch == 1);
        LogLine("controles sem o quadro de atraso: %s", !g_ready ? "desligado, o jogo tem outro codigo ali" : *g_switch ? "ligado" : "o jogo ja esta assim");
        // Someone who turned the overlap off keeps it off.
        if (g_ready && !*g_switch) g_ready = false;
    }
    if (!g_ready || !interval) return;
    const bool before = g_last, want = g_rule.Next(busy, interval, Now(), g_freq);
    g_last = want;
    if (want != before) g_changes++;
    ++(want ? g_overlapped : g_direct);
    if (*g_switch != (want ? 1 : 0)) *g_switch = want ? 1 : 0;
}

void FrameLagReport() {
    if (g_direct + g_overlapped)
        LogLine("controles sem o quadro de atraso: %.0f%% dos quadros, %ld trocas", 100.0 * g_direct / (g_direct + g_overlapped), g_changes);
}
