/* SPDX-License-Identifier: MPL-2.0 */
#pragma once

#define DISTRHO_PLUGIN_BRAND   "REX"
#define DISTRHO_PLUGIN_NAME    "THE GRID"
#define DISTRHO_PLUGIN_URI     "https://rexdoniz.github.io/theGrid-fm-1/"
#define DISTRHO_PLUGIN_CLAP_ID "com.rexdoniz.thegrid"

#define DISTRHO_PLUGIN_BRAND_ID  REX_
#define DISTRHO_PLUGIN_UNIQUE_ID TGRD

#define DISTRHO_PLUGIN_IS_SYNTH         1
#define DISTRHO_PLUGIN_IS_RT_SAFE       1
#define DISTRHO_PLUGIN_NUM_INPUTS       0
#define DISTRHO_PLUGIN_NUM_OUTPUTS      2
#define DISTRHO_PLUGIN_HAS_UI           1
#define DISTRHO_UI_USE_NANOVG           1
#define DISTRHO_UI_USER_RESIZABLE       1
#define DISTRHO_UI_DEFAULT_WIDTH        960
#define DISTRHO_UI_DEFAULT_HEIGHT       600
#define DISTRHO_UI_FILE_BROWSER         0

#define DISTRHO_PLUGIN_WANT_MIDI_INPUT  1
#define DISTRHO_PLUGIN_WANT_MIDI_OUTPUT 1
#define DISTRHO_PLUGIN_WANT_TIMEPOS     1
#define DISTRHO_PLUGIN_WANT_STATE       1
#define DISTRHO_PLUGIN_WANT_FULL_STATE  1
#define DISTRHO_PLUGIN_WANT_PROGRAMS    1
#define DISTRHO_PLUGIN_WANT_DIRECT_ACCESS 0

/* Plugin version (keep aligned with EN_VERSION / release tags) */
#define GRID_PLUGIN_VER_MAJOR 0
#define GRID_PLUGIN_VER_MINOR 3
#define GRID_PLUGIN_VER_PATCH 0
#define GRID_PLUGIN_VER_STR   "0.3.0"

/* Plugin parameter layout: 0..P_NPARAMS-1 come dynamically from app/dsp/grid.h */
enum GridExtraParams {
    K_EXTRA_SCENE = 0,
    K_EXTRA_PLAY,
    K_EXTRA_FREEZE,
    K_EXTRA_NEXT_CHORD,
    K_EXTRA_HOST_SYNC,
    K_EXTRA_MASTER,
    K_EXTRA_COUNT
};
