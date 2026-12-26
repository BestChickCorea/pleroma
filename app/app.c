/* SPDX-License-Identifier: MPL-2.0 */
/* Pleroma: the app. Part of fm1-base's unity build, after the platform (gfx.c and announce.c are in scope).
 *   app.c       the sound on both cores, what is stored, the saver, start-up
 *   themes.inc  the colors: Base16 schemes, phthalo green first
 *   screen.inc  the map and the pages
 *   panel.inc   keys, knobs, buttons, lights */
#include "fastmath.h"
#include "pl_engine.h"

_Static_assert(APP_BLOCK == PL_BLOCK, "one block");
#define NUSER 16u
#define NSLOTS (PL_NSCENES + NUSER)

/* ------------------------------------------------------------------ sound --- */
static PLAT_POOL pl_mem_t mem;
static PLAT_POOL pl_t eng;
static volatile uint8_t two_cores, midi_ch_in;
static volatile uint32_t midi_seen;

static void cpu1_job(uint32_t arg) { (void)arg; pl_voices(&eng, 1); }

static volatile uint32_t late_at, late_n;        /* overload: when last, and how many blocks running */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)      /* the audio interrupt, core 0 */
{
    static float now;
    const float gain = (float)master_q12 * (1.0f / 4096.0f) * 8300000.0f;
    uint32_t pkt, i, done;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        const uint32_t st = (pkt >> 8) & 0xFFu, a = (pkt >> 16) & 127u, b = (pkt >> 24) & 127u, ch = midi_ch_in;
        if (st >= 0xF8u) {
            pl_midi_clock(&eng, st);
            continue;
        }
        if (st < 0x80u || st >= 0xF0u || (ch && (st & 15u) != ch - 1u))
            continue;
        if ((st & 0xF0u) == 0x90u && b)
            pl_note_hit(&eng, a, b), midi_seen++;
        else if ((st & 0xF0u) == 0x80u || (st & 0xF0u) == 0x90u)
            pl_note_off(&eng, a);
        else if ((st & 0xF0u) == 0xB0u && a == 123u)
            pl_all_off(&eng);
        else if ((st & 0xF0u) == 0xB0u && a == 120u)     /* all SOUND off: no fade */
            pl_all_cut(&eng);
        else if ((st & 0xF0u) == 0xB0u && a == 64u)
            pl_pedal(&eng, b >= 64u);
        else if ((st & 0xF0u) == 0xB0u && a == 1u)
            pl_wheel(&eng, (float)b * (1.0f / 127.0f));
        else if ((st & 0xF0u) == 0xD0u)                  /* leaning on a keyboard that sends it for all its keys */
            pl_wheel(&eng, (float)a * (1.0f / 127.0f));
        else if ((st & 0xF0u) == 0xE0u)                  /* two semitones each way, as most keyboards take it */
            pl_bend(&eng, (float)((int32_t)(b << 7 | a) - 8192) * (2.0f / 8192.0f));
        else if ((st & 0xF0u) == 0xB0u && a == 121u)
            pl_pedal(&eng, 0), pl_wheel(&eng, 0.0f), pl_bend(&eng, 0.0f);
    }
    for (done = 0; done + PL_BLOCK <= n; done += PL_BLOCK) {
        int handed;
        pl_begin(&eng);
        handed = two_cores && eng.ndeal[1] && plat_cpu2_run(cpu1_job, 0);
        pl_voices(&eng, 0);
        if (!handed || plat_cpu2_wait() != 0)
            pl_voices(&eng, 1);          /* one core, or the second was given up: here (it starts its bus from nothing) */
        pl_end(&eng);
        for (i = 0; i < PL_BLOCK; i++) {
            now += (gain - now) * 0.004f;        /* MASTER glides */
            lr[2u * (done + i)] = (int32_t)(eng.l[i] * now);
            lr[2u * (done + i) + 1u] = (int32_t)(eng.r[i] * now);
        }
    }
}
void app_panic(void) { eng.panic = 1; }
/* A block took over 90 % of its time. A note goes; if it goes on and on, everything does, so the keys, the screen and
 * the watchdog get their turn. In the interrupt: an overloaded main loop never runs. */
