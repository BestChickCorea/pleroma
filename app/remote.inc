/* SPDX-License-Identifier: MPL-2.0 */
/* Pleroma from a computer, live over USB: every control by a name of its own, read, set and described by the firmware
 * itself, with its words and its place on the panel, so the page of controls (web/control) can't drift from it. The end
 * of app.c, main loop only. What it does is what a hand at the panel does.
 *
 * SysEx: F0 7D 50 4C <cmd> .. F7 ("PL"); the answer is cmd | 0x40. A number :2 is two 7-bit bytes, the high one first; a
 * value is sent + 8192. The controls: the scene's (scope 0, numbered as P_*), then the settings (scope 1).
 *   01 HELLO            -> proto, controls:2, slots:2, factory:2, "version"
 *   02 DESCRIBE i:2     -> i:2, scope, page, knob, list, lo:2, hi:2, "key" 0 "LABEL" 0 "words" 0 "choice" 10 "choice" .. (a list)
 *                          page: PG_*. knob: 1 .. 4, 5 ALGORITHM, 6 PRESETS; on the settings page the line
 *   03 DUMP             -> every control's value:2 in order, then the lit waves (19 bytes, 7 to a byte, wave 0 lowest)
 *   04 SET (i:2 v:2) .. -> what each became:2
 *   05 STATE            -> see plr_state
 *   06 ACT action args  -> action, 0 done, 1 not now, 2 not understood
 *   07 NAMES from:2     -> from:2, then each slot's "F01 FIRST LIGHT" 0 .. from there, as many as fit
 *   08 TEXT i:2 v:2     -> v:2, then how the screen writes it 0, the next value's 0 .., as many as fit
 *   09 SAVED            -> as DUMP, the scene as it was saved (the settings as they are)
 *   0A WAVES 19 bytes   -> the lit waves as they became (one must stay lit)
 *   0B WAVE w:2         -> w:2, 23 points + 64, its family's name
 *   0C MAP from:2       -> from:2, then x:2 y:2 engine, for each patch from there, as many as fit
 *   0D WHY from:2       -> from:2, then for each control from there that does nothing now: i:2 "why" 0, as many as fit
 *   7F                  -> not understood: the cmd */
#define PLR_PROTO 1u
#define PLR_MAX 340u                     /* what the FM-1's USB ring takes without a wait */
#define PLR_N (P_N + G_N)
#define PLR_LIT 19u

static const char *const PLR_KEY[PLR_N] = {
    "map.x", "map.y", "grain.rate", "map.scatter", "pick", "move", "move.speed", "move.size", "grain.stretch", "loop.change",
    "grain.clocks", "map.pressure", "rhythm", "rhythm.tempo", "rhythm.step", "rhythm.swing", "euclid.steps", "euclid.hits",
    "euclid.rotate", "euclid.accent", "notes.key", "notes.scale", "notes.spread", "notes.transpose", "fx.drive", "fx.crush",
    "fx.echo", "fx.space", "engines", "level", "chords.progression", "chords.each", "chords.type", "chords.voicing", "fx.compress", "fade.attack", "fade.release", "fx.echo_time", "notes.velocity",
    "chords.length", "chords.mine_1", "chords.mine_2", "chords.mine_3", "chords.mine_4", "chords.mine_5", "chords.mine_6", "chords.mine_7", "chords.mine_8",
    "settings.theme", "settings.large_print", "settings.low_motion",
    "settings.midi_channel", "settings.tune", "settings.screen_speed"};

static void plr_range(uint32_t i, int32_t *lo, int32_t *hi)
{
    if (i < P_N) *lo = PARAM[i].min, *hi = PARAM[i].max;
    else glo_range(i - P_N, lo, hi);
}
static int plr_list(uint32_t i)          /* its values have names */
{
    int32_t lo, hi;
    plr_range(i, &lo, &hi);
    return i != P_ENGINES && (hi - lo < 15 || i == P_PROG);
}
static int32_t plr_get(const scene_t *s, uint32_t i) { return i < P_N ? s->p[i] : glo_get(i - P_N); }
static void plr_text(uint32_t i, int32_t v, char *t)
{
    scene_t s = cur;
    if (i >= P_N) {
        glo_value(i - P_N, v, t);
        return;
    }
    s.p[i] = (uint8_t)v;
    pl_param_text(&s, i, t);
}

