/* SPDX-License-Identifier: MPL-2.0 */
/* Host DSP smoke & sanity tests for THE GRID (app/dsp/grid.c). */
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

static int render_check(int blocks, float *out_peak)
{
    int32_t buf[256 * 2];
    float peak = 0.0f;
    for (int b = 0; b < blocks; b++) {
        en_render(buf, 256, 4096);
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

    en_init();

    for (int sc = 0; sc < EN_NSCENES; sc++) {
        en_scene(sc, par, &pool);
        for (int p = 0; p < P_NPARAMS; p++)
            en_set(p, par[p]);
        en_pool(pool);
        en_scene_load(sc);
        en_seed(1000u + (uint32_t)sc * 77u);
        en_play(1);

        float peak = 0.0f;
        if (!render_check(90, &peak))
            return 1;
        if (peak < 0.01f || peak > 1.05f) {
            fprintf(stderr, "FAIL: scene %d (%s) peak=%.4f out of range\n",
                    sc, en_scene_name(sc), peak);
            return 1;
        }
        printf("scene %02d %-12s peak=%.3f\n", sc + 1, en_scene_name(sc), peak);
    }

    /* Check interactive keyboard note + next chord + freeze */
    en_note_on(62, 110);
    en_next();
    en_freeze(1);
    float fpeak = 0.0f;
    if (!render_check(40, &fpeak) || !en_frozen || fpeak < 0.01f) {
        fprintf(stderr, "FAIL: freeze/note check failed (frozen=%d peak=%.4f)\n",
                en_frozen, fpeak);
        return 1;
    }
    en_note_off(62);
    en_freeze(0);
    en_play(0);

    printf("grid_test passed (midi_out=%u)\n", midi_count);
    return 0;
}
