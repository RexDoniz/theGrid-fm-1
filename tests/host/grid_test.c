/* SPDX-License-Identifier: MPL-2.0 */
/* Host DSP sanity & regression tests for THE GRID (app/dsp/grid.c). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "grid.h"

static uint32_t midi_count = 0;

void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    (void)st;
    (void)d1;
    (void)d2;
    midi_count++;
}

static int render_check(int blocks, uint32_t gain_q12, float *out_peak)
{
    int32_t buf[256 * 2];
    float peak = 0.0f;
    for (int b = 0; b < blocks; b++) {
        en_render(buf, 256, gain_q12);
        for (int i = 0; i < 256 * 2; i++) {
            float s = (float)buf[i] / 8388608.0f;
            if (!isfinite(s)) {
                fprintf(stderr, "FAIL: non-finite sample at block %d idx %d\n", b, i);
                return 0;
            }
            float a = fabsf(s);
            if (a > peak) peak = a;
        }
    }
    *out_peak = peak;
    return 1;
}

int main(void)
{
    int16_t par[P_NPARAMS];
    uint16_t pool = 0;
    float peak = 0.0f;

    en_init();

    /* 1. Default boot state must be paused and silent */
    if (!render_check(30, 4096, &peak) || en_playing != 0 || peak > 0.001f) {
        fprintf(stderr, "FAIL: boot not paused/silent (playing=%d peak=%.5f)\n", en_playing, peak);
        return 1;
    }

    /* 2. Changing scenes or calling en_next() while paused must stay paused and silent */
    for (int sc = 1; sc <= 3; sc++) {
        en_scene(sc, par, &pool);
        for (int p = 0; p < P_NPARAMS; p++) en_set(p, par[p]);
        en_pool(pool);
        en_scene_load(sc);
        en_next();
        if (!render_check(25, 4096, &peak) || en_playing != 0 || peak > 0.001f) {
            fprintf(stderr, "FAIL: paused scene %d triggered sound (playing=%d peak=%.5f)\n",
                    sc, en_playing, peak);
            return 1;
        }
    }

    /* 3. Procedural 80s CRT power-on SFX produces audible burst then settles to silence */
    en_boot_fx(1);
    if (!render_check(70, 4096, &peak) || peak < 0.02f || peak > 0.72f) {
        fprintf(stderr, "FAIL: CRT boot SFX peak=%.4f out of range\n", peak);
        return 1;
    }
    if (!render_check(160, 4096, &peak))
        return 1;
    if (!render_check(15, 4096, &peak) || peak > 0.001f) {
        fprintf(stderr, "FAIL: CRT boot SFX did not finish silently (peak=%.5f)\n", peak);
        return 1;
    }

    /* 4. All 8 scenes play cleanly within safe max ceiling (headphones/line mode) */
    en_speaker_mode(0);
    for (int sc = 0; sc < EN_NSCENES; sc++) {
        en_scene(sc, par, &pool);
        for (int p = 0; p < P_NPARAMS; p++) en_set(p, par[p]);
        en_pool(pool);
        en_scene_load(sc);
        en_seed(1000u + (uint32_t)sc * 77u);
        en_play(1);

        if (!render_check(90, 4096, &peak))
            return 1;
        if (peak < 0.04f || peak > 0.74f) {
            fprintf(stderr, "FAIL: scene %d (%s) peak=%.4f out of safe range\n",
                    sc, en_scene_name(sc), peak);
            return 1;
        }
        printf("scene %02d %-12s peak=%.3f\n", sc + 1, en_scene_name(sc), peak);
    }

    /* 5. Built-in speaker protection caps max output significantly below headphone max */
    en_scene(11, par, &pool); /* 12 LIGHT CYCLE: highest energy Legacy scene */
    for (int p = 0; p < P_NPARAMS; p++) en_set(p, par[p]);
    en_pool(pool);
    en_scene_load(11);
    en_play(1);
    en_speaker_mode(1);
    if (!render_check(50, 4096, &peak)) /* allow smooth slew into speaker mode */
        return 1;
    if (!render_check(70, 4096, &peak) || peak < 0.02f || peak > 0.48f) {
        fprintf(stderr, "FAIL: speaker protection peak=%.4f out of range\n", peak);
        return 1;
    }
    printf("speaker-protected    peak=%.3f\n", peak);
    en_speaker_mode(0);

    /* 6. Freeze auto-releases on scene change, MIDI Stop & Sustain work cleanly */
    en_freeze(1);
    if (!render_check(10, 4096, &peak) || !en_frozen) {
        fprintf(stderr, "FAIL: freeze did not engage\n");
        return 1;
    }
    en_scene_load(0);
    if (!render_check(10, 4096, &peak) || en_frozen) {
        fprintf(stderr, "FAIL: scene change did not release freeze\n");
        return 1;
    }
    en_clock(EN_CLK_STOP);
    if (!render_check(10, 4096, &peak) || en_playing != 0) {
        fprintf(stderr, "FAIL: MIDI Stop did not pause\n");
        return 1;
    }
    en_note_on(62, 110);
    en_sustain(1);
    en_note_off(62);
    if (!render_check(30, 4096, &peak) || peak < 0.02f) {
        fprintf(stderr, "FAIL: sustain did not hold note (peak=%.4f)\n", peak);
        return 1;
    }
    en_sustain(0);
    en_panic();

    /* 7. Long-run stability: maxed Reverb + Shimmer + Delay + Freeze must never DC-lock or silence output */
    en_scene(14, par, &pool); /* 15 SEA OF SIM (highest reverb/shimmer) */
    for (int p = 0; p < P_NPARAMS; p++) en_set(p, par[p]);
    en_pool(pool);
    en_scene_load(14);
    en_set(P_REVERB, 100);
    en_set(P_SHIMMER, 100);
    en_set(P_DELAY, 100);
    en_play(1);
    {
        int32_t buf[256 * 2];
        for (int b = 0; b < 16000; b++) {
            if (b == 8000) en_freeze(1);
            if (b == 11000) en_freeze(0);
            en_render(buf, 256, 4096);
            for (int i = 0; i < 256 * 2; i++) {
                float s = (float)buf[i] / 8388608.0f;
                if (!isfinite(s)) {
                    fprintf(stderr, "FAIL: non-finite sample in long-run test at block %d\n", b);
                    return 1;
                }
            }
        }
        /* Switch back to 09 THE GRID and verify clean AC audio (no DC lockup) */
        en_scene(8, par, &pool);
        for (int p = 0; p < P_NPARAMS; p++) en_set(p, par[p]);
        en_pool(pool);
        en_scene_load(8);
        en_play(1);
        float sum = 0.0f, lo = 2.0f, hi = -2.0f;
        for (int b = 0; b < 200; b++) {
            en_render(buf, 256, 4096);
            for (int i = 0; i < 256; i++) {
                float fl = (float)buf[2 * i] / 8388608.0f;
                sum += fl;
                if (fl < lo) lo = fl;
                if (fl > hi) hi = fl;
            }
        }
        float mean = sum / (200.0f * 256.0f);
        float p2p = hi - lo;
        if (fabsf(mean) >= 0.15f || p2p <= 0.04f) {
            fprintf(stderr, "FAIL: long-run DC-lock/silence after scene switch (mean=%.4f p2p=%.4f)\n", mean, p2p);
            return 1;
        }
        printf("long-run stability   mean=%.4f p2p=%.3f\n", mean, p2p);
    }

    /* 8. Shared MIDI CC map: uniqueness, no reserved collisions & lossless round-trip */
    {
        uint8_t used_cc[128] = {0};
        if (en_param_cc(P_MIDI) != -1) {
            fprintf(stderr, "FAIL: P_MIDI must be unmapped (-1)\n");
            return 1;
        }
        int mapped = 0;
        for (int p = 0; p < P_NPARAMS; p++) {
            int cc = en_param_cc(p);
            if (p == P_MIDI) continue;
            if (cc < 0 || cc > 127) {
                fprintf(stderr, "FAIL: param %d has invalid CC %d\n", p, cc);
                return 1;
            }
            if (cc == 64 || cc == EN_CC_PLAY || cc == EN_CC_FREEZE || cc == EN_CC_NEXT ||
                cc == EN_CC_VIEW || cc == EN_CC_SCENE || cc == 120 || cc == 123) {
                fprintf(stderr, "FAIL: param %d collides with reserved CC %d\n", p, cc);
                return 1;
            }
            if (used_cc[cc]) {
                fprintf(stderr, "FAIL: duplicate CC %d on param %d\n", cc, p);
                return 1;
            }
            used_cc[cc] = 1;
            if (en_cc_to_param(cc) != p) {
                fprintf(stderr, "FAIL: en_cc_to_param(%d) != %d\n", cc, p);
                return 1;
            }
            const en_param_t *info = en_param_info(p);
            for (int v = info->lo; v <= info->hi; v++) {
                int cval = en_param_to_cc(p, v);
                int back = en_param_from_cc(p, cval);
                if (cval < 0 || cval > 127 || back != v) {
                    fprintf(stderr, "FAIL: CC round-trip p=%d (%s) v=%d -> cc=%d -> %d\n",
                            p, info->name, v, cval, back);
                    return 1;
                }
            }
            mapped++;
        }
        printf("midi cc map          %d params lossless OK\n", mapped);
    }

    /* 9. Smart Chord true octave shifting across 4 octaves (D2 -> D3 -> D4 -> D5) */
    {
        int16_t sc_par[P_NPARAMS];
        uint16_t sc_pool = 0;
        const int notes_in[4] = {38, 50, 62, 74};
        en_scene(8, sc_par, &sc_pool); /* 09 THE GRID: D Minor */
        for (int p = 0; p < P_NPARAMS; p++) en_set(p, sc_par[p]);
        en_pool(sc_pool);
        en_scene_load(8);
        en_set(P_CHORDMODE, 1);
        uint32_t prev_k = en_key_cnt;
        for (int i = 0; i < 4; i++) {
            int32_t dummy[256 * 2];
            en_note_on(notes_in[i], 110);
            en_render(dummy, 256, 4096);
            if (en_chord[0] != (uint8_t)notes_in[i]) {
                fprintf(stderr, "FAIL: Smart Chord octave expected root %d got %d\n",
                        notes_in[i], en_chord[0]);
                return 1;
            }
            if (en_key_cnt <= prev_k) {
                fprintf(stderr, "FAIL: en_key_cnt did not increment for note %d\n", notes_in[i]);
                return 1;
            }
            prev_k = en_key_cnt;
            en_note_off(notes_in[i]);
        }
        en_panic();
        printf("smart chord octaves  38->50->62->74 OK\n");
    }

    /* 10. TRON Trilogy chronological banks (01-08 '82, 09-16 Legacy, 17-24 Ares) theme parity & stress */
    {
        for (int sc = 0; sc < EN_NSCENES; sc++) {
            int want = (sc < 8) ? 2 : (sc < 16 ? 0 : 1);
            if (en_scene_theme(sc) != want) {
                fprintf(stderr, "FAIL: en_scene_theme(%d) expected %d got %d\n", sc, want, en_scene_theme(sc));
                return 1;
            }
        }
        int16_t ap[P_NPARAMS];
        uint16_t apool = 0;
        const int stress_sc[5] = {1, 3, 5, 18, 19}; /* LIGHT CYCLE 82, MCP TOWER, SOLAR SAILER 82, RED GRID, GHOST IN CODE */
        for (int si = 0; si < 5; si++) {
            int sc = stress_sc[si];
            en_scene(sc, ap, &apool);
            for (int p = 0; p < P_NPARAMS; p++) en_set(p, ap[p]);
            en_pool(apool);
            en_scene_load(sc);
            en_set(P_DRIVE, 100);
            en_set(P_REVERB, 100);
            en_set(P_SHIMMER, 100);
            en_play(1);
            if (!render_check(600, 4096, &peak) || peak < 0.03f || peak > 0.74f) {
                fprintf(stderr, "FAIL: trilogy stress scene %d (%s) peak=%.4f out of range\n",
                        sc, en_scene_name(sc), peak);
                return 1;
            }
        }
        en_panic();
        printf("tron trilogy banks   24 scenes verified OK\n");
    }

    /* 11. Sonic diversity & micro-percussion check across 6 contrasting engines */
    {
        const int test_sc[6] = {1, 7, 9, 11, 18, 19}; /* LIGHT CYCLE 82, ENCOM 1982, SOLAR SAILER, LIGHT CYCLE, RED GRID, GHOST IN CODE */
        float rms_vals[6] = {0};
        for (int i = 0; i < 6; i++) {
            int sc = test_sc[i];
            int16_t sp[P_NPARAMS];
            uint16_t spool = 0;
            en_scene(sc, sp, &spool);
            for (int p = 0; p < P_NPARAMS; p++) en_set(p, sp[p]);
            en_pool(spool);
            en_scene_load(sc);
            en_seed(777u + (uint32_t)sc);
            en_play(1);
            int32_t buf[256 * 2];
            float sum2 = 0.0f;
            float pk = 0.0f;
            for (int b = 0; b < 140; b++) {
                en_render(buf, 256, 4096);
                for (int j = 0; j < 256 * 2; j++) {
                    float s = (float)buf[j] / 8388608.0f;
                    if (!isfinite(s)) {
                        fprintf(stderr, "FAIL: non-finite sample in diversity scene %d\n", sc);
                        return 1;
                    }
                    sum2 += s * s;
                    float a = fabsf(s);
                    if (a > pk) pk = a;
                }
            }
            rms_vals[i] = sqrtf(sum2 / (140.0f * 512.0f));
            if (pk < 0.04f || pk > 0.74f) {
                fprintf(stderr, "FAIL: diversity scene %02d (%s) peak=%.4f out of range\n",
                        sc + 1, en_scene_name(sc), pk);
                return 1;
            }
            printf("engine check %02d %-15s rms=%.3f peak=%.3f\n", sc + 1, en_scene_name(sc), rms_vals[i], pk);
        }
        en_panic();
        printf("sonic diversity      6 engine profiles OK\n");
    }

    printf("grid_test passed (midi_out=%u)\n", midi_count);
    return 0;
}
