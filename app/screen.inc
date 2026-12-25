/* SPDX-License-Identifier: MPL-2.0 */
/* The screen. Part of app.c, main loop only.
 *    0  the scene, and the battery       24  the page's picture (118)       142  the four knobs (48)
 *  190  in words, what was turned or what the page is for; then the status line. (FM 101's and Subtract 101's order)
 * A turned knob's value fills the knobs' place in large type for a second and a half. GLO held, or GLO > LARGE PRINT: every page
 * as four big values. */
#define PIC_H 118                        /* the picture's height */

static void frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, 1, c), cv_rect(x, y + h - 1, w, 1, c), cv_rect(x, y, 1, h, c), cv_rect(x + w - 1, y, 1, h, c);
}
/* The screen goes out in strips over a slow line: 13 to 38 ms for the large one, and the next can't be drawn meanwhile. So a
 * strip that is as it was stays: what is sent is remembered by a sum of it. Each goes out every two seconds all the same */
static struct { uint32_t sum, at; } sent[8];             /* by its place, y / 24 */
static void strips_forget(void) { memset(sent, 0, sizeof sent); }
static void strip(uint32_t y)
{
    const uint32_t n = cv_w * cv_h / 2u, now = plat_ms();
    uint32_t i, h = 1, k = 0;
    for (i = 0; i < n; i++) {
        k += 0x9E3779B9u;                /* (a place's own number: a thing that moves changes the sum, wherever to) */
        h = (h << 5 | h >> 27) ^ ((cv_px[2u * i] | (uint32_t)cv_px[2u * i + 1u] << 16) + k);
    }
#ifndef STRIPS_ALWAYS
    if (h == sent[y / 24u].sum && now - sent[y / 24u].at < 2000u)
        return;
#endif
    sent[y / 24u].sum = h, sent[y / 24u].at = now;
    cv_blit(0, y);
}
static uint32_t wrap(int32_t x, int32_t y, int32_t w, const felucca_font_t *f, int32_t lh, uint32_t most, const char *s, uint16_t col)
{
    char line[64];
    uint32_t n = 0, lines = 0;
    while (*s) {
        const char *e = s;
        uint32_t m = n, k;
        while (*e == ' ')
            e++;
        if (n)
            line[m++] = ' ';
        for (k = 0; e[k] && e[k] != ' ' && m < sizeof line - 1u; k++)
            line[m++] = e[k];
        line[m] = 0;
        if (n && text_w(f, line) > w) {
            line[n] = 0;
            if (lines < most)
                cv_text(x, y + (int32_t)lines * lh, f, line, col);
            lines++;
            n = 0;
            continue;
        }
        n = m;
        s = e + k;
    }
    if (n && lines++ < most)
        cv_text(x, y + (int32_t)(lines - 1u) * lh, f, line, col);
    return lines;
}
static int32_t turns(float a, float r) { return (int32_t)(fm_sin_turns(a) * r); }
static void oval(int32_t x, int32_t y, float rx, float ry, uint16_t c)
{
    int32_t i, px = x + (int32_t)rx, py = y;
    for (i = 1; i <= 40; i++) {
        const float a = (float)i * (1.0f / 40.0f);
        const int32_t qx = x + turns(a < 0.75f ? a + 0.25f : a - 0.75f, rx), qy = y + turns(a < 1.0f ? a : 0.0f, ry);
        cv_line(px, py, qx, qy, c);
        px = qx, py = qy;
    }
}
/* an engine's mark, a shape of its own, r its half size: a disc, a square, a triangle, a cross, a ring */
static void mark(int32_t x, int32_t y, int32_t r, uint32_t engine, uint16_t c)
{
    static const uint8_t DISC[5][5] = {{0}, {1, 0}, {2, 2, 1}, {3, 3, 2, 1}, {4, 4, 3, 3, 1}};
    int32_t i;
    r = clamp(r, 1, 4);
    switch (engine) {
    case ENG_FM:
        for (i = -r; i <= r; i++)
            cv_rect(x - DISC[r][i < 0 ? -i : i], y + i, 2 * DISC[r][i < 0 ? -i : i] + 1, 1, c);
        break;
    case ENG_WAVE: cv_rect(x - r + 1, y - r + 1, 2 * r - 1, 2 * r - 1, c); break;
    case ENG_PLUCK:
        for (i = 0; i <= 2 * r; i++)
            cv_rect(x - i / 2, y - r + i, i / 2 * 2 + 1, 1, c);
        break;
    case ENG_NOISE: cv_line(x - r, y - r, x + r, y + r, c), cv_line(x + r, y - r, x - r, y + r, c); break;
    default:
        for (i = -r; i <= r; i++) {
            const int32_t w = DISC[r][i < 0 ? -i : i];
            cv_rect(x - w, y + i, i == -r || i == r ? 2 * w + 1 : 1, 1, c), cv_pset(x + w, y + i, c);
        }
        break;
    }
}

