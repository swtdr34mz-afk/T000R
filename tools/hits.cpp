/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (T000R!) */
/* One hit of one channel, as a WAV (16-bit mono, 44.1 kHz - the reference recordings' format), to measure the
 * circuits against recordings of the real machines (tools/voicecheck.py).
 *   ToorHits out.wav track mix|model tune decay c1 c2 c3 [velocity] [seconds] [seed]
 * track: bd sd lt ht rs hc ch oh cc rc; mix: 0 = 808 .. 1 = 909 (a single channel: its MODEL, 0 or 1); knobs 0..1 */
#include "Engine.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace tr;

static void put16(FILE *f, uint16_t v) { std::fwrite(&v, 2, 1, f); }
static void put32(FILE *f, uint32_t v) { std::fwrite(&v, 4, 1, f); }

int main(int argc, char **argv)
{
    if (argc < 9) {
        std::fprintf(stderr, "usage: ToorHits out.wav track mix tune decay c1 c2 c3 [vel] [sec] [seed]\n");
        return 1;
    }
    int track = -1;
    for (int t = 0; t < NTR; ++t)
        if (std::strcmp(argv[2], TR_ID[t]) == 0)
            track = t;
    if (track < 0)
        return 2;
    const float sr = 44100.0f;
    float p[NTP] = {};
    p[TP_MIX] = p[TP_MODEL] = (float)std::atof(argv[3]);
    p[TP_TUNE] = (float)std::atof(argv[4]);
    p[TP_DECAY] = (float)std::atof(argv[5]);
    p[TP_CTRL1] = (float)std::atof(argv[6]);
    p[TP_CTRL2] = (float)std::atof(argv[7]);
    p[TP_CTRL3] = (float)std::atof(argv[8]);
    const float vel = argc > 9 ? (float)std::atof(argv[9]) : 1.0f;
    const float sec = argc > 10 ? (float)std::atof(argv[10]) : 2.0f;
    Voice v;
    v.track = track;
    v.sr = sr;
    v.rng = 0x2468aceu + (argc > 11 ? (uint32_t)std::atoi(argv[11]) * 7919u : 0u);
    v.prepare(sr, argc > 11 ? (uint32_t)std::atoi(argv[11]) : 0u);
    /* (the circuit has been switched on for a while: let it settle, then hit it) */
    for (int i = 0; i < (int)(sr * 0.25f); ++i)
        v.process(p);
    v.trigger(vel, 0.0f);
    const int n = (int)(sr * sec);
    std::vector<int16_t> s((size_t)n);
    for (int i = 0; i < n; ++i) {
        float x = v.process(p) * 0.5f;
        x = x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
        s[(size_t)i] = (int16_t)(x * 32767.0f);
    }
    FILE *f = std::fopen(argv[1], "wb");
    std::fwrite("RIFF", 1, 4, f);
    put32(f, 36 + (uint32_t)n * 2);
    std::fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, 1);
    put16(f, 1);
    put32(f, 44100);
    put32(f, 88200);
    put16(f, 2);
    put16(f, 16);
    std::fwrite("data", 1, 4, f);
    put32(f, (uint32_t)n * 2);
    std::fwrite(s.data(), 2, (size_t)n, f);
    std::fclose(f);
    return 0;
}
