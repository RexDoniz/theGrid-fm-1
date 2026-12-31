/* SPDX-License-Identifier: MPL-2.0 */
/* THE GRID project storage (24 scenes across 3 banks + global Tune/MIDI/Octave/LEDs). */
_Static_assert(sizeof(project_t) <= PLAT_STORE_MAX, "project_t exceeds PLAT_STORE_MAX");
project_t proj;

const char *scene_name(int i) { return en_scene_name(i); }

static int global_par(int p) { return p == P_TUNE || p == P_MIDI || p == P_OCT; }

static void recipe(int i, slot_t *s) { en_scene(i, s->par, &s->pool); }

static void take(const slot_t *s)
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        if (!global_par(p))
            proj.par[p] = s->par[p];
    proj.pool = s->pool;
}

static void keep(void)
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        proj.slot[proj.scene].par[p] = proj.par[p];
    proj.slot[proj.scene].pool = proj.pool;
}

void project_defaults(void)
{
    int i;
    memset(&proj, 0, sizeof proj);
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    for (i = 0; i < NSCENES; i++)
        recipe(i, &proj.slot[i]);
    for (i = 0; i < P_NPARAMS; i++)
        proj.par[i] = en_param_info(i)->def;
    take(&proj.slot[0]);
    proj.leds = 1;
    proj.scene = 0;
}

static int pool_ok(uint32_t p)
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return (p & 1u) && !(p >> 12) && n >= 3;
}

static int pars_ok(const int16_t *par)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++) {
        const en_param_t *p = en_param_info(i);
        if (par[i] < p->lo || par[i] > p->hi)
            return 0;
    }
    return 1;
}

static int project_valid(void)
{
    int i;
    if (proj.magic != PROJ_MAGIC || proj.format != PROJ_FORMAT || proj.scene >= NSCENES)
        return 0;
    if (!pool_ok(proj.pool) || !pars_ok(proj.par))
        return 0;
    for (i = 0; i < NSCENES; i++)
        if (!pool_ok(proj.slot[i].pool) || !pars_ok(proj.slot[i].par))
            return 0;
    return 1;
}

/* Legacy v1 (8), v2 (16), & v3 (24, LEGACY/ARES/'82) flash layouts -> v4 chronological ('82/LEGACY/ARES). */
typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];
    uint16_t pool;
    uint8_t leds;
    uint8_t scene;
    uint8_t rsv0[2];
    slot_t slot[8];
    uint8_t rsv[16];
} project_v1_t;

typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];
    uint16_t pool;
    uint8_t leds;
    uint8_t scene;
    uint8_t rsv0[2];
    slot_t slot[16];
    uint8_t rsv[16];
} project_v2_t;

typedef struct {
    uint32_t magic, format;
    int16_t par[P_NPARAMS];
    uint16_t pool;
    uint8_t leds;
    uint8_t scene;
    uint8_t rsv0[2];
    slot_t slot[24];
    uint8_t rsv[16];
} project_v3_t;

static int project_v1_valid(const project_v1_t *v1)
{
    int i;
    if (v1->magic != PROJ_MAGIC || v1->format != 1u || v1->scene >= 8)
        return 0;
    if (!pool_ok(v1->pool) || !pars_ok(v1->par))
        return 0;
    for (i = 0; i < 8; i++)
        if (!pool_ok(v1->slot[i].pool) || !pars_ok(v1->slot[i].par))
            return 0;
    return 1;
}

static int project_v2_valid(const project_v2_t *v2)
{
    int i;
    if (v2->magic != PROJ_MAGIC || v2->format != 2u || v2->scene >= 16)
        return 0;
    if (!pool_ok(v2->pool) || !pars_ok(v2->par))
        return 0;
    for (i = 0; i < 16; i++)
        if (!pool_ok(v2->slot[i].pool) || !pars_ok(v2->slot[i].par))
            return 0;
    return 1;
}