void app_overload(void)
{
    const uint32_t f = eng.frames;
    late_n = f - late_at <= 4u * PL_BLOCK ? late_n + 1u : 1u;
    late_at = f;
    if (late_n >= 8u)
        eng.panic = 1, late_n = 0;
    else if (late_n & 1u)
        eng.shed = 1;
}

/* ----------------------------------------------------------------- stored --- */
#define SET_MAGIC 0x53524C50u            /* "PLRS" */
typedef struct {
    uint32_t magic;
    uint8_t version, slot, theme, midi_ch;
    int8_t tune, octave;
    uint8_t large, lowmo;                /* large print; the pictures move four times a second */
    uint8_t screen;                      /* SCR_* */
    uint8_t rsv[3];
} settings_t;
_Static_assert(sizeof(settings_t) == 16u && sizeof(scene_t) == 96u, "stored sizes: a change needs a new version");
static settings_t set;
static scene_t user[NUSER];
static scene_t cur, stored;              /* the edit, and the slot as saved */

static void slot_scene(uint32_t slot, scene_t *s)
{
    if (slot < PL_NSCENES)
        pl_scene_factory(slot, s);
    else
        *s = user[(slot - PL_NSCENES) % NUSER];
}
static void user_blank(uint32_t i)
{
    pl_scene_factory(0, &user[i]);
    memset(user[i].name, 0, PL_NAME);
    memcpy(user[i].name, "EMPTY", 5);
    pl_scene_seal(&user[i]);
}
static void storage_load(void)
{
    uint32_t i;
    const int n = plat_store_load(OBJ_SCENES, user, sizeof user);
    const uint32_t old_size = n == (int)(NUSER * SCENE_V1_SIZE) ? SCENE_V1_SIZE : n == (int)(NUSER * SCENE_V2_SIZE) ? SCENE_V2_SIZE : 0u;
    for (i = NUSER; old_size && i--;) {  /* an earlier Pleroma's: brought over, in memory. The next save writes them so */
        uint8_t old[SCENE_V2_SIZE];      /* (they grow: the last one first, each by way of a copy) */
        memcpy(old, (const uint8_t *)user + i * old_size, old_size);
        if (!pl_scene_from_old(old, old_size, &user[i]))
            user_blank(i);
    }
    for (i = 0; i < NUSER; i++)          /* another firmware may have written here: each scene proves itself */
        if ((n != (int)sizeof user && !old_size) || !pl_scene_valid(&user[i]))
            user_blank(i);
        else if (user[i].np < P_N)       /* (one version, fewer parameters) */
            pl_scene_fill(&user[i]);
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC || set.version != 1u
        || set.slot >= NSLOTS || set.midi_ch > 16u || set.tune < -50 || set.tune > 50 || set.octave < -3 || set.octave > 3
        || set.large > 1u || set.lowmo > 1u || set.screen > 2u) {
        memset(&set, 0, sizeof set);
        set.magic = SET_MAGIC;
        set.version = 1;
    }
}

/* milliseconds from the stamp t to now. A stamp taken after the frame read its clock (a later plat_ms(), or `| 1u` to
 * keep it from 0) can be a little ahead of the frame's now: unsigned, now - t then comes out as weeks. Here it is 0 */
static uint32_t ms_since(uint32_t now, uint32_t t)
{
    const int32_t d = (int32_t)(now - t);
    return d > 0 ? (uint32_t)d : 0u;
}

/* ---- the saver ---- A flash write stops the whole chip for a moment: a click, and a flash of the lights. So nothing here
 * writes when it is asked to. It is marked, and written when no key is held, nothing sounds (pl_quiet) and the panel has
 * been still, with the lights put out first. What was saved already plays from memory.
 * A scene the player saves while something sounds doesn't wait for a silence that may never come: the sound is held down
 * (eng.hush), all that waits is written in that one pause, and it comes up again. Nothing else makes such a pause. */
