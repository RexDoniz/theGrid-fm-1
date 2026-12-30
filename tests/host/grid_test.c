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
    en_scene(3, par, &pool); /* 04 LIGHT CYCLE: highest energy scene */
    for (int p = 0; p < P_NPARAMS; p++) en_set(p, par[p]);
    en_pool(pool);
    en_scene_load(3);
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

    printf("grid_test passed (midi_out=%u)\n", midi_count);
    return 0;
}
