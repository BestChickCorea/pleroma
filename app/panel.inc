/* SPDX-License-Identifier: MPL-2.0 */
/* Keys, knobs, buttons, lights. Part of app.c, main loop only. */

static void set_param(uint32_t id, int32_t v)            /* the edit, and the engine's copies: single bytes */
{
    v = clamp(v, PARAM[id].min, id == P_HITS ? cur.p[P_STEPS] : PARAM[id].max);
    cur.p[id] = eng.s.p[id] = (uint8_t)v;
    if (eng.pending_set)
        eng.pending.p[id] = (uint8_t)v;
    if (id == P_STEPS && cur.p[P_HITS] > cur.p[P_STEPS])
        set_param(P_HITS, cur.p[P_STEPS]);
}
static void waves_set(void)
{
    uint32_t i;
    for (i = 0; i < sizeof cur.waves; i++) {
        eng.s.waves[i] = cur.waves[i];
        if (eng.pending_set)
            eng.pending.waves[i] = cur.waves[i];
    }
    pl_waves_changed(&eng);
}
static void post(const scene_t *s)                       /* a whole scene, and its wavetables */
{
    pl_post_scene(&eng, s);
    memcpy(eng.s.waves, s->waves, sizeof s->waves);      /* (read by pl_waves_changed only, on this side) */
    pl_waves_changed(&eng);
}
static void compare_off(void)
{
    if (!ui.compare)
        return;
    ui.compare = 0;
    cur = ui.keep;
    post(&cur);
}
static void rec_end(void) { ui.rec = eng.prog_mute = 0; }
static void slot_go(uint32_t s)
{
    rec_end();
    ui.compare = 0;
    set.slot = (uint8_t)s;
    slot_scene(s, &stored);
    cur = stored;
    post(&cur);
    ui.touched = NONE;
    ui.big_until = 0;
    save_ask(OBJ_SETTINGS);
}
static void show(int32_t id)                             /* its value large on the screen, and said */
{
    const uint32_t now = plat_ms();
    char t[160], v[24];
    ui.touched = (int16_t)id;
    ui.big_until = now + BIG_MS;
    if (ann_on()) {
        pl_param_text(&cur, (uint32_t)id, v);
        put(put(put(put(put(t, PARAM[id].name), " "), v), ". "), PARAM[id].help);
        ann_later(t, 0, 350u, now);
    }
}

/* ---- the save page, and settings ---- */
static void save_open(void)
{
    ui.saving = 1;
    ui.slot_to = set.slot >= PL_NSCENES ? (uint8_t)(set.slot - PL_NSCENES) : 0u;
    memcpy(ui.name, cur.name, sizeof ui.name);
    ui.name_pos = 0;
}
static void save_store(void)
{
    char t[24];
    uint32_t n = PL_NAME - 1u;
    compare_off();
    while (n && (!ui.name[n - 1u] || ui.name[n - 1u] == ' '))
        ui.name[--n] = 0;
    if (!ui.name[0])
        put(ui.name, "MY SCENE");
    memcpy(cur.name, ui.name, sizeof cur.name);
    pl_scene_seal(&cur);
    user[ui.slot_to] = stored = cur;
    set.slot = (uint8_t)(PL_NSCENES + ui.slot_to);
    ui.saving = 0;
    save_ask(OBJ_SCENES);
    save_ask(OBJ_SETTINGS);
    sv.tell = sv.loud = 1;
    sv.asked = plat_ms();
    slot_name(set.slot, t);
    put(t + 3, " KEPT");
    app_say(t, pl_quiet(&eng) ? "SAVING" : "SAVING: THE SOUND DIPS");
}
static int32_t glo_get(uint32_t g)
{
    return g == G_THEME ? (int32_t)(set.theme % NTHEMES) : g == G_LARGE ? set.large : g == G_LOWMO ? set.lowmo : g == G_CH ? set.midi_ch : g == G_TUNE ? set.tune : set.screen;
}
static void glo_range(uint32_t g, int32_t *lo, int32_t *hi)
{
    *lo = g == G_TUNE ? -50 : 0;
    *hi = g == G_THEME ? (int32_t)NTHEMES - 1 : g == G_CH ? 16 : g == G_TUNE ? 50 : g == G_SCREEN ? 2 : 1;
}
static void glo_put(uint32_t g, int32_t v)               /* v: in its range */
{
    switch (g) {
    case G_THEME: set.theme = (uint8_t)v; theme_set(set.theme); break;
    case G_LARGE: set.large = (uint8_t)v; break;
    case G_LOWMO: set.lowmo = (uint8_t)v; break;
    case G_CH: set.midi_ch = (uint8_t)v; break;
    case G_TUNE: set.tune = (int8_t)v; break;
    default: set.screen = (uint8_t)v; screen_speed(); break;
    }
    settings_apply();
    save_ask(OBJ_SETTINGS);
    ui.redraw = 1;
}
static void glo_turn(int32_t e)
{
    char t[48];
    int32_t lo, hi, v = glo_get(ui.glo) + (ui.glo == G_TUNE ? e : e > 0 ? 1 : -1);
    glo_range(ui.glo, &lo, &hi);
    if (ui.glo == G_THEME)               /* (round and round) */
        v = v < lo ? hi : v > hi ? lo : v;
    glo_put(ui.glo, clamp(v, lo, hi));
    if (ann_on()) {
        glo_text(ui.glo, put(put(t, G_NAME[ui.glo]), " "));
        ann_later(t, 0, 200u, plat_ms());
    }
}