#define SAVE_STILL 700u
#define SAVE_DARK 12u
#define SAVE_SOON 150u                   /* after the press: the finger is off SAVE */
#define SAVE_HUSH ((uint32_t)(0.06f * PL_SR))                /* held down so long, it has been heard down, and the lights are out */
static struct { uint8_t want, held, tell, loud; uint32_t dark_at, touched, retry, done, asked; } sv;     /* loud: it may hold the sound down */
static void save_ask(uint32_t obj) { sv.want |= (uint8_t)(1u << obj); }
static void save_touch(void) { sv.touched = plat_ms(); if (!eng.hush) sv.dark_at = 0; }
static int save_write(uint32_t obj, uint32_t now)
{
    if (obj == OBJ_SCENES ? plat_store_save(obj, user, sizeof user) : plat_store_save(obj, &set, sizeof set)) {
        sv.retry = (now + 5000u) | 1u;
        sv.loud = 0;                     /* (the next try waits for silence: no pause every five seconds) */
        app_say("NOT SAVED YET", "TRYING AGAIN SOON");
        return 0;
    }
    sv.retry = 0;
    sv.want &= (uint8_t)~(1u << obj);
    sv.done++;
    if (obj == OBJ_SCENES && sv.tell) {
        sv.tell = sv.loud = 0;
        app_say("SAVED", "SAFE TO SWITCH OFF");
    }
    return 1;
}
static int save_loud(uint32_t now)       /* 1: it is at it, the quiet way waits */
{
    if (eng.hush) {
        if (sv.held || ms_since(now, sv.dark_at) > 500u)     /* (a backup began, or no audio runs) */
            sv.loud = 0;
        else if (eng.hushed < SAVE_HUSH)
            return 1;
        else if (save_write(OBJ_SCENES, now) && sv.want >> OBJ_SETTINGS & 1u)
            (void)save_write(OBJ_SETTINGS, now);
        eng.hush = 0;
        sv.dark_at = 0;
        return 1;
    }
    if (!sv.loud || !(sv.want >> OBJ_SCENES & 1u) || sv.held || plat_buttons() || pl_quiet(&eng) || ms_since(now, sv.asked) < SAVE_SOON)
        return 0;
    sv.dark_at = now | 1u;
    plat_lights(0, 0, 0, 0, 0);
    eng.hush = 1;
    return 1;
}
static void save_tick(uint32_t now)
{
    if (save_loud(now))
        return;
    if (!sv.want || sv.held || plat_keys() || plat_buttons() || !pl_quiet(&eng) || ms_since(now, sv.touched) < SAVE_STILL
        || (sv.retry && (int32_t)(now - sv.retry) < 0)) {
        sv.dark_at = 0;
        return;
    }
    if (!sv.dark_at) {
        sv.dark_at = now | 1u;
        plat_lights(0, 0, 0, 0, 0);
        return;
    }
    if (ms_since(now, sv.dark_at) < SAVE_DARK)
        return;
    (void)save_write(sv.want >> OBJ_SCENES & 1u ? OBJ_SCENES : OBJ_SETTINGS, now);       /* one, then look again: a key may be down by now */
}

/* the panel's speed. AUTO: M-VAVE's own 12 MHz on FM-1s with the newer flash, where the newer panels mostly are, and
 * fast elsewhere (fm1-base's lcd_slow_newer). SAFE: 12 MHz on any. FAST: 60 */
enum { SCR_AUTO, SCR_SAFE, SCR_FAST };
static void screen_speed(void)
{
#if defined(FM1B_LCD_SLOW_NEWER) && FM1B_LCD_SLOW_NEWER && !defined(PLAT_HOST)
    static uint32_t at_boot = 0xFFFFFFFFu;
    if (at_boot == 0xFFFFFFFFu)
        at_boot = lcd_baud_run;
    lcd_sync();
    lcd_baud_run = set.screen == SCR_SAFE ? LCD_BAUD_NEWER : set.screen == SCR_FAST ? LCD_BAUD : at_boot;
    fm1_lcd_baud(lcd_baud_run);          /* (felucca-bsp's; nothing is being sent) */
#endif
}
static void settings_apply(void)
{
    midi_ch_in = set.midi_ch;
    eng.tune = (float)set.tune * 0.01f;
}

