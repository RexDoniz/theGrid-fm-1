/* SPDX-License-Identifier: MPL-2.0 */
/* Standalone CLI verification test for THE GRID plugin DSP bridge + resampler. */
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>
#include "GridEngineBridge.hpp"
#include "Resampler.hpp"

static bool checkRender(GridResampler& rs, int blocks, uint32_t blockSize, float& outPeak)
{
    std::vector<float> bufL(blockSize), bufR(blockSize);
    float peak = 0.0f;
    for (int b = 0; b < blocks; ++b) {
        rs.process(bufL.data(), bufR.data(), blockSize, 3482u); /* ~85% Master */
        for (uint32_t i = 0; i < blockSize; ++i) {
            if (!std::isfinite(bufL[i]) || !std::isfinite(bufR[i])) {
                std::fprintf(stderr, "FAIL: non-finite sample at block %d idx %u\n", b, i);
                return false;
            }
            const float a = std::max(std::fabs(bufL[i]), std::fabs(bufR[i]));
            if (a > peak) peak = a;
        }
    }
    outPeak = peak;
    return true;
}

int main()
{
    const int kRates[] = { 44100, 48000, 88200, 96000 };
    int ownerTag = 1;
    if (!GridBridge::tryAcquire(&ownerTag)) {
        std::fprintf(stderr, "FAIL: could not acquire DSP engine\n");
        return 1;
    }

    /* 1. Parameter metadata check */
    for (int p = 0; p < P_NPARAMS; ++p) {
        const en_param_t* info = en_param_info(p);
        if (!info || !info->name || info->lo > info->hi || info->def < info->lo || info->def > info->hi) {
            std::fprintf(stderr, "FAIL: invalid param metadata for index %d\n", p);
            return 1;
        }
    }
    std::printf("ok  params metadata (%d P_* params)\n", P_NPARAMS);

    /* 2. All 8 scenes across 44.1 / 48 / 88.2 / 96 kHz */
    en_init();
    en_speaker_mode(0);
    GridResampler rs;

    for (int sr : kRates) {
        rs.reset(static_cast<double>(sr));
        for (int sc = 0; sc < EN_NSCENES; ++sc) {
            int16_t par[P_NPARAMS];
            uint16_t pool = 0;
            en_scene(sc, par, &pool);
            for (int p = 0; p < P_NPARAMS; ++p) en_set(p, par[p]);
            en_pool(pool);
            en_scene_load(sc);
            en_play(1);

            float peak = 0.0f;
            const int blocks = (sr > 60000) ? 140 : 90;
            if (!checkRender(rs, blocks, 256u, peak) || peak < 0.03f || peak > 0.95f) {
                std::fprintf(stderr, "FAIL: sr=%d scene=%d (%s) peak=%.4f\n",
                             sr, sc, en_scene_name(sc), peak);
                return 1;
            }
        }
        std::printf("ok  sample rate %5d Hz (all %d scenes, passthrough=%d)\n",
                    sr, EN_NSCENES, rs.isPassthrough() ? 1 : 0);
    }

    /* 3. MIDI Note On/Off (POLY & CHORD), Freeze, Next Chord, Panic & MIDI Out drain */
    rs.reset(48000.0);
    en_play(0);
    en_set(P_CHORDMODE, 0);
    en_note_on(60, 110);
    float peak = 0.0f;
    if (!checkRender(rs, 40, 256u, peak) || peak < 0.02f) {
        std::fprintf(stderr, "FAIL: POLY note_on peak=%.4f\n", peak);
        return 1;
    }
    en_note_off(60);

    en_set(P_CHORDMODE, 1);
    en_note_on(62, 110);
    if (!checkRender(rs, 40, 256u, peak) || peak < 0.02f) {
        std::fprintf(stderr, "FAIL: CHORD note_on peak=%.4f\n", peak);
        return 1;
    }
    en_freeze(1);
    en_next();
    if (!checkRender(rs, 20, 256u, peak) || !en_frozen) {
        std::fprintf(stderr, "FAIL: freeze did not engage\n");
        return 1;
    }
    en_note_off(62);
    en_panic();
    if (!checkRender(rs, 10, 256u, peak) || en_frozen || en_playing) {
        std::fprintf(stderr, "FAIL: panic did not clear state\n");
        return 1;
    }

    /* 4. Long-run stability at 48 kHz: maxed Reverb + Shimmer + Delay + Freeze + scene switch */
    {
        rs.reset(48000.0);
        int16_t par[P_NPARAMS];
        uint16_t pool = 0;
        en_scene(14, par, &pool); /* 15 SEA OF SIM */
        for (int p = 0; p < P_NPARAMS; ++p) en_set(p, par[p]);
        en_pool(pool);
        en_scene_load(14);
        en_set(P_REVERB, 100);
        en_set(P_SHIMMER, 100);
        en_set(P_DELAY, 100);
        en_play(1);
        std::vector<float> bufL(256), bufR(256);
        for (int b = 0; b < 8000; ++b) {
            if (b == 4000) en_freeze(1);
            if (b == 5500) en_freeze(0);
            rs.process(bufL.data(), bufR.data(), 256u, 3482u);
            for (int i = 0; i < 256; ++i) {
                if (!std::isfinite(bufL[i]) || !std::isfinite(bufR[i])) {
                    std::fprintf(stderr, "FAIL: non-finite sample in long-run 48kHz test at block %d\n", b);
                    return 1;
                }
            }
        }
        en_scene(8, par, &pool); /* 09 THE GRID */
        for (int p = 0; p < P_NPARAMS; ++p) en_set(p, par[p]);
        en_pool(pool);
        en_scene_load(8);
        en_play(1);
        float sum = 0.0f, lo = 2.0f, hi = -2.0f;
        for (int b = 0; b < 200; ++b) {
            rs.process(bufL.data(), bufR.data(), 256u, 3482u);
            for (int i = 0; i < 256; ++i) {
                sum += bufL[i];
                if (bufL[i] < lo) lo = bufL[i];
                if (bufL[i] > hi) hi = bufL[i];
            }
        }
        const float mean = sum / (200.0f * 256.0f);
        const float p2p  = hi - lo;
        if (std::fabs(mean) >= 0.15f || p2p <= 0.04f) {
            std::fprintf(stderr, "FAIL: long-run 48kHz DC-lock/silence (mean=%.4f p2p=%.4f)\n", mean, p2p);
            return 1;
        }
        std::printf("ok  long-run 48 kHz stability (mean=%.4f p2p=%.3f)\n", mean, p2p);
    }

    /* 5. Shared MIDI CC map verification */
    {
        int mapped = 0;
        for (int p = 0; p < P_NPARAMS; ++p) {
            const int cc = en_param_cc(p);
            if (p == P_MIDI) {
                if (cc != -1) {
                    std::fprintf(stderr, "FAIL: P_MIDI must be -1\n");
                    return 1;
                }
                continue;
            }
            if (cc < 0 || cc > 127 || en_cc_to_param(cc) != p) {
                std::fprintf(stderr, "FAIL: invalid CC mapping for param %d (cc=%d)\n", p, cc);
                return 1;
            }
            const en_param_t* info = en_param_info(p);
            for (int v = info->lo; v <= info->hi; ++v) {
                const int cval = en_param_to_cc(p, v);
                if (en_param_from_cc(p, cval) != v) {
                    std::fprintf(stderr, "FAIL: CC round-trip p=%d v=%d cval=%d\n", p, v, cval);
                    return 1;
                }
            }
            ++mapped;
        }
        std::printf("ok  MIDI CC map (%d params lossless)\n", mapped);
    }

    /* 6. Smart Chord true octave shifting (D2 -> D3 -> D4 -> D5) */
    {
        int16_t scPar[P_NPARAMS];
        uint16_t scPool = 0;
        const int notesIn[4] = { 38, 50, 62, 74 };
        en_scene(0, scPar, &scPool);
        for (int p = 0; p < P_NPARAMS; ++p) en_set(p, scPar[p]);
        en_pool(scPool);
        en_scene_load(0);
        en_set(P_CHORDMODE, 1);
        for (int n : notesIn) {
            float l[256], r[256];
            en_note_on(n, 110);
            rs.process(l, r, 256u, 3482u);
            if (en_chord[0] != static_cast<uint8_t>(n)) {
                std::fprintf(stderr, "FAIL: Smart Chord octave expected %d got %d\n", n, en_chord[0]);
                return 1;
            }
            en_note_off(n);
        }
        en_panic();
        std::printf("ok  Smart Chord true octaves (38->50->62->74)\n");
    }

    /* 7. Three-era TRON trilogy chronological bank verification (01-08 '82, 09-16 Legacy, 17-24 Ares) */
    for (int sc = 0; sc < EN_NSCENES; ++sc) {
        const int want = (sc < 8) ? 2 : (sc < 16 ? 0 : 1);
        if (en_scene_theme(sc) != want) {
            std::fprintf(stderr, "FAIL: en_scene_theme(%d) expected %d got %d\n", sc, want, en_scene_theme(sc));
            return 1;
        }
    }
    std::printf("ok  3 scene banks (%d scenes: TRON '82 01-08, Legacy 09-16, Ares 17-24)\n", EN_NSCENES);

    GridBridge::MidiPacket pkt;
    while (GridBridge::popMidiOut(pkt)) {}
    GridBridge::release(&ownerTag);

    std::printf("ok  MIDI/POLY/CHORD/FREEZE/NEXT/PANIC checks passed\n");
    return 0;
}