/* ------------------------------------------------------------------ pages --- */
static int32_t map_x(float x) { return 6 + (int32_t)(x * (228.0f / 255.0f)); }
static int32_t map_y(float y) { return 113 - (int32_t)(y * (97.0f / 255.0f)); }
static void glow_tick(void)              /* which grains have begun since the last picture */
{
    uint32_t i;
    for (i = 0; i < PL_CORPUS; i++)
        ui.glow[i] = (uint8_t)(ui.glow[i] * 13u >> 4);
    if (eng.hits - ui.hits > PL_HITS)
        ui.hits = eng.hits - PL_HITS;
    for (; ui.hits != eng.hits; ui.hits++)
        ui.glow[eng.hit[ui.hits % PL_HITS]] = 255u;
}
static void v_map(void)
{
    const int smooth_ = cur.p[P_PICK] == PICK_SMOOTH;
    const float cx = eng.cx, cy = eng.cy, r = pl_reach(&eng);
    const int32_t x = map_x(cx), y = map_y(cy);
    uint32_t i, pass;
    char t[24], *p;
    for (pass = 0; pass < 2u; pass++)    /* the sounding ones over the rest */
        for (i = 0; i < PL_CORPUS; i++) {
            const micro_patch_t *c = &eng.c[i];
            const uint32_t g = ui.glow[i];
            const int on = smooth_ ? c->engine == ENG_FM : cur.p[P_ENGINES] >> c->engine & 1u;
            if ((g > 24u) != pass)
                continue;
            mark(map_x(c->x), map_y(c->y), pass ? 2 + (int32_t)(g >> 6) : 1 + on, c->engine, pass ? th_eng[c->engine] : blend(C_BLACK, th_eng[c->engine], on ? 20 : 7));
        }
    if (!smooth_)
        oval(x, y, r * (228.0f / 255.0f), r * (97.0f / 255.0f), C_GRAY);
    if (cur.p[P_MOVE])
        cv_rect(map_x(cur.p[P_X]) - 1, map_y(cur.p[P_Y]) - 1, 3, 3, C_GRAY);
    cv_rect(x - 7, y, 15, 1, C_WHITE), cv_rect(x, y - 7, 1, 15, C_WHITE);
    pl_param_text(&cur, P_PICK, t);
    p = t + (int32_t)len_of(t);
    if (cur.p[P_MOVE])
        p = put(p, "  "), pl_param_text(&cur, P_MOVE, p), p += len_of(p);
    cv_text(6, 0, &FONT_T, t, C_HI);
    t[0] = 0;
    if (cur.p[P_RHYTHM])
        pl_param_text(&cur, P_RHYTHM, t);
    cv_text(234 - text_w(&FONT_T, t), 0, &FONT_T, t, C_GRAY);
}
static void v_grain(void)                /* three grains as they will die away, and the loop's eight steps */
{
    const float len = 1.0f / pl_rate(&cur, eng.bpm), st = (float)cur.p[P_STRETCH] * (1.0f / 127.0f);
    int32_t i, k;
    cv_rect(8, 66, 224, 1, C_LINE);
    for (k = 0; k < 3; k++) {
        const float nat = 0.12f + 0.09f * (float)k, dec = nat * fm_exp2f(st * fm_log2f(fm_maxf(1.0f, len * 5.0f / nat)));
        for (i = 0; i < 74; i++) {
            const int32_t h = (int32_t)(46.0f * fm_expf(-4.6f * len * (float)i * (1.0f / 74.0f) / dec));
            cv_rect(9 + k * 75 + i, 66 - h, 1, h, blend(C_BLACK, th_eng[k], 12)), cv_rect(9 + k * 75 + i, 66 - h, 1, 2, th_eng[k]);
        }
    }
    for (i = 0; i < 8; i++) {
        const cell_t *c = &eng.loop[i];
        const int32_t x = 20 + i * 28, now = (int32_t)((eng.step + 7u) % 8u) == i && pl_gated(&eng) && cur.p[P_PICK] == PICK_LOOP;
        oval(x, 87, 11.0f, 11.0f, now ? C_WHITE : C_DIM);
        cv_rect(x + c->dx * 9 / 127 - 1, 87 - c->dy * 9 / 127 - 1, 3, 3, now ? C_HI : C_GRAY);
    }
    cv_text(8, 104, &FONT_T, cur.p[P_PICK] == PICK_LOOP ? "THE LOOP'S EIGHT STEPS. REC DEALS NEW ONES" : "PICK IS NOT ON LOOP: TURN ALGORITHM", C_GRAY);
}
static void v_move(void)
{
    const float s = cur.p[P_SIZE];
    static struct { int16_t x, y; } trail[24];
    static uint8_t at;
    uint32_t i;
    trail[at].x = (int16_t)map_x(eng.cx), trail[at].y = (int16_t)map_y(eng.cy);
    at = (uint8_t)((at + 1u) % 24u);
    frame(4, 13, 233, 104, C_LINE);
    if (cur.p[P_MOVE])
        oval(map_x(cur.p[P_X]), map_y(cur.p[P_Y]), s * (228.0f / 255.0f), s * (97.0f / 255.0f), C_DIM);
    cv_rect(map_x(cur.p[P_X]) - 2, map_y(cur.p[P_Y]) - 2, 5, 5, C_GRAY);
    for (i = 0; i < 24u; i++) {
        const uint32_t k = (at + i) % 24u;
        if (trail[k].x)
            cv_rect(trail[k].x - 1, trail[k].y - 1, 3, 3, blend(C_BLACK, C_HI, (int32_t)(i * 32u / 23u)));
    }
}
static void v_rhythm(void)
{
    const uint32_t mode = cur.p[P_RHYTHM], n = mode == RHY_EUCLID ? cur.p[P_STEPS] : 16u;
    const int playing = pl_gated(&eng) != 0;
    uint32_t i;
    char t[24];
    if (mode == RHY_FREE) {
        cv_text(8, 40, &FONT_M, "FREE", C_WHITE);
        pl_param_text(&cur, P_RATE, t);
        put(t + (int32_t)len_of(t), " GRAINS");
        cv_text(8, 70, &FONT_B, t, C_HI);
    } else {
        const int32_t w = 224 / (int32_t)(n > 8u ? 8u : n);
        for (i = 0; i < n; i++) {
            const int32_t x = 8 + (int32_t)(i % 8u) * w, y = 18 + (int32_t)(i / 8u) * 49;
            const int hit = mode == RHY_GRID || pl_euclid(i, n, cur.p[P_HITS], cur.p[P_ROTATE]), first = mode == RHY_GRID ? i % 4u == 0u : i == 0u, now = playing && eng.beat == i;
            const int32_t h = first || !cur.p[P_ACCENT] ? 42 : 42 - (int32_t)cur.p[P_ACCENT] * 24 / 100;
            cv_rect(x, y, w - 3, 42, C_LINE);
            if (hit)
                cv_rect(x, y + 42 - h, w - 3, h, now ? C_WHITE : C_HI);
            if (now)
                frame(x, y, w - 3, 42, C_WHITE);
        }
    }
    if (eng.ck_n && eng.frames - eng.ck_last < (uint32_t)PL_SR) {
        put(put_n(put(t, "MIDI CLOCK "), (int32_t)(eng.bpm + 0.5f)), " BPM");
        cv_text(234 - text_w(&FONT_T, t), 1, &FONT_T, t, C_HI);
    }
}
static void v_pitch(void)                /* an octave of keys, the scale's lit */
{
    static const uint8_t W[7] = {0, 2, 4, 5, 7, 9, 11}, B[5] = {1, 3, 6, 8, 10}, BX[5] = {0, 1, 3, 4, 5};
    const uint32_t m = SCALES[cur.p[P_SCALE] % PL_SCALES].notes, key = cur.p[P_KEY];
    uint32_t i;
    char t[32], *p;
    for (i = 0; i < 7u; i++) {
        const int on = (int)(m >> ((W[i] + 12u - key) % 12u) & 1u);
        cv_rect(8 + (int32_t)i * 32, 18, 30, 78, on ? C_HI : C_LINE);
        if (W[i] == key && cur.p[P_SCALE])
            mark(23 + (int32_t)i * 32, 86, 4, ENG_FM, C_BLACK);
    }
    for (i = 0; i < 5u; i++) {
        const int on = (int)(m >> ((B[i] + 12u - key) % 12u) & 1u);
        const int32_t x = 8 + (int32_t)BX[i] * 32 + 21;
        cv_rect(x - 2, 18, 24, 50, C_BLACK), cv_rect(x, 18, 20, 48, on ? C_HI : C_DIM);
        if (B[i] == key && cur.p[P_SCALE])
            mark(x + 10, 56, 4, ENG_FM, C_BLACK);
    }
    p = put(t, "GRAINS LEAP  ");
    pl_param_text(&cur, P_SPREAD, p);
    cv_text(8, 102, &FONT_S, t, cur.p[P_SPREAD] ? C_WHITE : C_GRAY);
}
static void v_fx(void)
{
    int32_t i, was = 65;
    cv_rect(8, 65, 224, 1, C_LINE);
    for (i = 0; i < 112; i++) {
        const int32_t y = 65 - (int32_t)(fm_clampf((eng.l[i] + eng.r[i]) * 0.9f, -1.0f, 1.0f) * 48.0f);
        cv_line(8 + (i ? i - 1 : 0) * 2, i ? was : y, 8 + i * 2, y, C_HI);
        was = y;
    }
}
/* a chord's name as it sounds: G, Am, Bdim, C5. The note large; what follows it in FONT_B, which has small letters */
static void chord_name(uint32_t deg, char *t, char *q)
{
    *q = 0;
    const uint32_t m = pl_prog_scale(&cur, eng.minor), r = pl_degree(m, deg), third = pl_degree(m, deg + 2u) - r, fifth = pl_degree(m, deg + 4u) - r;
    put(t, PL_NOTE[(eng.home + r + cur.p[P_SHIFT]) % 12u]);
    if (cur.p[P_CHORD] == CH_FIFTH) put(q, "5");
    else if (cur.p[P_CHORD] == CH_SUS) put(q, "sus");
    else if (third < 4u) put(q, fifth < 7u ? "dim" : "m");
    else if (fifth > 7u) put(q, "+");
}
static void draw_chord(int32_t x, int32_t y, int32_t w, const felucca_font_t *f, int32_t low, uint32_t deg, uint16_t col)
{
    char t[4], q[4];
    chord_name(deg, t, q);
    if (text_w(f, t) + 2 + text_w(&FONT_B, q) > w)
        f = &FONT_B, y += low, low = 0;
    cv_text(x, y, f, t, col);
    cv_text(x + text_w(f, t) + (f == &FONT_B ? 0 : 2), y + low, &FONT_B, q, col);
}
static void chord_boxes(uint32_t n, int32_t now, int32_t sel, float at)
{
    const uint32_t wide = n < 4u ? n : 4u, rows = (n + 3u) / 4u;
    uint32_t i;
    for (i = 0; i < n; i++) {
        const int32_t w = 224 / (int32_t)wide, h = 88 / (int32_t)rows, x = 8 + (int32_t)(i % 4u) * w, y = 16 + (int32_t)(i / 4u) * h;
        const int lit = (int32_t)i == now;
        cv_rect(x, y, w - 3, h - 3, lit ? C_DIM : C_LINE);
        draw_chord(x + 4, y + (h - (rows == 1u ? 26 : 16)) / 2, w - 9, rows == 1u ? &FONT_M : &FONT_B, rows == 1u ? 6 : 0, ui.page == PG_MINE ? cur.p[P_MINE1 + i] - 1u : pl_prog_degree(&cur, i), lit ? C_WHITE : C_HI);
        if (lit)
            cv_rect(x, y + h - 6, (int32_t)((float)(w - 3) * at), 3, C_WHITE);
        if (sel < 0 ? lit : (int32_t)i == sel)
            frame(x, y, w - 3, h - 3, C_WHITE);
    }
}
static void v_mine(void)                 /* the progression you write */
{
    const int playing = pl_gated(&eng) && eng.prog && cur.p[P_PROG] == PROG_MINE;
    if (ui.rec) {
        const char *s = ui.rec_n ? "REC: PLAY THE NEXT" : "REC: PLAY HOME";
        cv_text(232 - text_w(&FONT_T, s), 0, &FONT_T, s, C_WHITE);
        if (!ui.rec_n)
            return;
    }
    chord_boxes(cur.p[P_MINE], playing ? eng.pg_i : -1, ui.mine < cur.p[P_MINE] ? ui.mine : cur.p[P_MINE] - 1, fm_clampf(eng.pg_pos / (float)(48u << cur.p[P_EACH]), 0.0f, 1.0f));
}
static void v_chords(void)               /* the progression, the chord now lit and filling as its time goes */
{
    const uint32_t n = pl_prog_len(&cur);
    const int playing = pl_gated(&eng) && eng.prog;
    const float at = fm_clampf(eng.pg_pos / (float)(48u << cur.p[P_EACH]), 0.0f, 1.0f);
    if (cur.p[P_PROG] == PROG_OFF) {
        cv_text(8, 30, &FONT_M, "OFF", C_GRAY);
        wrap(8, 62, 224, &FONT_XS, 14, 2, "KNOB 1 chooses a progression. Then hold one key, or press PLAY.", C_GRAY);
        return;
    }
    if (!n) {                            /* DRIFT: it decides as it goes */
        cv_rect(8, 18, 224, 84, C_LINE);
        cv_rect(8, 96, (int32_t)(playing ? 224.0f * at : 0.0f), 6, C_HI);
        draw_chord(20, 40, 200, &FONT_L, 13, eng.pg_deg, playing ? C_WHITE : C_GRAY);
        return;
    }
    chord_boxes(n, playing ? eng.pg_i : -1, -1, at);
}
static void v_levels(void)               /* how loud it is, and what the compressor and the limiter do about it */
{
    static const char *const N[3] = {"OUT", "COMPRESSOR", "LIMITER"};
    const float db[3] = {6.02f * fm_log2f(eng.peak + 1e-4f), 6.02f * fm_log2f(eng.squeeze + 1e-4f), 6.02f * fm_log2f(eng.held_back + 1e-4f)};
    uint32_t i;
    char t[16];
    for (i = 0; i < 3u; i++) {
        const int32_t y = 16 + (int32_t)i * 33, d = (int32_t)(db[i] < 0.0f ? db[i] - 0.5f : db[i] + 0.5f);
        cv_text(8, y, &FONT_T, N[i], C_GRAY);
        if (i == 2u && !d) put(t, "READY");             /* (always on: nothing to catch just now) */
        else if (i == 1u && !cur.p[P_COMPRESS]) put(t, "OFF");
        else if (i && !d) put(t, "0 DB");
        else put(put_n(d > 0 ? put(t, "+") : t, d < -60 ? -60 : d), " DB");
        cv_text(232 - text_w(&FONT_T, t), y, &FONT_T, t, C_WHITE);
        cv_rect(8, y + 13, 224, 12, C_LINE);
        if (!i) {                        /* from -48 dB */
            cv_rect(8, y + 13, (int32_t)(fm_clampf((db[0] + 48.0f) * (1.0f / 48.0f), 0.0f, 1.0f) * 224.0f), 12, C_HI);
        } else {                         /* up is right of the middle, down is left: 15 dB each way */
            const int32_t w = (int32_t)(fm_clampf(db[i] * (1.0f / 15.0f), -1.0f, 1.0f) * 112.0f);
            cv_rect(w < 0 ? 120 + w : 120, y + 13, w < 0 ? -w : w, 12, C_HI);
            cv_rect(120, y + 11, 1, 16, C_GRAY);
        }
    }
}
static void v_fade(void)                 /* a note's loudness: up, held, let go; and the four notes as they are now */
{
    const int32_t a = 2 + (int32_t)cur.p[P_ATTACK] * 78 / 127, rel = 4 + (int32_t)cur.p[P_RELEASE] * 86 / 127, off = a + 44;
    int32_t i;
    for (i = 0; i < 188; i++) {
        const float x = (float)i / (float)a, d = (float)(i - off) / (float)rel;
        const int32_t h = (int32_t)(68.0f * (i < a ? x * x : i < off ? 1.0f : d < 1.0f ? fm_expf(-4.0f * d) * (1.0f - d) : 0.0f));
        cv_rect(8 + i, 88 - h, 1, h, C_LINE), cv_rect(8 + i, 88 - h, 1, 2, C_HI);
    }
    cv_rect(8 + off, 16, 1, 72, C_DIM);
    cv_text(12 + off, 14, &FONT_T, "LET GO", C_GRAY);
    for (i = 0; i < (int32_t)PL_NOTES; i++) {
        const int32_t x = 204 + i * 8, h = (int32_t)(fm_sqrtf(fm_clampf(eng.n[i].amp, 0.0f, 1.0f)) * 68.0f);
        cv_rect(x, 20, 5, 68, C_LINE), cv_rect(x, 88 - h, 5, h, eng.n[i].gate ? C_WHITE : C_HI);
    }
    cv_rect(8, 88, 188, 1, C_GRAY);
}
static const char *const ENG_NAME[PL_ENGINES] = {"FM", "WAVETABLE", "PLUCK", "NOISE", "VOICE"};
static const char *const ENG_SAYS[PL_ENGINES] = {"METAL, BELLS, BASS", "THE SHAPES YOU LIGHT", "STRINGS, WOOD, SNARES", "BREATH, HISS, CRUNCH", "VOWELS"};
static void v_engines(void)
{
    uint32_t i;
    for (i = 0; i < PL_ENGINES; i++) {
        const int32_t y = 13 + (int32_t)i * 21;
        const int on = (int)(cur.p[P_ENGINES] >> i & 1u);
        cv_rect(6, y, 228, 20, i == ui.engine ? C_LINE : C_BLACK);
        if (i == ui.engine)
            frame(6, y, 228, 20, C_WHITE);
        mark(20, y + 10, 4, i, on ? th_eng[i] : C_DIM);
        cv_text(34, y + 2, &FONT_B, ENG_NAME[i], on ? C_WHITE : C_GRAY);
        cv_text(119, y + 5, &FONT_T, ENG_SAYS[i], C_GRAY);
        cv_text(228 - text_w(&FONT_T, on ? "ON" : "OFF"), y + 5, &FONT_T, on ? "ON" : "OFF", on ? C_HI : C_GRAY);
    }
}
static int wave_lit(uint32_t w) { return cur.waves[w >> 3] >> (w & 7u) & 1u; }
static void v_waves(void)                /* families in rows of eight, three rows in sight */
{
    const int32_t fam = ui.wave >> 3, from = clamp(fam - 1, 0, 13);
    int32_t r, c, i;
    for (r = 0; r < 3; r++) {
        const int32_t f = from + r, y = 13 + r * 35;
        cv_text(6, y, &FONT_T, pl_wave_family((uint32_t)f), f == fam ? C_WHITE : C_GRAY);
        for (c = 0; c < 8; c++) {
            const uint32_t w = (uint32_t)(f * 8 + c);
            const int8_t *pic = pl_wave_pic(w);
            const int lit = wave_lit(w), me = w == ui.wave;
            const int32_t x = 5 + c * 29;
            const uint16_t col = lit ? th_eng[ENG_WAVE] : C_DIM;
            int32_t was = 0, pk = 1;
            for (i = 0; i < 23; i++)
                pk = pic[i * 11] > pk ? pic[i * 11] : -pic[i * 11] > pk ? -pic[i * 11] : pk;
            cv_rect(x, y + 11, 27, 21, lit ? C_LINE : C_BLACK);
            frame(x, y + 11, 27, 21, me ? C_WHITE : C_LINE);
            for (i = 0; i < 23; i++) {
                const int32_t v = y + 21 - pic[i * 11] * 8 / pk;
                cv_line(x + 2 + (i ? i - 1 : 0), i ? was : v, x + 2 + i, v, me && lit ? C_WHITE : col);
                was = v;
            }
        }
    }
}
static void glo_value(uint32_t g, int32_t v, char *t)    /* how a setting reads at v */
{
    static const char *const SCR[3] = {"AUTO", "SAFE 12 MHZ", "FAST"};
    switch (g) {
    case G_THEME: put(t, THEMES[(uint32_t)v % NTHEMES].name); break;
    case G_LARGE: case G_LOWMO: put(t, v ? "ON" : "OFF"); break;
    case G_CH: if (v) put_n(t, v); else put(t, "ALL"); break;
    case G_TUNE: put(put_n(v > 0 ? put(t, "+") : t, v), " CENTS"); break;
    default: put(t, SCR[(uint32_t)v % 3u]); break;
    }
}
static void glo_text(uint32_t g, char *t) { glo_value(g, glo_get(g), t); }
static void v_glo(void)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < G_N; i++) {
        const int32_t y = 1 + (int32_t)i * 19;
        if (i == ui.glo)
            cv_rect(4, y - 1, 232, 19, C_LINE);
        glo_text(i, t);
        cv_text(10, y, &FONT_S, G_NAME[i], i == ui.glo ? C_WHITE : C_GRAY);
        cv_text(230 - text_w(&FONT_S, t), y, &FONT_S, t, i == ui.glo ? C_HI : C_GRAY);
    }
}
static void v_save(void)
{
    char t[8];
    uint32_t i;
    slot_name(PL_NSCENES + ui.slot_to, t);
    cv_text(8, 4, &FONT_T, "KEEP THIS SCENE AS", C_GRAY);
    cv_text(8, 18, &FONT_M, t, C_HI);
    cv_text(60, 22, &FONT_B, user[ui.slot_to].name, C_GRAY);
    for (i = 0; i < PL_NAME - 1u; i++) {
        const int32_t x = 6 + (int32_t)i * 17;
        const char c[2] = {ui.name[i] ? ui.name[i] : ' ', 0};
        cv_rect(x, 56, 16, 26, i == ui.name_pos ? C_DIM : C_LINE);
        cv_text(x + 3, 61, &FONT_B, c, C_WHITE);
    }
}
static const char *const PAGE[NPAGES] = {"", "GRAIN", "MOVEMENT", "RHYTHM", "PATTERN", "NOTES", "EFFECTS", "ENGINES", "WAVETABLES", "", "CHORDS", "LEVELS + ECHO TIME", "FADES", "YOUR CHORDS"};
static const char *const WORDS[NPAGES] = {"", "How grains die away, and the loop changes. ENV again: a note's own fades.",
    "PRESETS chooses this from any page. The square is where you put the cursor.", "When grains come. ARP again: the pattern, then the chords.",
    "EUCLID's pattern. ARP again for the chords.", "Keeps notes in a key, and lets grains leap about in it. With LOOP that makes a tune.",
    "Each is off at 0. They come in this order. FX again: the levels.", "KNOB 1 which, KNOB 2 on or off. EDIT again: the wavetables.",
    "The WAVETABLE grains use the lit ones. All 128 are on board.", "",
    "Hold one key: it is home, and the chords follow. ARP again for the tempo.", "How loud, how even, and when the echo comes. FX again for the effects.",
    "How a note begins, and how it ends. ENV again for the grains.",
    "KNOB 1 which chord, KNOB 2 its step. Or press REC and play them, home first."};