void app_init(void)
{
    pl_init(&eng, &mem);
    storage_load();
    settings_apply();
    slot_scene(set.slot, &stored);
    cur = stored;
    eng.s = cur;                         /* (before the audio starts: no hand-over needed) */
    pl_waves_changed(&eng);
    two_cores = plat_cpu2_set(1) == 0;   /* only here: before the audio and the timers start */
}

/* --------------------------------------------------------------------- UI --- */
enum { PG_MAP, PG_GRAIN, PG_MOVE, PG_RHYTHM, PG_PATTERN, PG_PITCH, PG_FX, PG_ENGINES, PG_WAVES, PG_GLO, PG_CHORDS, PG_LEVELS, PG_FADE, PG_MINE, NPAGES };
#define NONE (-1)
#define BIG_MS 1500u                     /* how long a turned knob's value stays large */
#define HOLD_MS 350u                     /* GLO held this long: large print while it is down */
static struct {
    uint8_t page, redraw, sel_down, saving, slot_to, name_pos, compare, glo, latch, play;
    uint8_t engine, wave;                /* the cursors of the two picture pages */
    uint8_t mine, rec, rec_n, rec_home;  /* the chord chosen on the page of your own; REC there: keys write it */
    uint8_t glo_down, glo_used, zoom;
    int16_t touched;                     /* the parameter turned last, or NONE */
    uint32_t big_until, glo_at, keys, btn, msg_until, turned_at[NE], hits;
    int8_t held[NKEYS], chord[PL_NOTES];                 /* chord: the keys pressed last, for PLAY */
    uint8_t nchord;
    uint32_t tap_at;                     /* SEL + PLAY: the last tap */
    char name[PL_NAME], msg[2][32];
    scene_t keep;                        /* the edit, while A plays */
    uint8_t glow[PL_CORPUS];
} ui;