/* ---- knobs ---- */
static void wave_turn(uint32_t knob, int32_t e)
{
    const uint32_t f = ui.wave >> 3;
    uint32_t i, any = 0;
    uint8_t *bits = &cur.waves[f];
    const uint8_t was = *bits, one = (uint8_t)(1u << (ui.wave & 7u));
    if (knob < 2u) {
        ui.wave = (uint8_t)clamp((int32_t)ui.wave + (knob ? 8 * e : e), knob ? (int32_t)(ui.wave & 7u) : 0, knob ? 120 + (int32_t)(ui.wave & 7u) : 127);
        return;
    }
    compare_off();
    if (knob == 2u)
        *bits = e > 0 ? (uint8_t)(was | one) : (uint8_t)(was & ~one);
    else
        *bits = e > 0 ? 0xFFu : 0u;
    for (i = 0; i < sizeof cur.waves; i++)
        any |= cur.waves[i];
    if (!any) {
        *bits = was;
        app_say("ONE MUST STAY LIT", "LIGHT ANOTHER FIRST");
        return;
    }
    waves_set();
}
static void turn(uint32_t enc, int32_t e)
{
    static const char CH[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+&./";
    const int32_t nch = (int32_t)sizeof CH - 1;
    const uint32_t now = plat_ms(), since = now - ui.turned_at[enc];
    int32_t id;
    save_touch();
    ui.turned_at[enc] = now;
    ui.redraw = 1;
    if (ui.glo_down)
        ui.glo_used = 1;
    if (ui.saving) {
        if (enc == EN_SELECT) {
            ui.slot_to = (uint8_t)clamp((int32_t)ui.slot_to + e, 0, (int32_t)NUSER - 1);
        } else if (enc == EN_K1) {
            ui.name_pos = (uint8_t)clamp((int32_t)ui.name_pos + e, 0, (int32_t)PL_NAME - 2);
        } else if (enc == EN_K2) {
            int32_t i = 0;
            uint32_t k;
            for (k = 0; k < ui.name_pos; k++)
                if (!ui.name[k])
                    ui.name[k] = ' ';
            while (i < nch && CH[i] != ui.name[ui.name_pos])
                i++;
            ui.name[ui.name_pos] = CH[((i % nch + e) % nch + nch) % nch];
        }
        return;
    }
    if (ui.page == PG_GLO) {
        if (enc == EN_SELECT)
            ui.glo = (uint8_t)clamp((int32_t)ui.glo + e, 0, G_N - 1);
        else if (enc == EN_K1)
            glo_turn(e);
        return;
    }
    if (enc == EN_SELECT) {              /* the scenes: SEL held, the other sixteen */
        const int32_t s = ui.sel_down ? (set.slot + (int32_t)PL_NSCENES) % (int32_t)NSLOTS : clamp((int32_t)set.slot + e, 0, (int32_t)NSLOTS - 1);
        if (s != set.slot)
            slot_go((uint32_t)s);
        if (ann_on())
            ann_later(cur.name, 0, 250u, now);
        return;
    }
    if (ui.page == PG_WAVES && enc >= EN_K1) {
        wave_turn(enc - EN_K1, e);
        return;
    }
    if (ui.page == PG_ENGINES && (enc == EN_K1 || enc == EN_K2)) {
        if (enc == EN_K1) {
            ui.engine = (uint8_t)clamp((int32_t)ui.engine + (e > 0 ? 1 : -1), 0, PL_ENGINES - 1);
        } else {
            const uint8_t bit = (uint8_t)(1u << ui.engine), v = e > 0 ? (uint8_t)(cur.p[P_ENGINES] | bit) : (uint8_t)(cur.p[P_ENGINES] & ~bit);
            compare_off();
            if (v) set_param(P_ENGINES, v);
            else app_say("ONE MUST STAY ON", "TURN ANOTHER ON FIRST");
        }
        if (ann_on()) {
            char t[40];
            put(put(put(t, ENG_NAME[ui.engine]), " "), cur.p[P_ENGINES] >> ui.engine & 1u ? "ON" : "OFF");
            ann_later(t, 0, 200u, now);
        }
        return;
    }
    if (ui.page == PG_MINE && enc == EN_K1) {
        ui.mine = (uint8_t)clamp((int32_t)ui.mine + (e > 0 ? 1 : -1), 0, (int32_t)cur.p[P_MINE] - 1);
        ui.touched = NONE;
        return;
    }
    id = enc == EN_ALGO ? (int32_t)P_PICK : enc == EN_PRESET ? (int32_t)P_MOVE : knob_param(enc - EN_K1);
    if (ui.sel_down && enc == EN_K4 && (ui.page == PG_RHYTHM || ui.page == PG_PATTERN || ui.page == PG_CHORDS || ui.page == PG_MINE))
        id = P_TEMPO;                    /* (as on FM 101's rhythm pages) */
    if (id == NONE)
        return;
    compare_off();
    if (PARAM[id].max - PARAM[id].min <= 24)
        e = e > 0 ? 1 : -1;              /* a choice: one place a click */
    else if (since < 45u)
        e *= 6;                          /* spun: 0 to 255 in some 45 clicks. Slowly, one at a time */
    else if (since < 100u)
        e *= 3;
    set_param((uint32_t)id, (int32_t)cur.p[id] + e);
    show(id);
}

/* ---- buttons ---- */
static void go(uint8_t page)
{
    static const char *const SAY[NPAGES] = {"MAP", "GRAIN", "MOVEMENT", "RHYTHM", "PATTERN", "NOTES", "EFFECTS", "ENGINES", "WAVETABLES", "SETTINGS", "CHORDS", "LEVELS AND ECHO TIME", "FADES", "YOUR CHORDS"};
    if (page != PG_MINE)
        rec_end();
    ui.page = page;
    ui.saving = 0;
    ui.touched = NONE;
    ui.big_until = 0;
    if (ann_on())
        ann_say(SAY[page], 0, ANN_NOW);
}
static void play(void)                   /* it plays by itself, on and off: the chord held, or the last one played */
{
    uint32_t i;
    ui.play = !ui.play;
    if (!ui.play)
        ui.latch = 0;                    /* STOP lets go of everything no key holds */
    eng.latch = ui.play;
    if (ui.play && !pl_gated(&eng)) {
        for (i = 0; i < ui.nchord; i++)
            pl_post_note(&eng, (uint32_t)ui.chord[i], 100u);
        for (i = 0; i < ui.nchord; i++)
            pl_post_note(&eng, (uint32_t)ui.chord[i], 0u);
    }
    app_say(ui.play ? "PLAYING" : "STOPPED", ui.play ? "KEYS CHANGE THE CHORD" : "");
}
static void tap(void)                    /* SEL + PLAY: tap the tempo, two taps or more */
{
    const uint32_t now = plat_ms(), dt = now - ui.tap_at;
    char t[24];
    ui.tap_at = now;
    if (dt >= 250u && dt <= 1500u) {
        compare_off();
        set_param(P_TEMPO, (int32_t)(60000u / dt));
    }
    put(put_n(put(t, "TEMPO "), cur.p[P_TEMPO]), " BPM");
    app_say(t, cur.p[P_RHYTHM] || cur.p[P_PROG] || cur.p[P_ECHOTIME] ? "TAP IN TIME" : "HEARD IN GRID AND EUCLID");
}
static void press(uint32_t b, uint32_t held)
{
    const int sh = ui.sel_down;
    save_touch();
    ui.redraw = 1;
    switch (b) {
    case B_SEL: ui.sel_down = 1; break;
    case B_HOME: go(PG_MAP); break;
    case B_ENV: go(ui.page == PG_GRAIN ? PG_FADE : PG_GRAIN); break;
    case B_LFO: go(PG_MOVE); break;
    case B_ARP:
        if (!sh) {
            go(ui.page == PG_RHYTHM ? PG_PATTERN : ui.page == PG_PATTERN ? PG_CHORDS : ui.page == PG_CHORDS && cur.p[P_PROG] == PROG_MINE ? PG_MINE : PG_RHYTHM);
            break;
        }
        ui.latch = !ui.latch;
        if (!ui.latch)
            ui.play = 0;
        eng.latch = ui.latch;
        app_say(ui.latch ? "LATCH ON" : "LATCH OFF", ui.latch ? "NOTES STAY WHEN YOU LET GO" : "");
        break;
    case B_SEQ: go(PG_PITCH); break;
    case B_EDIT: go(ui.page == PG_ENGINES ? PG_WAVES : PG_ENGINES); break;
    case B_FX:
        if (!sh) {
            go(ui.page == PG_FX ? PG_LEVELS : PG_FX);
            break;
        }
        if (ui.compare) {                /* A: the scene as saved. B: your edit */
            compare_off();
        } else {
            ui.keep = cur;
            ui.compare = 1;
            cur = stored;
            post(&cur);
        }
        app_say(ui.compare ? "A: AS SAVED" : "B: YOUR EDIT", "SEL + FX SWITCHES");
        break;
    case B_GLO: ui.glo_down = 1; ui.glo_used = 0; ui.glo_at = plat_ms(); break;      /* (its page opens on release: release()) */
    case B_PLAY:
        if (sh) tap();
        else play();
        break;
    case B_REC:
        if (sh) {
            ui.latch = ui.play = eng.latch = 0;
            eng.panic = 1;
            app_say("SILENCE", "EVERYTHING STOPPED");
            break;
        }
        if (ui.page == PG_MINE) {        /* write the progression by playing it: home first, one key a chord */
            if (ui.rec) {
                rec_end();
                app_say(ui.rec_n ? "WRITTEN" : "NOTHING PLAYED", ui.rec_n ? "HOLD ONE KEY, OR PLAY" : "IT IS AS IT WAS");
            } else {
                ui.rec = eng.prog_mute = 1;
                ui.rec_n = 0;
                app_say("PLAY THE HOME KEY FIRST", "THEN EACH NEXT CHORD'S. REC ENDS");
            }
            break;
        }
        eng.deal_loop = 1;
        app_say("NEW LOOP", cur.p[P_PICK] == PICK_LOOP ? "EIGHT NEW STEPS" : "HEARD WHEN PICK IS LOOP");
        break;
    case B_SAVE:
        if (sh) {                        /* a plain scene to build on. Nothing is written */
            uint32_t i;
            compare_off();
            for (i = 0; i < P_N; i++)
                cur.p[i] = PARAM[i].def;
            cur.p[P_ECHO] = cur.p[P_SPACE] = cur.p[P_COMPRESS] = 0;
            memset(cur.name, 0, sizeof cur.name);
            memcpy(cur.name, "INIT", 5);
            memset(cur.waves, 0xFF, sizeof cur.waves);
            post(&cur);
            app_say("INIT", "A PLAIN SCENE. BUILD FROM HERE");
        } else if (ui.saving) {
            save_store();
        } else {
            save_open();
        }
        break;
    case B_OCTDN:
    case B_OCTUP: {
        char t[8];
        const uint32_t both = 1u << B_OCTDN | 1u << B_OCTUP;
        set.octave = (int8_t)((held & both) == both ? 0 : clamp(set.octave + (b == B_OCTUP ? 1 : -1), -3, 3));
        put_n(set.octave > 0 ? put(t, "+") : t, set.octave);
        app_say("OCTAVE", t);
        save_ask(OBJ_SETTINGS);
        break;
    }
    default: break;
    }
}
static void release_(uint32_t b)
{
    save_touch();
    ui.redraw = 1;
    if (b == B_SEL)
        ui.sel_down = 0;
    if (b == B_GLO) {                    /* a tap: the settings. Held, or a knob turned: it was for the large print */
        if (!ui.zoom && !ui.glo_used)
            go(ui.page == PG_GLO ? PG_MAP : PG_GLO);
        ui.glo_down = ui.zoom = 0;
    }
}
static void zoom_tick(uint32_t now)
{
    if (ui.glo_down && !ui.zoom && ms_since(now, ui.glo_at) >= HOLD_MS)
        ui.zoom = 1, ui.redraw = 1;
}

/* ---- keys ---- */
static void rec_key(int32_t note)        /* the first is home; the others the scale's nearest steps over it */
{
    uint32_t deg;
    char t[24];
    if (!ui.rec_n) {
        compare_off();
        ui.rec_home = eng.home = (uint8_t)note;          /* (muted, the engine leaves it alone: the screen names the chords by it) */
        eng.minor = 0;
    }
    deg = pl_degree_near(pl_prog_scale(&cur, 0), note - (int32_t)ui.rec_home);
    set_param(P_MINE1 + ui.rec_n, (int32_t)deg + 1);
    ui.mine = ui.rec_n++;
    set_param(P_MINE, ui.rec_n);
    ui.redraw = 1;
    put_n(put(put_n(put(t, "CHORD "), ui.rec_n), " IS "), (int32_t)deg + 1);
    app_say(t, ui.rec_n == 8u ? "THAT IS ALL EIGHT" : "REC ENDS");
    if (ui.rec_n == 8u)
        rec_end();
}
static void keys_in(void)
{
    const uint32_t ch = set.midi_ch ? set.midi_ch - 1u : 0u;
    static uint32_t was_ms;
    const uint32_t now = plat_ms();
    uint32_t k, keys, most = 0;
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        const uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            const int32_t note = clamp(53 + (int32_t)k + 12 * set.octave, 0, 127);
            save_touch();
            if (ui.rec)
                rec_key(note);
            ui.held[k] = (int8_t)note;
            if (!(ui.keys & keys) || !ui.keys)
                ui.nchord = 0;           /* a new chord: PLAY's from now on */
            if (ui.nchord < PL_NOTES)
                ui.chord[ui.nchord++] = (int8_t)note;
            ui.keys |= bit;
            pl_post_note(&eng, (uint32_t)note, 100u);
            plat_midi_send(0x09u | (0x90u | ch) << 8 | (uint32_t)note << 16 | 100u << 24, TO_USB);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            save_touch();
            pl_post_note(&eng, (uint32_t)ui.held[k], 0u);
            plat_midi_send(0x08u | (0x80u | ch) << 8 | (uint32_t)ui.held[k] << 16, TO_USB);
        }
        if ((keys & bit) && touch_sensed(k) && touch_pressure(k) > most)
            most = touch_pressure(k);
    }
    ui.keys = keys;
    if (now != was_ms) {                 /* the hardest one leans on the scatter, smoothed: up in 30 ms, down in 120 */
        const float to = (float)most * (1.0f / 127.0f), at = eng.press, k_ = fm_minf(1.0f, (float)(now - was_ms) * (to > at ? 0.033f : 0.008f));
        eng.press = fm_fabsf(to - at) < 0.004f ? to : at + (to - at) * k_;
        was_ms = now;
    }
}