static const char *const PICK_SAYS[PICKS] = {"LOOP: eight grains, over and over. Now and then one changes. REC deals new ones.",
    "CHAIN: each grain is chosen to sound like the one before it.", "SCATTER: any in the circle, the middle more often.",
    "SMOOTH: no grains. One steady voice a note glides over the map."};
static void page_body(void)
{
    if (ui.saving) { v_save(); return; }
    if (PAGE[ui.page][0])
        cv_text(6, 0, &FONT_T, PAGE[ui.page], C_HI);
    switch (ui.page) {
    case PG_MAP: v_map(); break;
    case PG_GRAIN: v_grain(); break;
    case PG_MOVE: v_move(); break;
    case PG_RHYTHM: case PG_PATTERN: v_rhythm(); break;
    case PG_PITCH: v_pitch(); break;
    case PG_FX: v_fx(); break;
    case PG_ENGINES: v_engines(); break;
    case PG_WAVES: v_waves(); break;
    case PG_CHORDS: v_chords(); break;
    case PG_LEVELS: v_levels(); break;
    case PG_FADE: v_fade(); break;
    case PG_MINE: v_mine(); break;
    default: v_glo(); break;
    }
}

/* ------------------------------------------------------- the foot, and zoom --- */
static void picture_cell(uint32_t i, const char **name, char *t)     /* the knobs of the pages that have pictures for parameters */
{
    static const char *const W[4] = {"ACROSS", "DOWN", "THIS ONE", "FAMILY"};
    t[0] = 0;
    *name = "";
    if (ui.page == PG_WAVES) {
        uint32_t k, n = 0;
        *name = W[i];
        for (k = 0; k < 8u; k++)
            n += (uint32_t)wave_lit((ui.wave & ~7u) + k);
        if (!i) put_n(t, (ui.wave & 7) + 1);
        else if (i == 1u) put(t, pl_wave_family(ui.wave >> 3));
        else if (i == 2u) put(t, wave_lit(ui.wave) ? "LIT" : "DARK");
        else put(put_n(t, (int32_t)n), " OF 8");
    } else if (ui.page == PG_ENGINES && i < 2u) {
        *name = i ? "SWITCH" : "WHICH";
        put(t, !i ? ENG_NAME[ui.engine] : cur.p[P_ENGINES] >> ui.engine & 1u ? "ON" : "OFF");
    } else if (ui.page == PG_MINE && !i) {
        *name = "WHICH";
        put_n(put(put_n(t, (ui.mine < cur.p[P_MINE] ? ui.mine : cur.p[P_MINE] - 1) + 1), " OF "), cur.p[P_MINE]);
    } else if (ui.page == PG_GLO && !i) {
        *name = "CHANGE";
        glo_text(ui.glo, t);
    }
}
static void cell(uint32_t i, const char **name, char *t, int32_t *id)
{
    *id = knob_param(i);
    if (*id == NONE) {
        picture_cell(i, name, t);
        return;
    }
    *name = PARAM[*id].name;
    pl_param_text(&cur, (uint32_t)*id, t);
}
static int plain_scale(int32_t id)       /* a number with a more and a less: it gets a bar */
{
    return id != P_KEY && id != P_SCALE && id != P_DIV && id != P_PROG && id != P_ECHOTIME && PARAM[id].max - PARAM[id].min > 4;
}
static void draw_foot(uint32_t now)
{
    uint32_t i;
    int32_t id;
    char t[24];
    const char *name;
    cv_begin(240, 48, C_BLACK);
    if (now < ui.big_until && ui.touched != NONE) {      /* the value just turned, large */
        id = ui.touched;
        cv_rect(0, 0, 240, 48, C_LINE);
        pl_param_text(&cur, (uint32_t)id, t);
        cv_text(8, 3, &FONT_T, PARAM[id].name, C_GRAY);
        cv_text(8, 14, &FONT_L, t, idle_why(id) ? C_GRAY : C_WHITE);
        if (idle_why(id))
            cv_text(232 - text_w(&FONT_T, idle_why(id)), 3, &FONT_T, idle_why(id), C_WHITE);
        if (plain_scale(id)) {
            const int32_t w = ((int32_t)cur.p[id] - PARAM[id].min) * 224 / (PARAM[id].max - PARAM[id].min);
            cv_rect(8, 45, 224, 2, C_DIM), cv_rect(8, 45, w, 2, C_HI);
        }
        strip(142);
        return;
    }
    for (i = 0; i < 4u && !ui.saving; i++) {
        const int32_t x = 3 + (int32_t)i * 59;
        cell(i, &name, t, &id);
        const int faint = id != NONE && idle_why(id) != 0;                   /* does nothing now: no box, no bar, gray */
        if (faint)
            frame(x, 2, 57, 44, C_LINE);
        else
            cv_rect(x, 2, 57, 44, C_LINE);
        cv_text(x + 2, 5, &FONT_T, name, C_GRAY);
        cv_text(x + 2, 18, text_w(&FONT_S, t) <= 53 ? &FONT_S : &FONT_T, t, faint ? C_GRAY : C_WHITE);
        if (id != NONE && plain_scale(id) && !faint) {
            const int32_t w = ((int32_t)cur.p[id] - PARAM[id].min) * 51 / (PARAM[id].max - PARAM[id].min);
            cv_rect(x + 3, 40, 51, 2, C_DIM), cv_rect(x + 3, 40, w, 2, C_HI);
        }
    }
    strip(142);
}
static uint32_t machine(char *t)         /* the load, the cores, and fewer notes when it sheds */
{
    char *p = put_n(put(t, "CPU "), (int32_t)plat_cpu_pct());
    p = put(p, two_cores && plat_cpu2_on() ? "%  2 CORES" : "%  1 CORE");
    if (eng.cap < PL_NOTES)
        put(put_n(put(p, "  "), eng.cap), " NOTES");
    return len_of(t);
}
static void draw_words(void)             /* what was turned last, or what the page is for; and the status line */
{
    const int32_t id = ui.touched;
    char t[64], *p;
    cv_begin(240, 50, C_BLACK);
    wrap(6, 3, 228, &FONT_XS, 14, 2, id == P_PICK || (id == NONE && ui.page == PG_MAP) ? PICK_SAYS[cur.p[P_PICK] % PICKS] : id != NONE && PARAM[id].help[0] ? PARAM[id].help : WORDS[ui.page],
         id != NONE ? C_WHITE : C_GRAY);
    p = put_n(put(t, set.octave > 0 ? "OCT +" : "OCT "), set.octave);
    p = put_n(put(p, "  NOTES "), (int32_t)pl_gated(&eng));
    machine(put(p, "  "));
    cv_text(6, 37, &FONT_T, t, C_GRAY);
    if (ui.play || ui.latch)
        cv_text(234 - text_w(&FONT_T, ui.play ? "PLAYING" : "LATCH"), 37, &FONT_T, ui.play ? "PLAYING" : "LATCH", C_HI);
    strip(190);
}
static void draw_below(void)             /* the settings and the save page have no knobs to show: words in their place */
{
    char t[64];
    cv_begin(240, 98, C_BLACK);
    if (ui.saving) {
        wrap(8, 4, 224, &FONT_XS, 14, 6, "SELECT: which place. KNOB 1: which letter. KNOB 2: change it. SAVE again keeps it, HOME leaves. "
             "It plays from memory at once. The lasting copy is written when the sound stops.", C_GRAY);
    } else {
        wrap(8, 6, 224, &FONT_XS, 14, 3, G_HELP[ui.glo], C_WHITE);
        cv_text(8, 60, &FONT_T, "SELECT: WHICH   KNOB 1: CHANGE IT", C_GRAY);
        machine(put(t, "PLEROMA " APP_VERSION "   "));
        cv_text(8, 85, &FONT_T, t, C_GRAY);
    }
    strip(142);
}
static void draw_zoom(void)              /* the page as four rows, as large as each will go */
{
    static const felucca_font_t *const F[3] = {&FONT_L, &FONT_M, &FONT_B};
    uint32_t i, k;
    int32_t id;
    char t[24];
    const char *name;
    for (i = 0; i < 4u; i++) {
        cv_begin(240, 54, C_BLACK);
        cell(i, &name, t, &id);
        cv_rect(0, 52, 240, 1, C_LINE);
        cv_text(8, 2, &FONT_S, name, id != NONE && id == ui.touched ? C_HI : C_GRAY);
        for (k = 0; k < 2u && text_w(F[k], t) > 226; k++)
            ;
        cv_text(8, 18, F[k], t, C_WHITE);
        strip(24u + i * 54u);
    }
}