static uint32_t len_of(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }     /* (the FM-1's C library is tiny) */
#define put pl_put                       /* (one copy: pl_scene.c) */
#define put_n pl_num
void app_say(const char *a, const char *b)
{
    uint32_t i, k;
    char t[72];
    for (k = 0; k < 2u; k++) {
        const char *s = k ? b : a;
        for (i = 0; i + 1u < sizeof ui.msg[0] && s && s[i]; i++)
            ui.msg[k][i] = s[i];
        ui.msg[k][i] = 0;
    }
    ui.msg_until = plat_ms() + 1500u;
    ui.redraw = 1;
    if (ann_on()) {
        put(put(put(t, ui.msg[0]), ". "), ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}
static void slot_name(uint32_t s, char *t)
{
    const uint32_t n = s < PL_NSCENES ? s + 1u : s - PL_NSCENES + 1u;
    t[0] = s < PL_NSCENES ? 'F' : 'U';
    t[1] = (char)('0' + n / 10u);
    t[2] = (char)('0' + n % 10u);
    t[3] = 0;
}
static int edited(void) { return memcmp(&cur, &stored, sizeof cur.p + sizeof cur.waves) != 0; }

/* what KNOB i + 1 is on this page */
static const int8_t KNOBS[NPAGES][4] = {
    [PG_MAP] = {P_X, P_Y, P_RATE, P_SCATTER},         [PG_GRAIN] = {P_STRETCH, P_CHANGE, P_CLOCKS, P_PRESS},
    [PG_MOVE] = {P_MOVE, P_SPEED, P_SIZE, NONE},      [PG_RHYTHM] = {P_RHYTHM, P_TEMPO, P_DIV, P_SWING},
    [PG_PATTERN] = {P_STEPS, P_HITS, P_ROTATE, P_ACCENT}, [PG_PITCH] = {P_KEY, P_SCALE, P_SPREAD, P_SHIFT},
    [PG_FX] = {P_DRIVE, P_CRUSH, P_ECHO, P_SPACE},    [PG_ENGINES] = {NONE, NONE, NONE, P_LEVEL},
    [PG_WAVES] = {NONE, NONE, NONE, NONE},            [PG_GLO] = {NONE, NONE, NONE, NONE},
    [PG_CHORDS] = {P_PROG, P_EACH, P_CHORD, P_VOICING}, [PG_LEVELS] = {P_COMPRESS, NONE, P_ECHOTIME, P_LEVEL},
    [PG_FADE] = {P_ATTACK, P_RELEASE, P_VELOCITY, NONE}, [PG_MINE] = {NONE, NONE, P_MINE, NONE}};
static int32_t knob_param(uint32_t i)
{
    if (ui.page == PG_MAP && i == 2u && cur.p[P_RHYTHM] != RHY_FREE)
        return P_DIV;                    /* in time: the step is the rate */
    if (ui.page == PG_MINE && i == 1u)
        return P_MINE1 + (int32_t)(ui.mine < cur.p[P_MINE] ? ui.mine : cur.p[P_MINE] - 1u);
    return KNOBS[ui.page][i];
}
/* why a control does nothing just now, or 0: it is drawn faint, and turning it says so */
static const char *idle_why(int32_t id)
{
    if (id == P_TEMPO && eng.ck_n && eng.frames - eng.ck_last < (uint32_t)PL_SR)
        return "THE MIDI CLOCK LEADS";
    return pl_idle(&cur, (uint32_t)id);
}

enum { G_THEME, G_LARGE, G_LOWMO, G_CH, G_TUNE, G_SCREEN, G_N };
static const char *const G_NAME[G_N] = {"THEME", "LARGE PRINT", "LOW MOTION", "MIDI CHANNEL", "MASTER TUNE", "SCREEN SPEED"};
static const char *const G_HELP[G_N] = {"Phthalo green first; Base16 schemes after it.", "Every page as four big values. Or hold GLO for as long as you need it.",
    "The pictures move four times a second.", "Which channel is heard, and sent.", "Match other instruments.",
    "SAFE if this screen shows noise or wrong colors."};
static void glo_text(uint32_t g, char *t);
static int32_t glo_get(uint32_t g);
static int theme_fails(void);

#include "themes.inc"
#include "screen.inc"
#include "panel.inc"

/* ---------------------------------------------------------------- backup --- */
int app_backup_playing(void) { return !pl_quiet(&eng); }
void app_backup_flush(void)              /* a backup reads the flash: what waits is written first (it asks only when quiet) */
{
    if (sv.want & 1u << OBJ_SCENES) (void)plat_store_save(OBJ_SCENES, user, sizeof user);
    if (sv.want & 1u << OBJ_SETTINGS) (void)plat_store_save(OBJ_SETTINGS, &set, sizeof set);
    sv.want = 0;
}
void app_backup_hold(int on) { sv.held = (uint8_t)(on != 0); }
void app_backup_restored(void)
{
    storage_load();
    settings_apply();
    theme_set(set.theme);
    slot_go(set.slot);
    app_say("RESTORED", "YOUR SCENES");
}

void app_ui_init(void)
{
    static const int8_t FIRST[PL_NOTES] = {48, 55, 60, 63};       /* PLAY before any key: an open C minor */
    memcpy(ui.chord, FIRST, sizeof FIRST);
    ui.nchord = PL_NOTES;
    strips_forget();
    ui.touched = NONE;
    ui.hits = eng.hits;
    theme_set(set.theme);
    screen_speed();
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}
void app_input_only(void) { input(); }
void app_frame(void)
{
    static uint32_t last, was;
    const uint32_t now = plat_ms();
    if (now - was > 120u)                /* away for a while: a screen of the platform's may lie over ours */
        strips_forget();
    was = now;
    input();
    zoom_tick(now);
    save_tick(now);
    if (!sv.dark_at)
        lights(now);
    speak(plat_ms());                    /* (not now: ann_later's stamps, from input(), can be later than it) */
    if (ui.msg_until && (int32_t)(now - ui.msg_until) >= 0)
        ui.msg_until = 0, ui.redraw = 1;
    if (!sv.dark_at && (ui.redraw || now - last >= (set.lowmo ? 250u : 40u))) {
        ui.redraw = 0;
        last = now;
        draw(now);
    }
}

#include "remote.inc"

#ifdef PLAT_HOST
static int texts_fit(void)               /* every value of every parameter in its cell, every help in its lines */
{
    uint32_t id;
    int32_t v;
    int bad = 0;
    char t[24];
    scene_t s = cur;
    for (id = 0; id < P_N; id++) {
        if (id != P_PICK && id != P_ENGINES && text_w(&FONT_T, PARAM[id].name) > 54) printf("  %s is too wide\n", PARAM[id].name), bad++;
        cv_begin(240, 38, C_BLACK);
        if (wrap(6, 1, 228, &FONT_XS, 14, 9, PARAM[id].help, C_WHITE) > 2u) printf("  %s: help too long\n", PARAM[id].name), bad++;
        for (v = PARAM[id].min; v <= PARAM[id].max; v++) {
            s.p[id] = (uint8_t)v;
            pl_param_text(&s, id, t);
            if (strlen(t) > 11u || (id != P_ENGINES && text_w(&FONT_T, t) > 54)) printf("  %s \"%s\" is too wide\n", PARAM[id].name, t), bad++;
            if (id != P_ENGINES && text_w(&FONT_L, t) > 228) printf("  %s \"%s\" is too wide in large\n", PARAM[id].name, t), bad++;
        }
        s = cur;
    }
    return bad;
}
int app_expect(const char *what, int *got)
{
    uint32_t i;
    if (!strncmp(what, "p_", 2)) {       /* p_N: a parameter, as the engine has it */
        i = (uint32_t)atoi(what + 2);
        if (i >= P_N) return 0;
        *got = eng.s.p[i];
        return 1;
    }
    if (!strcmp(what, "slot")) *got = set.slot;
    else if (!strcmp(what, "page")) *got = ui.page;
    else if (!strcmp(what, "notes")) *got = (int)pl_gated(&eng);
    else if (!strcmp(what, "hits")) *got = (int)eng.hits;
    else if (!strcmp(what, "latch")) *got = ui.latch;
    else if (!strcmp(what, "play")) *got = ui.play;
    else if (!strcmp(what, "edited")) *got = edited();
    else if (!strcmp(what, "compare")) *got = ui.compare;
    else if (!strcmp(what, "saving")) *got = ui.saving;
    else if (!strcmp(what, "waiting")) *got = sv.want != 0;
    else if (!strcmp(what, "saves")) *got = (int)sv.done;
    else if (!strcmp(what, "low")) for (*got = 127, i = 0; i < PL_NOTES; i++) *got = eng.n[i].gate && eng.n[i].note < *got ? eng.n[i].note : *got;
    else if (!strcmp(what, "alive")) *got = (int)pl_alive(&eng);
    else if (!strcmp(what, "idle")) *got = ui.touched != NONE && idle_why(ui.touched) != 0;
    else if (!strcmp(what, "rec")) *got = ui.rec;
    else if (!strcmp(what, "chord")) *got = eng.pg_deg + 1;
    else if (!strcmp(what, "init")) *got = !strcmp(cur.name, "INIT");
    else if (!strcmp(what, "hush")) *got = eng.hush;
    else if (!strcmp(what, "quiet")) *got = pl_quiet(&eng);
    else if (!strcmp(what, "zoom")) *got = ui.zoom;
    else if (!strcmp(what, "big")) *got = plat_ms() < ui.big_until;
    else if (!strcmp(what, "theme")) *got = set.theme;
    else if (!strcmp(what, "large")) *got = set.large;
    else if (!strcmp(what, "octave")) *got = set.octave;
    else if (!strcmp(what, "wave")) *got = ui.wave;
    else if (!strcmp(what, "waves")) for (*got = 0, i = 0; i < PL_WAVES; i++) *got += eng.s.waves[i >> 3] >> (i & 7u) & 1u;
    else if (!strcmp(what, "press")) *got = (int)(eng.press * 100.0f);
    else if (!strcmp(what, "two_cores")) *got = two_cores;
    else if (!strcmp(what, "texts_too_wide")) *got = texts_fit();
    else if (!strcmp(what, "colors_too_close")) *got = theme_fails();
    else if (!strcmp(what, "overload")) { app_overload(); *got = 1; }
    else return 0;
    return 1;
}
#endif
