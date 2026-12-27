#include "frameparts.h"
#include "framelag.h"
#include "limiter.h"
#include "loadslice.h"
#include "stats.h"
#include <algorithm>
#include <cstdio>

namespace {
const char* const kNames[PARTS] = {"carga", "limpeza", "descarte", "areas"};
struct Frame { LONGLONG start, end, parts[PARTS]; };
const LONG kFrames = 16;
Frame g_frames[kFrames];                 // the last ones; read by the thread that presents
volatile LONG g_count;
LONGLONG g_now[PARTS];                   // of the frame that is running
LONGLONG g_interval;
double g_usual;                          // ticks of a frame without these parts
LONGLONG g_frequency;
LONG g_causes[PARTS + 2];                // the last two: the game itself, and the drawing

LONGLONG Frequency() {
    if (!g_frequency) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); g_frequency = f.QuadPart; }
    return g_frequency;
}
}

void PartAdd(FramePart part, LONGLONG ticks) {
    g_now[part] += ticks;
    if (g_now[part] > Frequency() / 5000) FrameLagStreaming();
}

void PartsEnd(LONGLONG start, LONGLONG end, LONGLONG interval) {
    Frame& f = g_frames[g_count % kFrames];
    f.start = start; f.end = end;
    LONGLONG own = end - start;
    for (int i = 0; i < PARTS; i++) { f.parts[i] = g_now[i]; own -= g_now[i]; g_now[i] = 0; }
    InterlockedIncrement(&g_count);
    g_interval = interval;
    // A loading screen says nothing about the usual frame.
    if (own > 0 && own < Frequency() / 20) g_usual += (own - g_usual) / 64;
}

unsigned PartsBudgetFor(unsigned most, double interval, double usual, double used) {
    if (interval <= 0) return most;
    // The game gives these parts 5 ms at 60 fps, which is three tenths of the frame. They get
    // that much also when nothing is left, or areas would come too late.
    const double least = interval * (used > 0 ? 0.15 : 0.3), left = interval - usual - used - 400;
    return (unsigned)std::min<double>(most, std::max(least, left));
}

unsigned PartsBudgetUs(unsigned most) {
    const double us = 1e6 / Frequency();
    LONGLONG used = 0;
    for (LONGLONG p : g_now) used += p;
    // Another program's limit makes the game wait inside the frame, which would count as work.
    const double usual = LimiterExternal() ? std::min<double>(g_usual, g_interval * 0.4) : g_usual;
    return PartsBudgetFor(most, g_interval * us, usual * us, used * us + LoadSliceNowUs());
}

void PartsLate(LONGLONG from, LONGLONG to, LONGLONG interval, char* text, int size) {
    const double ms = 1000.0 / Frequency();
    const LONG end = g_count;
    int n = 0, cause = PARTS + 1; LONGLONG longest = 0;
    text[0] = 0;
    for (LONG i = std::max(0L, end - kFrames + 2); i < end; i++) {
        const Frame f = g_frames[i % kFrames];
        if (f.end < from || f.start > to) continue;
        if (n < size - 120) {
            n += snprintf(text + n, size - n, " [%.1f a %.1f", (f.start - from) * ms, (f.end - from) * ms);
            for (int k = 0; k < PARTS; k++) if (f.parts[k] * ms > 0.05) n += snprintf(text + n, size - n, " %s %.1f", kNames[k], f.parts[k] * ms);
            n += snprintf(text + n, size - n, "]");
        }
        const LONGLONG over = f.end - f.start - interval;
        if (over <= 0 || f.end - f.start <= longest) continue;
        longest = f.end - f.start;
        const int most = (int)(std::max_element(f.parts, f.parts + PARTS) - f.parts);
        LONGLONG parts = 0;
        for (LONGLONG p : f.parts) parts += p;
        cause = parts * 2 >= over ? most : PARTS;
    }
    g_causes[cause]++;
}

void PartsReport() {
    LONG all = 0;
    for (LONG c : g_causes) all += c;
    LogLine("engasgos pequenos desde o inicio: %ld (carga %ld, limpeza %ld, descarte %ld, areas %ld, resto do jogo %ld, desenho %ld)", all,
            g_causes[PART_LOAD], g_causes[PART_CLEAN], g_causes[PART_PURGE], g_causes[PART_AREA], g_causes[PARTS], g_causes[PARTS + 1]);
}