static void draw(uint32_t now)
{
    char t[24];
    static uint8_t was;
    const uint8_t layout = (uint8_t)(ui.saving || ui.page == PG_GLO);
    const int large = (ui.zoom || set.large) && !ui.saving && ui.page != PG_WAVES && ui.page != PG_GLO;
    if (was != (layout | large << 1)) {  /* the strips lie elsewhere now */
        was = (uint8_t)(layout | large << 1);
        strips_forget();
    }
    glow_tick();
    cv_begin(240, 24, C_BLACK);
    if (ui.msg_until) {
        cv_text(6, 0, &FONT_T, ui.msg[0], C_WHITE);
        cv_text(6, 12, &FONT_T, ui.msg[1], C_HI);
    } else {
        slot_name(set.slot, t);
        cv_text(6, 4, &FONT_B, t, C_GRAY);
        cv_text(38, 4, &FONT_B, large && ui.page != PG_MAP ? PAGE[ui.page] : cur.name, C_WHITE);
        if (sv.want >> OBJ_SCENES & 1u)
            put(t, "KEPT");
        else
            put(t, ui.compare ? "A" : edited() ? "EDITED" : "");
        if (t[0]) {
            const int32_t w = text_w(&FONT_T, t) + 6;
            cv_rect(206 - w, 5, w, 13, C_LINE);
            cv_text(209 - w, 6, &FONT_T, t, C_WHITE);
        }
        {
            const int32_t raw = plat_battery_raw(), bars = plat_battery(), pc = clamp(raw > 0 ? (raw - 501) * 100 / 90 : bars * 33, 0, 100);
            if (bars >= 0) {
                frame(212, 6, 20, 11, C_GRAY);
                cv_rect(232, 9, 2, 5, C_GRAY);
                cv_rect(214, 8, 16 * (bars > 3 ? 100 : pc) / 100, 7, C_HI);
            }
        }
    }
    strip(0);
    if (large) {
        draw_zoom();
        return;
    }
    cv_begin(240, PIC_H, C_BLACK);
    page_body();
    strip(24);
    if (layout) {
        draw_below();
        return;
    }
    draw_foot(now);
    draw_words();
}