static uint8_t plr_out[PLR_MAX + 24u];
static uint32_t plr_n;
static void plr_begin(uint32_t cmd)
{
    static const uint8_t H[4] = {0xF0, 0x7D, 0x50, 0x4C};
    memcpy(plr_out, H, 4);
    plr_out[4] = (uint8_t)(cmd | 0x40u);
    plr_n = 5;
}
static void plr_1(uint32_t v) { if (plr_n < PLR_MAX) plr_out[plr_n++] = (uint8_t)(v & 0x7Fu); }
static void plr_2(uint32_t v) { plr_1(v >> 7); plr_1(v); }
static void plr_v(int32_t v) { plr_2((uint32_t)(v + 8192)); }
static void plr_s(const char *s) { while (*s) plr_1((uint8_t)*s++); }
static uint32_t plr_in2(const uint8_t *p) { return (uint32_t)p[0] << 7 | p[1]; }
static void plr_lit(const uint8_t *w)
{
    uint32_t k, b, v;
    for (k = 0; k < PLR_LIT; k++) {
        for (v = b = 0; b < 7u && k * 7u + b < PL_WAVES; b++)
            v |= (uint32_t)(w[(k * 7u + b) >> 3] >> ((k * 7u + b) & 7u) & 1u) << b;
        plr_1(v);
    }
}
static void plr_values(const scene_t *s)
{
    uint32_t i;
    for (i = 0; i < PLR_N; i++)
        plr_v(plr_get(s, i));
    plr_lit(s->waves);
}
/* where a control is on the panel */
static void plr_place(uint32_t i, uint32_t *page, uint32_t *knob)
{
    uint32_t pg, k;
    *page = *knob = 0;
    if (i >= P_N) { *page = PG_GLO, *knob = i - P_N + 1u; return; }
    if (i == P_PICK) { *page = PG_MAP, *knob = 5; return; }
    if (i == P_ENGINES) { *page = PG_ENGINES, *knob = 2; return; }
    if (i >= P_MINE1 && i < P_N) { *page = PG_MINE, *knob = 2; return; }
    for (pg = 0; pg < NPAGES; pg++)
        for (k = 0; k < 4u; k++)
            if (!*knob && KNOBS[pg][k] == (int8_t)i)
                *page = pg, *knob = i == P_MOVE ? 6u : k + 1u;
}

/* STATE: slot:2, flags, page, notes sounding, CPU %, octave + 64, the cursor now x:2 y:2, how many grains began since the
 * last STATE and their patches:2 (16 at most), the scene's name 0, the message's two lines (0 after each).
 * flags: 1 edited, 2 comparing (A), 4 the save page open, 8 playing by itself, 16 latch, 32 both cores, 64 something kept
 * and not yet written. Last, after them (from 0.5.1): how many notes sound or die away */
static void plr_state(void)
{
    static uint32_t seen;
    const uint32_t now = eng.hits;
    uint32_t n = now - seen > 16u ? 16u : now - seen;
    plr_2(set.slot);
    plr_1((edited() ? 1u : 0u) | (ui.compare ? 2u : 0u) | (ui.saving ? 4u : 0u) | (ui.play ? 8u : 0u) | (ui.latch ? 16u : 0u)
          | (two_cores && plat_cpu2_on() ? 32u : 0u) | (sv.want ? 64u : 0u));
    plr_1(ui.page);
    plr_1(pl_gated(&eng));
    plr_1((uint32_t)plat_cpu_pct());
    plr_1((uint32_t)(set.octave + 64));
    plr_2((uint32_t)clamp((int32_t)eng.cx, 0, 255));
    plr_2((uint32_t)clamp((int32_t)eng.cy, 0, 255));
    plr_1(n);
    for (seen = now - n; seen != now; seen++)
        plr_2(eng.hit[seen % PL_HITS]);
    plr_s(cur.name);
    plr_1(0);
    if (ui.msg_until)
        plr_s(ui.msg[0]);
    plr_1(0);
    if (ui.msg_until)
        plr_s(ui.msg[1]);
    plr_1(0);
    plr_1(pl_alive(&eng));
}