static void input(void)
{
    const uint32_t btn = plat_buttons();
    uint32_t k;
    keys_in();
    for (k = 0; k < NB; k++) {
        const uint32_t bit = 1u << k;
        if ((btn & bit) && !(ui.btn & bit))
            press(k, btn);
        else if (!(btn & bit) && (ui.btn & bit))
            release_(k);
    }
    ui.btn = btn;
    for (k = 0; k < NE; k++) {
        const int32_t e = plat_enc((int)k);
        if (e)
            turn(k, e);
    }
}

static void lights(uint32_t now)
{
    static const uint8_t B[NPAGES] = {B_HOME, B_ENV, B_LFO, B_ARP, B_ARP, B_SEQ, B_FX, B_EDIT, B_EDIT, B_GLO, B_ARP, B_FX, B_ENV, B_ARP};
    uint32_t lit = ui.btn | 1u << B[ui.page], keys = ui.keys, i;
    (void)now;
    if (ui.play)
        lit |= LED_PLAY_GREEN;
    if (ui.latch)
        lit |= 1u << B_ARP;
    if (ui.saving || edited() || sv.want >> OBJ_SCENES & 1u)
        lit |= 1u << B_SAVE;             /* not saved, or kept and waiting to be written */
    for (i = 0; i < PL_NOTES; i++) {     /* what sounds with no key held: latched, or by MIDI */
        const int32_t k = eng.n[i].note - 53 - 12 * set.octave;
        if (eng.n[i].gate && k >= 0 && k < (int32_t)NKEYS)
            keys |= 1u << k;
    }
    plat_lights(lit, keys, (1u << NB) - 1u, 0, 1);
}
static void speak(uint32_t now)
{
    char t[80];
    if (ann_on() && ann_where()) {
        put(put(t, APP_NAME ". "), cur.name);
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(now);
}