static int project_v3_valid(const project_v3_t *v3)
{
    int i;
    if (v3->magic != PROJ_MAGIC || v3->format != 3u || v3->scene >= 24)
        return 0;
    if (!pool_ok(v3->pool) || !pars_ok(v3->par))
        return 0;
    for (i = 0; i < 24; i++)
        if (!pool_ok(v3->slot[i].pool) || !pars_ok(v3->slot[i].par))
            return 0;
    return 1;
}

/* On v1/v2/v3/v4 -> v5: load brand-new v0.8.0 scene recipes while keeping global user settings. */
int project_load(void)
{
    static project_t buf;
    int n;
    memset(&buf, 0, sizeof buf);
    n = plat_store_load(OBJ_PROJ, &buf, sizeof buf);
    proj = buf;
    if (n >= 8 && project_valid())
        return 0;
    if (n >= (int)sizeof(project_t) && buf.magic == PROJ_MAGIC && buf.format == 4u && buf.scene < 24 && pars_ok(buf.par)) {
        int16_t tune = buf.par[P_TUNE], midi = buf.par[P_MIDI], oct = buf.par[P_OCT];
        uint8_t leds = buf.leds, sc = buf.scene;
        project_defaults();
        proj.scene = sc;
        proj.leds = leds;
        take(&proj.slot[proj.scene]);
        proj.par[P_TUNE] = tune; proj.par[P_MIDI] = midi; proj.par[P_OCT] = oct;
        return 0;
    }
    if (n >= (int)sizeof(project_v3_t)) {
        project_v3_t v3;
        memcpy(&v3, &buf, sizeof v3);
        if (project_v3_valid(&v3)) {
            project_defaults();
            proj.leds = v3.leds;
            proj.scene = (uint8_t)(v3.scene >= 16 ? v3.scene - 16 : v3.scene + 8);
            take(&proj.slot[proj.scene]);
            proj.par[P_TUNE] = v3.par[P_TUNE];
            proj.par[P_MIDI] = v3.par[P_MIDI];
            proj.par[P_OCT]  = v3.par[P_OCT];
            return 0;
        }
    }
    if (n >= (int)sizeof(project_v2_t)) {
        project_v2_t v2;
        memcpy(&v2, &buf, sizeof v2);
        if (project_v2_valid(&v2)) {
            project_defaults();
            proj.leds = v2.leds;
            proj.scene = (uint8_t)(v2.scene + 8);
            take(&proj.slot[proj.scene]);
            proj.par[P_TUNE] = v2.par[P_TUNE];
            proj.par[P_MIDI] = v2.par[P_MIDI];
            proj.par[P_OCT]  = v2.par[P_OCT];
            return 0;
        }
    }
    if (n >= (int)sizeof(project_v1_t)) {
        project_v1_t v1;
        memcpy(&v1, &buf, sizeof v1);
        if (project_v1_valid(&v1)) {
            project_defaults();
            proj.leds = v1.leds;
            proj.scene = (uint8_t)(v1.scene + 8);
            take(&proj.slot[proj.scene]);
            proj.par[P_TUNE] = v1.par[P_TUNE];
            proj.par[P_MIDI] = v1.par[P_MIDI];
            proj.par[P_OCT]  = v1.par[P_OCT];
            return 0;
        }
    }
    project_defaults();
    return -1;
}

int project_save(void)
{
    keep();
    return plat_store_save(OBJ_PROJ, &proj, sizeof proj);
}

void project_scene(int i)
{
    keep();
    proj.scene = (uint8_t)((i % NSCENES + NSCENES) % NSCENES);
    take(&proj.slot[proj.scene]);
}

void project_scene_reset(void)
{
    slot_t s;
    recipe(proj.scene, &s);
    take(&s);
}

void project_apply(void)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++)
        en_set(i, proj.par[i]);
    en_pool(proj.pool);
    en_scene_load(proj.scene);
}