enum { PLR_LOAD = 1, PLR_SAVE, PLR_PRESS };
static uint32_t plr_act(uint32_t act, const uint8_t *p, uint32_t n)      /* 0: done; 1: not now; 2: not understood */
{
    uint32_t i;
    save_touch();
    switch (act) {
    case PLR_LOAD:                       /* slot:2 (F01 is 0) */
        if (n < 2u || plr_in2(p) >= NSLOTS) return 2;
        if (ui.saving) return 1;
        slot_go(plr_in2(p));
        return 0;
    case PLR_SAVE:                       /* user slot 0 .. 15, name ..: SAVE pressed twice (no name: as it is) */
        if (n < 1u || p[0] >= NUSER) return 2;
        if (sv.held) return 1;
        compare_off();
        save_open();
        ui.slot_to = p[0];
        if (n > 1u) {
            memset(ui.name, 0, sizeof ui.name);
            for (i = 0; i + 1u < n && i < PL_NAME - 1u; i++) {
                const char c = (char)(p[i + 1u] >= 'a' && p[i + 1u] <= 'z' ? p[i + 1u] - 32u : p[i + 1u]);
                ui.name[i] = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '&' || c == '.' || c == '/' ? c : ' ';
            }
        }
        save_store();
        return 0;
    case PLR_PRESS: {                    /* a button (plat.h B_*) tapped, 1: with SEL held. PLAY, REC, SEL + FX .. */
        const uint8_t sel = ui.sel_down;
        if (n < 2u || p[0] >= NB || p[0] == B_SEL || p[0] == B_GLO) return 2;
        if (ui.saving) return 1;
        ui.sel_down = p[1] != 0;
        press(p[0], 1u << p[0]);
        ui.sel_down = sel;
        return 0;
    }
    default: return 2;
    }
}
static void plr_set(uint32_t i, int32_t v, int tell)
{
    int32_t lo, hi;
    plr_range(i, &lo, &hi);
    v = clamp(v, lo, hi);
    if (i >= P_N) {
        if (v != glo_get(i - P_N))
            glo_put(i - P_N, v);
        return;
    }
    compare_off();
    if (v == cur.p[i])
        return;
    set_param(i, v);
    if (tell)
        show((int32_t)i);                /* (large on the screen, as a knob does. Not for two at once: the map's cursor) */
}

