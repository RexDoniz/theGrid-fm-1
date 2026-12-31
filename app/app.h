/* SPDX-License-Identifier: MPL-2.0 */
/* THE GRID (TRON: Legacy Synth) app contract with fm1-base. */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "grid.h"

#define APP_NAME "THE GRID"
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#ifdef APP_VERSION
#define EN_VERSION APP_VERSION
#else
#define EN_VERSION "0.8.0"
#endif

/* Safe flash store map (identical safe sectors to fm1-amb) */
enum { OBJ_PROJ, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}
#define PROJ_MAGIC 0x44495247u           /* "GRID" */
#define PROJ_FORMAT 5u
#define NSCENES EN_NSCENES

typedef struct {
    int16_t par[P_NPARAMS];
    uint16_t pool;
} slot_t;

typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];
    uint16_t pool;
    uint8_t leds;                        /* 0 off, 1 Tron full, 2 keys only */
    uint8_t scene;                       /* 0..23 active scene */
    uint8_t rsv0[2];
    slot_t slot[NSCENES];
    uint8_t rsv[16];
} project_t;

extern project_t proj;

void project_defaults(void);
int project_load(void);
int project_save(void);
void project_apply(void);
const char *scene_name(int i);
void project_scene(int i);
void project_scene_reset(void);

void ui_init(void);
void ui_frame(void);
void ui_input_only(void);
int ui_dirty(void);
void ui_say(const char *a, const char *b);

/* fm1-base platform callbacks */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t gain_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* Host simulator hooks (app/host.c) */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_HOST_CMD
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
#define APP_HOST_SPEAKDUMP
void app_speak_dump(void);
#define APP_HOST_REBOOT
void app_host_reboot(void);