int app_sysex(const uint8_t *p, uint32_t n)
{
    uint32_t i, k, at, cmd, page, knob;
    int32_t lo, hi, v;
    char t[24];
    if (n < 4u || p[0] != 0x7Du || p[1] != 0x50u || p[2] != 0x4Cu)
        return 0;
    cmd = p[3];
    p += 4, n -= 4u;
    i = n >= 2u ? plr_in2(p) : 0u;
    plr_begin(cmd);
    if (cmd == 1u) {
        plr_1(PLR_PROTO);
        plr_2(PLR_N);
        plr_2(NSLOTS);
        plr_2(PL_NSCENES);
        plr_s(APP_VERSION);
    } else if (cmd == 2u && n == 2u && i < PLR_N) {
        plr_range(i, &lo, &hi);
        plr_place(i, &page, &knob);
        plr_2(i);
        plr_1(i >= P_N);
        plr_1(page);
        plr_1(knob);
        plr_1(plr_list(i) ? 1u : 0u);
        plr_v(lo);
        plr_v(hi);
        plr_s(PLR_KEY[i]);
        plr_1(0);
        plr_s(i < P_N ? PARAM[i].name : G_NAME[i - P_N]);
        plr_1(0);
        if (i == P_PICK)
            for (k = 0; k < PICKS; k++) { if (k) plr_1(10); plr_s(PICK_SAYS[k]); }      /* (a line for each choice) */
        else
            plr_s(i < P_N ? PARAM[i].help : G_HELP[i - P_N]);
        plr_1(0);
        if (plr_list(i))
            for (v = lo; v <= hi; v++) {
                plr_text(i, v, t);
                if (v > lo)
                    plr_1(10);
                plr_s(t);
            }
    } else if (cmd == 3u) {
        plr_values(&cur);
    } else if (cmd == 4u && n >= 4u && n % 4u == 0u) {
        save_touch();
        ui.redraw = 1;
        for (at = 0; at < n; at += 4u) {
            i = plr_in2(p + at);
            if (i >= PLR_N) {
                plr_2(0);
                continue;
            }
            plr_set(i, (int32_t)plr_in2(p + at + 2u) - 8192, n == 4u);
            plr_v(plr_get(&cur, i));
        }
    } else if (cmd == 5u) {
        plr_state();
    } else if (cmd == 6u && n >= 1u) {
        plr_1(p[0]);
        plr_1(plr_act(p[0], p + 1, n - 1u));
        ui.redraw = 1;
    } else if (cmd == 7u && n == 2u) {
        plr_2(i);
        for (; i < NSLOTS; i++) {
            scene_t q;
            slot_name(i, t);
            slot_scene(i, &q);
            if (plr_n + 5u + len_of(q.name) > PLR_MAX)
                break;
            plr_s(t);
            plr_1(' ');
            plr_s(q.name);
            plr_1(0);
        }
    } else if (cmd == 8u && n == 4u && i < PLR_N) {
        plr_range(i, &lo, &hi);
        v = clamp((int32_t)plr_in2(p + 2) - 8192, lo, hi);
        plr_v(v);
        for (; v <= hi; v++) {
            plr_text(i, v, t);
            if (plr_n + len_of(t) + 1u > PLR_MAX)
                break;
            plr_s(t);
            plr_1(0);
        }
    } else if (cmd == 9u) {
        plr_values(&stored);
    } else if (cmd == 10u && n == PLR_LIT) {
        uint32_t any = 0;
        for (k = 0; k < PLR_LIT; k++)
            any |= p[k] & (k == PLR_LIT - 1u ? (1u << (PL_WAVES - 7u * (PLR_LIT - 1u))) - 1u : 0x7Fu);
        if (any) {
            save_touch();
            compare_off();
            for (k = 0; k < PL_WAVES; k++) {
                const uint8_t b = (uint8_t)(1u << (k & 7u));
                cur.waves[k >> 3] = p[k / 7u] >> k % 7u & 1u ? cur.waves[k >> 3] | b : cur.waves[k >> 3] & (uint8_t)~b;
            }
            waves_set();
            ui.redraw = 1;
        }
        plr_lit(cur.waves);
    } else if (cmd == 11u && n == 2u && i < PL_WAVES) {
        const int8_t *pic = pl_wave_pic(i);
        int32_t pk = 1;
        for (k = 0; k < 23u; k++)
            pk = pic[k * 11u] > pk ? pic[k * 11u] : -pic[k * 11u] > pk ? -pic[k * 11u] : pk;
        plr_2(i);
        for (k = 0; k < 23u; k++)
            plr_1((uint32_t)(64 + pic[k * 11u] * 60 / pk));
        plr_s(pl_wave_family(i >> 3));
    } else if (cmd == 12u && n == 2u) {
        plr_2(i);
        for (; i < PL_CORPUS && plr_n + 5u <= PLR_MAX; i++) {
            plr_2(eng.c[i].x);
            plr_2(eng.c[i].y);
            plr_1(eng.c[i].engine);
        }
    } else if (cmd == 13u && n == 2u) {
        plr_2(i);
        for (; i < P_N; i++) {
            const char *why = idle_why((int32_t)i);
            if (why && plr_n + 3u + len_of(why) > PLR_MAX)
                break;
            if (why)
                plr_2(i), plr_s(why), plr_1(0);
        }
    } else {
        plr_begin(0x3F);
        plr_1(cmd);
    }
    plr_out[plr_n++] = 0xF7;
    (void)plat_sysex_send(plr_out, plr_n);
    return 1;
}
