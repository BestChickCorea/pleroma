/* SPDX-License-Identifier: MPL-2.0 */
/* The engine's tests, on a computer. tests/engine/run.sh runs them; with a folder as argument it leaves WAVs there. */
#define PL_TOOLS
#include "../../app/dsp/pl_engine.c"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static pl_t e, e2;
static pl_mem_t m, m2;
static int bad, done;
#define OK(c, ...) do { done++; if (!(c)) { bad++; printf("  FAIL: "); printf(__VA_ARGS__); puts(""); } } while (0)

static void plain(void)                  /* no effects, one steady place */
{
    pl_init(&e, &m);
    e.s.p[P_ECHO] = e.s.p[P_SPACE] = e.s.p[P_DRIVE] = e.s.p[P_CRUSH] = e.s.p[P_SPREAD] = e.s.p[P_SCALE] = 0;
    e.s.p[P_LEVEL] = 60;
}
static double pitch(const float *x, double hz)           /* by autocorrelation near hz */
{
    double best = -1, at = 0, r[3];
    int l, lo = (int)(PL_SR / hz * .9), hi = (int)(PL_SR / hz * 1.1) + 2, i, k;
    for (l = lo; l < hi; l++) {
        double s = 0;
        for (i = 3000; i < 15000; i++) s += x[i] * x[i + l];
        if (s > best) best = s, at = l;
    }
    for (k = 0; k < 3; k++)
        for (r[k] = 0, i = 3000; i < 15000; i++) r[k] += x[i] * x[i + (int)at + k - 1];
    at += (r[0] - r[2]) / (2 * (r[0] - 2 * r[1] + r[2]));
    return 1200 * log2(PL_SR / at / hz);
}
static void wav(const char *dir, const char *name, const float *lr, uint32_t n)
{
    char path[300];
    uint32_t h[11] = {0x46464952, 36 + n * 4, 0x45564157, 0x20746D66, 16, 0x20001, 44118, 44118 * 4, 0x100004, 0x61746164, n * 4}, i;
    FILE *f;
    snprintf(path, sizeof path, "%s/%s.wav", dir, name);
    if (!(f = fopen(path, "wb"))) return;
    fwrite(h, 4, 11, f);
    for (i = 0; i < n * 2; i++) { int16_t s = (int16_t)(lr[i] * 32000); fwrite(&s, 2, 1, f); }
    fclose(f);
}
int main(int argc, char **argv)
{
    static float x[1 << 16], lr[44118 * 2 * 9];
    uint32_t i, k, t, s;
    /* pitch: every engine that has one */
    for (k = 0; k < 5; k++) {
        static const double HZ[4] = {110, 261.63, 523.25, 1046.5};
        if (k == ENG_NOISE) continue;
        for (t = 0; t < 4; t++) {
            micro_patch_t p = {0, 0, (uint8_t)k, 100, 60, 20, 20, 1, 0, 255, 230, 28};
            double c;
            pl_init(&e, &m);
            pl_render_patch(&e, &p, (float)HZ[t], 5, 1, x, 1 << 15);
            c = pitch(x, HZ[t]);
            OK(fabs(c) < 3, "engine %u at %.0f Hz is %.1f cents out", k, HZ[t], c);
        }
    }
    /* every patch, over the keyboard: it sounds, within bounds, and nothing jumps when it begins */
    for (k = 0; k < 256; k++)
        for (t = 24; t <= 108; t += 12) {
            float pk = 0, first;
            pl_render_patch(&e, &corpus[k], 440 * powf(2, ((float)t - 69) / 12), .1f, .5f, x, 4096);
            for (i = 0; i < 4096; i++) { if (!(fabsf(x[i]) < 20)) break; pk = fmaxf(pk, fabsf(x[i])); }
            first = fabsf(x[0]);
            OK(i == 4096 && pk > (t < 96 ? .01f : .001f), "patch %u note %u: peak %g at %u", k, t, pk, i);
            OK(first < .02f, "patch %u note %u begins at %g", k, t, first);
        }
    /* the grain rate is what it says, over the range, and in the grid */
    for (k = 0; k <= 127; k += 21) {
        plain();
        e.s.p[P_RATE] = (uint8_t)k;
        pl_note_on(&e, 60);
        for (i = 0; i < 3446 * 2; i++) pl_block(&e);     /* 20 s */
        OK(fabs(e.hits / 20.0 - pl_free_rate(k)) < .1, "rate %u: %.2f a second, not %.2f", k, e.hits / 20.0, pl_free_rate(k));
    }
    for (k = 0; k < 9; k++) {
        plain();
        e.s.p[P_RHYTHM] = RHY_GRID, e.s.p[P_DIV] = (uint8_t)k, e.s.p[P_SWING] = 80;
        pl_note_on(&e, 60);
        for (i = 0; i < 3446 * 2; i++) pl_block(&e);
        OK(fabs(e.hits / 20.0 - pl_rate(&e.s, 120)) < .1, "grid %u: %.2f, not %.2f", k, e.hits / 20.0, pl_rate(&e.s, 120));
    }
    /* Euclid: the right number of hits, as even as can be, and the known ones */
    for (s = 1; s <= 16; s++)
        for (k = 1; k <= s; k++)
            for (t = 0; t < 16; t += 5) {
                int n = 0, last = -1, lo = 99, hi = 0, first = -1;
                for (i = 0; i < s; i++)
                    if (pl_euclid(i, s, k, t)) {
                        if (last >= 0) { int g = (int)i - last; lo = g < lo ? g : lo; hi = g > hi ? g : hi; }
                        else first = (int)i;
                        last = (int)i, n++;
                    }
                if (n) { int g = first + (int)s - last; lo = g < lo ? g : lo; hi = g > hi ? g : hi; }
                OK(n == (int)k && hi - lo <= 1, "euclid %u of %u turned %u: %d hits, gaps %d to %d", k, s, t, n, lo, hi);
            }
    OK(pl_euclid(0, 8, 3, 0) && pl_euclid(3, 8, 3, 0) && pl_euclid(6, 8, 3, 0), "3 in 8 is the tresillo");
    /* the scale: every note lands on it, by the shortest way */
    plain();
    for (s = 0; s < PL_SCALES; s++)
        for (k = 0; k < 12; k++)
            for (t = 12; t <= 108; t++) {
                uint32_t q;
                e.s.p[P_SCALE] = (uint8_t)s, e.s.p[P_KEY] = (uint8_t)k;
                q = pl_quantize(&e.s, t);
                OK(SCALES[s].notes >> ((q + 144 - k) % 12) & 1 && abs((int)q - (int)t) <= 5, "scale %u key %u: %u to %u", s, k, t, q);
                q = grain_note(&e, t, t * 2);
                e.s.p[P_SPREAD] = 24;
                q = grain_note(&e, t, t * 2);
                OK(!s || SCALES[s].notes >> ((q + 144 - k) % 12) & 1, "spread leaves the scale");
                e.s.p[P_SPREAD] = 0;
            }
    /* picking: only from lit engines, only from the circle; 0 is the nearest; the loop repeats */
    for (k = PICK_LOOP; k <= PICK_SCATTER; k++) {
        uint32_t seen = 0, uniq = 0;
        uint8_t was[256] = {0};
        plain();
        e.s.p[P_PICK] = (uint8_t)k, e.s.p[P_SCATTER] = 50, e.s.p[P_ENGINES] = 0x0B, e.s.p[P_CHANGE] = 0, e.s.p[P_RATE] = 127;
        pl_note_on(&e, 60);
        for (i = 0; i < 3446; i++) {
            pl_block(&e);
            for (; seen < e.hits; seen++) {
                const micro_patch_t *p = &e.c[e.hit[seen % PL_HITS]];
                const float d = hypotf(p->x - e.cx, p->y - e.cy);
                if (!was[e.hit[seen % PL_HITS]]++) uniq++;
                OK(0x0B >> p->engine & 1 && d < (k == PICK_LOOP ? 85 : 51), "pick %u: engine %u, %.0f away", k, p->engine, d);
            }
        }
        OK(k == PICK_LOOP ? uniq <= PL_LOOP : uniq > 6, "pick %u used %u patches", k, uniq);
        plain();
        e.s.p[P_PICK] = (uint8_t)k, e.s.p[P_SCATTER] = 0, e.s.p[P_PRESS] = 0;
        pl_note_on(&e, 60);
        for (i = 0; i < 500; i++) pl_block(&e);
        for (uniq = 1; uniq < e.hits && uniq < PL_HITS; uniq++) OK(e.hit[uniq] == e.hit[0], "pick %u at scatter 0 wanders", k);
    }
    /* four notes and no more; the latch; every note ends; the flash may be written once it is quiet */
    plain();
    for (k = 50; k < 56; k++) pl_note_on(&e, k);
    OK(pl_gated(&e) == 4, "%u notes of 6", pl_gated(&e));
    for (k = 50; k < 56; k++) pl_note_off(&e, k);
    OK(pl_gated(&e) == 0, "notes hang");
    e.latch = 1;
    pl_note_on(&e, 60); pl_note_on(&e, 64); pl_note_off(&e, 60); pl_note_off(&e, 64);
    for (i = 0; i < 300; i++) pl_block(&e);
    OK(pl_gated(&e) == 2 && !pl_quiet(&e), "the latch lets go");
    pl_note_on(&e, 55); pl_note_off(&e, 55);
    OK(pl_gated(&e) == 1, "a new latched chord keeps the old one: %u", pl_gated(&e));
    e.latch = 0;
    for (i = 0; i < 700; i++) pl_block(&e);
    OK(pl_gated(&e) == 0 && pl_quiet(&e), "not quiet after the latch");
    /* overload: fewer notes, and all four again after a rest */
    for (k = 50; k < 54; k++) pl_note_on(&e, k);
    e.shed = 1; pl_block(&e); e.shed = 1; pl_block(&e);
    OK(pl_gated(&e) == 2 && e.cap == 2, "shedding left %u", pl_gated(&e));
    pl_all_off(&e);
    for (i = 0; i < 700; i++) pl_block(&e);
    OK(e.cap == 4, "the notes don't come back");
    /* a MIDI clock takes over the tempo, and hands it back */
    plain();
    for (i = 0, t = 0; i < 3446; i++) {
        while (t * (60.0 / 90 / 24) < i * (128 / 44117.647)) pl_midi_clock(&e, 0xF8), t++;
        pl_block(&e);
    }
    OK(fabsf(e.bpm - 90) < 1, "the clock says 90, the engine %.1f", e.bpm);
    for (i = 0; i < 700; i++) pl_block(&e);
    OK(e.bpm == 120, "the tempo stays at the clock's");
    /* one core or two: the same, whatever the order they run in */
    pl_init(&e, &m); pl_init(&e2, &m2);
    for (k = 0; k < 16; k++) {
        scene_t sc;
        pl_scene_factory(k, &sc);
        OK(pl_scene_valid(&sc), "scene %u is not valid", k);
        pl_post_scene(&e, &sc); pl_post_scene(&e2, &sc);
        for (i = 0; i < 400; i++) {
            if (i % 90 == 3) for (t = 0; t < 4; t++) pl_post_note(&e, 48 + t * 5 + i / 90, 100), pl_post_note(&e2, 48 + t * 5 + i / 90, 100);
            if (i % 90 == 70) for (t = 0; t < 4; t++) pl_post_note(&e, 48 + t * 5 + i / 90, 0), pl_post_note(&e2, 48 + t * 5 + i / 90, 0);
            pl_block(&e);
            pl_begin(&e2); pl_voices(&e2, 1); pl_voices(&e2, 0); pl_end(&e2);
            OK(!memcmp(e.l, e2.l, sizeof e.l) && !memcmp(e.r, e2.r, sizeof e.r), "scene %u block %u differs between cores", k, i);
        }
    }
    /* each scene built in: sounds, not too loud or soft, no DC, and ends */
    printf("  %-14s  loudness  peak  grains\n", "scene");
    for (k = 0; k < 16; k++) {
        scene_t sc;
        double sq = 0, dc = 0;
        float pk = 0;
        uint32_t n = 0, from;
        pl_init(&e, &m);
        pl_scene_factory(k, &sc);
        pl_post_scene(&e, &sc);
        from = e.hits;
        for (i = 0; i < 344 * 8; i++) {
            if (i == 2) pl_post_note(&e, 48, 100), pl_post_note(&e, 55, 100), pl_post_note(&e, 63, 100);
            if (i == 344 * 6) pl_post_note(&e, 48, 0), pl_post_note(&e, 55, 0), pl_post_note(&e, 63, 0);
            pl_block(&e);
            for (t = 0; t < PL_BLOCK; t++) {
                lr[n * 2] = e.l[t], lr[n * 2 + 1] = e.r[t];
                if (i < 344 * 6) sq += e.l[t] * e.l[t] + e.r[t] * e.r[t];
                dc += e.l[t], pk = fmaxf(pk, fmaxf(fabsf(e.l[t]), fabsf(e.r[t])));
                n++;
            }
        }
        sq = 10 * log10(sq / (2.0 * 344 * 6 * 128));
        printf("  %-14s  %5.1f dB  %.2f  %u\n", sc.name, sq, pk, e.hits - from);
        OK(sq > -23 && sq < -12 && fabs(dc / n) < .002, "scene %s: %.1f dB, DC %g", sc.name, sq, dc / n);
        if (argc > 1) wav(argv[1], sc.name, lr, n);
        for (i = 0; i < 344 * 25; i++) pl_block(&e);
        OK(pl_quiet(&e), "scene %s never ends", sc.name);
    }
    /* chords: known ones, by name */
    plain();
    {
        uint8_t c[4];
        static const struct { uint8_t scale, minor, home, deg, kind, how, n, c[4]; } WANT[] = {
            {1, 0, 48, 0, CH_TRIAD, VO_BLOCK, 4, {48, 52, 55, 60}}, {1, 0, 48, 4, CH_SEVENTH, VO_BLOCK, 4, {55, 59, 62, 65}},     /* C; G7 */
            {2, 0, 48, 0, CH_NINTH, VO_BLOCK, 4, {48, 51, 58, 62}}, {2, 0, 45, 5, CH_TRIAD, VO_BLOCK, 4, {53, 57, 60, 65}},       /* Cm9; F in A minor */
            {0, 0, 48, 5, CH_TRIAD, VO_BLOCK, 4, {57, 60, 64, 69}}, {0, 1, 48, 5, CH_TRIAD, VO_BLOCK, 4, {56, 60, 63, 68}},       /* no scale: Am after C, Ab after Cm */
            {8, 0, 48, 3, CH_TRIAD, VO_BLOCK, 4, {53, 57, 60, 65}}, {1, 0, 48, 0, CH_SUS, VO_BLOCK, 4, {48, 53, 55, 60}},         /* F in C's major penta; Csus4 */
            {1, 0, 48, 4, CH_FIFTH, VO_BLOCK, 3, {55, 62, 67, 0}}, {1, 0, 48, 0, CH_TRIAD, VO_SMOOTH, 4, {48, 55, 60, 64}},
            {1, 0, 48, 4, CH_TRIAD, VO_SMOOTH, 4, {43, 55, 59, 62}}, {1, 0, 48, 0, CH_TRIAD, VO_WIDE, 4, {36, 55, 64, 72}}};
        for (k = 0; k < sizeof WANT / sizeof *WANT; k++) {
            e.s.p[P_SCALE] = WANT[k].scale, e.s.p[P_CHORD] = WANT[k].kind, e.s.p[P_VOICING] = WANT[k].how;
            i = pl_chord(&e.s, WANT[k].minor, WANT[k].home, WANT[k].deg, c);
            OK(i == WANT[k].n && !memcmp(c, WANT[k].c, i), "chord %u is %u %u %u %u", k, c[0], c[1], c[2], c[3]);
        }
        /* all of them: on the scale, in order, in range, and SMOOTH's upper notes move by an octave's worth at most */
        for (s = 0; s < PL_SCALES; s++) for (k = 0; k < CHORDS; k++) for (t = 0; t < VOICINGS; t++) for (i = 0; i < 128 * 7; i++) {
            const uint32_t home = i / 7, m = (e.s.p[P_SCALE] = (uint8_t)s, pl_prog_scale(&e.s, i & 1));
            uint32_t q, n, good = 1;
            e.s.p[P_CHORD] = (uint8_t)k, e.s.p[P_VOICING] = (uint8_t)t;
            n = pl_chord(&e.s, i & 1, home, i % 7, c);
            for (q = 0; q < n; q++) {
                good &= c[q] <= 120 && m >> ((c[q] + 120 - home % 12) % 12) & 1;
                if (q && home > 30 && home < 80) good &= c[q] > c[q - 1] && (t != VO_SMOOTH || (c[q] >= home + 7 && c[q] < home + 19));
            }
            OK(good && n == (k == CH_FIFTH ? 3u : 4u) && __builtin_popcount(m) == 7, "scale %u chord %u voicing %u home %u degree %u: %u %u %u %u", s, k, t, home, i % 7, c[0], c[1], c[2], c[3]);
        }
    }
    /* a progression: every chord as long as it says, changed exactly with the first grain of its bar, in every rhythm */
    for (k = 0; k < 9 * 6; k++) {
        const uint32_t div = k % 9, own = k / 9 & 1, rhy = k / 18;                 /* FREE, GRID, EUCLID */
        uint32_t was, chords = 0, wrong = 0, late = 0;
        double at = 0;
        plain();
        e.s.p[P_PROG] = 3, e.s.p[P_SCALE] = 1, e.s.p[P_EACH] = 1, e.s.p[P_TEMPO] = 150, e.s.p[P_RHYTHM] = (uint8_t)rhy, e.s.p[P_DIV] = (uint8_t)div;
        e.s.p[P_CLOCKS] = (uint8_t)own, e.s.p[P_STEPS] = 13, e.s.p[P_HITS] = 13, e.s.p[P_RATE] = 60, e.s.p[P_VOICING] = VO_BLOCK;
        pl_begin(&e), pl_note_on(&e, 48), pl_end(&e);
        OK(e.n[0].note == 48 && e.n[1].note == 52 && pl_gated(&e) == 4, "one key is no chord: %d %d", e.n[0].note, e.n[1].note);
        was = 0;
        for (i = 0; i < 3446 * 3; i++) {                                           /* 30 s: 37 chords of 0.8 s */
            static const uint8_t ROOT[4] = {48, 55, 57, 53};
            pl_block(&e);
            if (e.pg_i != was) {
                const double now = i * (128 / 44117.647);
                was = e.pg_i, chords++;
                if (fabs(now - at - .8) > .012) late++;
                at = now;
            }
            if (e.n[0].note != ROOT[e.pg_i]) wrong++;
            for (t = 0; t < PL_GRAINV; t++)                                        /* a grain begun in this block is the chord's now */
                if (e.v[t].on && e.v[t].n > 0 && e.v[t].n <= 4 && e.v[t].fade_d == 0.0f && rhy) {
                    const float hz = note_hz(&e, (uint32_t)e.n[t / 2].note);
                    if (fabsf(e.v[t].hz / hz - 1) > .001f) wrong++;
                }
        }
        OK(chords == 37 && !wrong && !late, "rhythm %u step %u own %u: %u chords, %u wrong, %u at the wrong time", rhy, div, own, chords, wrong, late);
    }
    /* its keys: the lowest is home, another moves it, all up ends it; the latch keeps it; off, the keys' own notes are back */
    plain();
    e.s.p[P_PROG] = 3, e.s.p[P_VOICING] = VO_BLOCK;
    pl_begin(&e);
    pl_note_on(&e, 63); pl_note_on(&e, 60); pl_note_on(&e, 67);
    OK(e.home == 60 && e.minor && e.n[1].note == 63, "a minor chord is not a minor home");
    pl_note_off(&e, 60); pl_block(&e); OK(e.home == 60, "home moves while the fingers lift");
    for (i = 0; i < 60; i++) pl_block(&e);
    OK(e.home == 63 && pl_gated(&e) == 4, "home does not move to the lowest key left");
    pl_note_off(&e, 63); pl_note_off(&e, 67); OK(!pl_gated(&e), "the chord hangs");
    e.latch = 1; pl_block(&e);
    pl_note_on(&e, 50); pl_note_on(&e, 53); pl_note_on(&e, 57); pl_note_off(&e, 50); pl_note_off(&e, 53); pl_note_off(&e, 57);
    for (i = 0; i < 900; i++) pl_block(&e);
    OK(pl_gated(&e) == 4 && e.home == 50, "the latch lets a progression go");
    pl_note_on(&e, 52); pl_note_off(&e, 52); OK(e.home == 52 && !e.minor && e.pg_i == 0 && pl_gated(&e) == 4, "a new latched key is not home");
    pl_note_on(&e, 50); pl_note_on(&e, 57); pl_note_off(&e, 50); pl_note_off(&e, 57);
    e.s.p[P_PROG] = 0; pl_block(&e); OK(pl_gated(&e) == 2 && e.n[0].note == 50 && e.n[1].note == 57, "off: %u notes, %d", pl_gated(&e), e.n[0].note);
    e.s.p[P_PROG] = PROG_DRIFT; e.s.p[P_EACH] = 0; pl_block(&e); OK(pl_gated(&e) == 4 && e.home == 50, "on again");
    for (t = i = 0; i < 344 * 60; i++) { pl_block(&e); t |= 1u << e.pg_deg; }
    OK(t == 63, "DRIFT plays %x: all but the seventh", t);
    e.shed = 1; pl_block(&e); pl_block(&e); OK(pl_gated(&e) == 3, "shedding a chord: %u", pl_gated(&e));
    e.latch = 0; for (i = 0; i < 700; i++) pl_block(&e);
    OK(!pl_gated(&e) && pl_quiet(&e), "a chord is left after the latch");
    /* any order of keys, latch, progressions, scenes: when every key is up and the latch off, nothing sounds */
    srand(5);
    plain();
    for (k = 0; k < 4000; k++) {
        const uint32_t w = (uint32_t)rand() % 12, q = 48 + (uint32_t)rand() % 8;
        if (w < 5) pl_note_on(&e, q);
        else if (w < 9) pl_note_off(&e, q);
        else if (w == 10) pl_pedal(&e, rand() % 2);
        else if (w == 9) e.latch = !e.latch, pl_block(&e);                       /* (a hand is slower than a block) */
        else e.s.p[P_PROG] = (uint8_t)(rand() % 2 * (rand() % PROGS)), e.s.p[P_CHORD] = (uint8_t)(rand() % CHORDS);
        for (i = 0; i < (uint32_t)rand() % 4; i++) pl_block(&e);
        if (k % 20 == 19) {
            for (t = 48; t < 56; t++) pl_note_off(&e, t);
            e.latch = 0; pl_pedal(&e, 0); pl_block(&e); pl_block(&e);
            OK(!pl_gated(&e) && !e.nsrc, "%u notes hang after %u turns", pl_gated(&e), k);
            if (k % 200 == 199) { for (i = 0; i < pl_release_s(e.s.p[P_RELEASE]) * 345 + 5; i++) pl_block(&e); OK(!pl_alive(&e), "a tail hangs"); e.s.p[P_RELEASE] = (uint8_t)(rand() % 90), e.s.p[P_ATTACK] = (uint8_t)(rand() % 90); }
        }
    }
    /* the limiter: never over its ceiling, whatever comes, and no change to what is under it. The compressor evens out */
    for (k = 0; k < 2; k++) {
        double quiet = 0, loud = 0, out = 0, in = 0;
        plain();
        for (i = 0; i < 2000; i++) {
            const float g = i < 1000 ? .06f : .6f;
            for (t = 0; t < PL_BLOCK; t++) x[t] = e.l[t] = e.r[t] = g * sinf((float)(i * PL_BLOCK + t) * .05f), in += i < 1000 && i > 500 ? x[t] * x[t] : 0;
            dynamics(&e, k ? .45f : 0);
            for (t = 0; t < PL_BLOCK; t++) *(i < 1000 ? &quiet : &loud) += i % 1000 > 500 ? e.l[t] * e.l[t] : 0;
        }
        out = 10 * log10(loud / quiet);
        OK(k ? out > 9 && out < 13 : fabs(out - 20) < .1 && fabs(quiet / in - 1) < .001, "20 dB come out as %.1f", out);
    }
    srand(9);
    plain();
    for (k = 0; k < 20000; k++) {                         /* noise, clicks and steps up to 40 dB over */
        const float g = rand() % 5 ? .3f : powf(10, (float)(rand() % 200) * .01f);
        float pk = 0;
        for (t = 0; t < PL_BLOCK; t++) e.l[t] = rand() % 40 ? 0 : g * ((float)(rand() % 2001) * .001f - 1), e.r[t] = g * sinf((float)t * .3f);
        dynamics(&e, (float)(k / 2000 % 11) * .09f);
        for (t = 0; t < PL_BLOCK; t++) pk = fmaxf(pk, fmaxf(fabsf(e.l[t]), fabsf(e.r[t])));
        OK(e.held_back <= e.lim + 1e-6f, "the meter misses a peak");
        OK(pk < CEIL + .0005f, "the limiter lets %.4f through", pk);
    }
    /* a scene as 0.2.1 stored it comes over whole, and a damaged one does not */
    {
        /* (F07 of 0.2.1, byte for byte) */
        static const uint8_t V1[SCENE_V1_SIZE] = {105, 95, 30, 50, 0, 0, 30, 45, 60, 4, 0, 60, 2, 104, 4, 0, 13, 5, 0, 50, 2, 4, 12, 24, 0, 0, 60, 50, 31, 127, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 0, 0, 0, 0, 0, 49, 51, 32, 77, 79, 79, 78, 83, 0, 0, 0, 0, 0, 0, 1, 0, 253, 169};
        uint8_t b[SCENE_V1_SIZE];
        scene_t now, f;
        pl_scene_factory(6, &f);
        OK(pl_scene_from_old(V1, SCENE_V1_SIZE, &now) && !memcmp(now.p, f.p, 30) && !memcmp(now.waves, f.waves, 16) && !memcmp(now.name, f.name, PL_NAME), "an old scene is not what it was");
        OK(now.p[P_COMPRESS] == 0 && now.p[P_PROG] == 0 && now.version == 3 && now.p[P_RELEASE] == 20 && now.p[P_ATTACK] == 0 && now.p[P_ECHOTIME] == 0, "an old scene has a new sound");
        for (i = 0; i < SCENE_V1_SIZE; i++) { memcpy(b, V1, sizeof b); b[i] ^= 4; OK(!pl_scene_from_old(b, SCENE_V1_SIZE, &now), "byte %u damaged, and taken", i); }
    }
    /* a note's fades: as long as they say, its grains going on to the end, in every way of picking and with either clock */
    for (k = 0; k < 4 * 2 * 3; k++) for (s = 0; s < 3; s++) {
        static const uint8_t A[3] = {40, 80, 110}, R[3] = {30, 70, 100};
        const float up = pl_attack_s(A[s]), down = pl_release_s(R[s]);
        uint32_t half = 0, full = 0, end = 0, hits;
        plain();
        e.s.p[P_PICK] = (uint8_t)(k % 4), e.s.p[P_CLOCKS] = (uint8_t)(k / 4 % 2), e.s.p[P_RHYTHM] = (uint8_t)(k / 8), e.s.p[P_RATE] = 60;
        e.s.p[P_ATTACK] = A[s], e.s.p[P_RELEASE] = R[s];
        pl_note_on(&e, 60);
        for (i = 1; !full && i < 9000; i++) { pl_block(&e); if (!half && e.n[0].amp >= .25f) half = i; if (e.n[0].amp >= 1) full = i; }
        OK(fabs(full * 128 / PL_SR - up) < .004 + up * .01 && fabs(half * 128 / PL_SR - up / 2) < .004 + up * .01, "attack %.3f s took %.3f, half %.3f", up, full * 128 / PL_SR, half * 128 / PL_SR);
        pl_note_off(&e, 60);
        OK(!pl_gated(&e) && pl_alive(&e) == 1 && !pl_quiet(&e), "a tail does not begin");
        hits = e.hits;
        for (i = 1; !end && i < 9000; i++) { pl_block(&e); if (!pl_alive(&e)) end = i; }
        OK(fabs(end * 128 / PL_SR - down) < .01 + down * .01, "release %.3f s took %.3f", down, end * 128 / PL_SR);
        OK(k % 4 == PICK_SMOOTH || down < .3f || (e.hits - hits) + 1 > down * (k / 8 == RHY_EUCLID ? 3 : 6), "its grains stop: %u in %.1f s", e.hits - hits, down);
        for (i = 0; i < 900; i++) pl_block(&e);
        OK(pl_quiet(&e), "not quiet after a release");
    }
    /* a chord lifted finger by finger dies away as it was; velocity, the pedal, the wheel and bend */
    plain();
    e.s.p[P_PROG] = 3, e.s.p[P_RELEASE] = 90, e.s.p[P_VOICING] = VO_BLOCK; pl_begin(&e);
    for (t = 48; t < 60; t += 4) pl_note_on(&e, t);
    for (i = 0; i < 50; i++) pl_block(&e);
    for (t = 48; t < 60; t += 4) { pl_note_off(&e, t); for (i = 0; i < 9; i++) pl_block(&e); }
    OK(!pl_gated(&e) && pl_alive(&e) == 4 && e.n[0].note == 48, "lifted, the chord moved to %d", e.n[0].note);
    for (k = 0; k < 3; k++) {
        float hard, soft_;
        plain();
        e.s.p[P_VELOCITY] = (uint8_t)(k * 50);
        pl_note_hit(&e, 60, 127), pl_note_hit(&e, 62, 20); for (i = 0; i < 50; i++) pl_block(&e);
        hard = e.n[0].ev[3], soft_ = e.n[1].ev[3];
        OK(fabsf(hard - (1 + k * .5f * .27f)) < .001f && fabsf(soft_ - (1 - k * .5f * .8f)) < .001f, "velocity %u %%: %.3f and %.3f", k * 50, hard, soft_);
    }
    for (k = 0; k < 2; k++) {                             /* the pedal, over plain notes and a progression */
        plain();
        e.s.p[P_PROG] = (uint8_t)(k * 3); pl_block(&e);
        pl_note_on(&e, 48); pl_pedal(&e, 1); pl_note_off(&e, 48); pl_note_on(&e, 55); pl_note_off(&e, 55);
        for (i = 0; i < 400; i++) pl_block(&e);
        OK(pl_gated(&e) == (k ? 4u : 2u) && (!k || e.home == 48), "the pedal holds %u", pl_gated(&e));
        pl_note_on(&e, 55); pl_pedal(&e, 0); pl_block(&e);
        OK(pl_gated(&e) == (k ? 4u : 1u), "pedal up, one key down: %u", pl_gated(&e));
        pl_note_off(&e, 55); for (i = 0; i < 400; i++) pl_block(&e);
        OK(!pl_alive(&e) && !e.kept[0] && !e.kept[1], "the pedal leaves something");
        pl_note_on(&e, 48); pl_pedal(&e, 1); pl_note_off(&e, 48); e.panic = 1; pl_block(&e); OK(!pl_gated(&e) && !e.pedal, "silence, and the pedal");
    }
    for (k = 0; k < 5; k++) {                             /* two semitones, on the notes already sounding, and back */
        plain();
        e.s.p[P_PICK] = k ? PICK_LOOP : PICK_SMOOTH, e.s.p[P_RATE] = 0, e.s.p[P_ENGINES] = k ? 1u << (k - 1) : 31;
        pl_note_on(&e, 60); for (i = 0; i < 20; i++) pl_block(&e);
        { const uint32_t v = k ? e.n[0].cur : PL_GRAINV; const float was = e.v[v].hz;
          pl_bend(&e, 2); for (i = 0; i < 30; i++) pl_block(&e);
          OK(fabsf(e.v[v].hz / was - 1.12246f) < .001f, "bent to %.4f", e.v[v].hz / was);
          pl_bend(&e, 0); for (i = 0; i < 30; i++) pl_block(&e);
          OK(e.bend == 0 && fabsf(e.v[v].hz / was - 1) < .001f, "and back to %.4f", e.v[v].hz / was); }
    }
    /* your own progression, and the steps of the scale played keys come to */
    plain();
    e.s.p[P_PROG] = PROG_MINE, e.s.p[P_EACH] = 0, e.s.p[P_MINE] = 3, e.s.p[P_MINE1] = 1, e.s.p[P_MINE1 + 1] = 7, e.s.p[P_MINE1 + 2] = 3;
    pl_note_on(&e, 48);
    for (s = i = t = 0; i < 344 * 3; i++) { pl_block(&e); if (!i || e.pg_i != t) s = s * 10 + e.pg_deg + 1u, t = e.pg_i; }
    OK(s == 173173, "MINE goes %u", s);
    for (k = 0; k < 14; k++) {
        const uint32_t m = (e.s.p[P_SCALE] = (uint8_t)k, pl_prog_scale(&e.s, 0));
        for (i = 0; i < 7; i++) OK(pl_degree_near(m, (int32_t)pl_degree(m, i)) == i && pl_degree_near(m, (int32_t)pl_degree(m, i) - 24) == i && pl_degree_near(m, (int32_t)pl_degree(m, i) + 12) == i, "scale %u step %u", k, i);
    }
    /* taking a dying note's place, and pressing it again, makes no click: no step larger than the steady sound's own */
    for (k = 0; k < 6; k++) {
        float most = 0, base = 0, last = 0;
        plain();
        e.s.p[P_PICK] = PICK_SMOOTH, e.s.p[P_X] = 30, e.s.p[P_Y] = 20, e.s.p[P_RELEASE] = 90, e.s.p[P_ATTACK] = k & 1 ? 60 : 0, e.s.p[P_COMPRESS] = 0, e.s.p[P_LEVEL] = 40;
        for (t = 0; t < 4; t++) pl_note_on(&e, 48 + t);
        for (i = 0; i < 6000; i++) {
            if (i > 1200 && i % 200 == 0) for (t = 0; t < 4; t++) pl_note_off(&e, 48 + (i - 1) / 200 % 2 * (k / 2) + t);
            if (i > 1200 && i % 200 == 20) for (t = 0; t < 4; t++) pl_note_on(&e, 48 + (i / 200) % 2 * (k / 2) + t);
            pl_block(&e);
            for (t = 0; t < PL_BLOCK; t++) { const float d = fabsf(e.l[t] - last); last = e.l[t]; if (i > 900 && i < 1200) base = fmaxf(base, d); if (i > 1200) most = fmaxf(most, d); }
        }
        OK(most < base * 1.6f, "case %u: a step of %.4f, %.4f while steady", k, most, base);
    }
    /* six keys with long tails: four sound, the new ones always do, and the faintest gives way */
    plain();
    e.s.p[P_RELEASE] = 110;
    for (t = 0; t < 4; t++) { pl_note_on(&e, 50 + t); for (i = 0; i < 30; i++) pl_block(&e); pl_note_off(&e, 50 + t); for (i = 0; i < 100; i++) pl_block(&e); }
    OK(pl_alive(&e) == 4 && !pl_gated(&e), "%u tails", pl_alive(&e));
    pl_note_on(&e, 60);
    for (s = t = 0; t < 4; t++) s |= e.n[t].note == 50 ? 1u : e.n[t].note == 60 && e.n[t].gate ? 2u : 0u;
    OK(s == 2 && pl_alive(&e) == 4, "the first to go was not the faintest");
    e.panic = 1; pl_block(&e); pl_block(&e); OK(!pl_alive(&e), "silence leaves a tail");
    /* the echo comes when it says, left and right, at any tempo */
    for (k = 0; k < TIMES; k++) for (s = 40; s <= 240; s += 25) {
        uint32_t side, at[2] = {0, 0}, seen = 0;
        plain();
        e.s.p[P_ECHO] = 90, e.s.p[P_ECHOTIME] = (uint8_t)k, e.s.p[P_TEMPO] = (uint8_t)s, e.s.p[P_LEVEL] = 100, e.s.p[P_COMPRESS] = 0;
        for (i = 0; i < 800; i++) { pl_begin(&e); e.fx_idle = 0; pl_voices(&e, 0); pl_voices(&e, 1); pl_end(&e); }      /* (it glides there) */
        for (i = 0; i < 340; i++) {
            float top[2] = {0, 0};
            pl_begin(&e); pl_voices(&e, 0); pl_voices(&e, 1);
            if (!i) e.bus[0][0][0] = e.bus[0][1][0] = 1;
            e.fx_idle = 0;
            pl_end(&e);
            for (side = 0; side < 2; side++) for (t = 0; t < PL_BLOCK; t++) {
                const float v = fabsf(side ? e.r[t] : e.l[t]);
                if (i > 2 && !at[side] && v > .05f) at[side] = i * PL_BLOCK + t - PL_STEP, seen++;
                top[side] = fmaxf(top[side], v);
            }
        }
        for (side = 0; side < 2; side++) {
            double want = k ? pl_echo_beats(k, (int)side) * 60.0 / s : side ? .43 : .31;
            while (k && want > (PL_ECHO - 400) / PL_SR) want /= 2;
            OK(fabs(at[side] / PL_SR - want) < .006, "echo time %u at %u BPM, side %u: %.3f s, not %.3f", k, s, side, at[side] / PL_SR, want);
        }
    }
    /* what is called idle changes nothing at all, and every control is heard somewhere */
    {
        uint8_t heard[P_N] = {0}, called[P_N] = {0};
        srand(11);
        for (k = 0; k < 768; k++) {
            const uint32_t id = k % P_N, blocks = id >= P_MINE ? 900 : 260;       /* (eight chords take a while to come round) */
            uint32_t turn, same[2] = {0, 0};
            scene_t sc;
            plain();
            sc = e.s;
            for (i = 0; i < P_N; i++) if (i != P_LEVEL && rand() % 2) sc.p[i] = (uint8_t)(PARAM[i].min + rand() % (PARAM[i].max - PARAM[i].min + 1));
            if (rand() % 4 == 0) sc.p[P_PICK] = PICK_SMOOTH;
            if (rand() % 3 == 0 || id >= P_MINE) sc.p[P_PROG] = PROG_MINE, sc.p[P_EACH] = 0, sc.p[P_TEMPO] = 240, sc.p[P_MINE] = id > P_MINE ? 8 : 3;
            if (rand() % 3 == 0) sc.p[P_PROG] = 0;
            if (rand() % 3 == 0) sc.p[P_ECHO] = 0;
            for (turn = 0; turn < 2; turn++) {
                pl_init(&e, &m);
                if (turn) sc.p[id] = (uint8_t)(sc.p[id] == PARAM[id].max ? PARAM[id].min : PARAM[id].max);
                else if (pl_idle(&sc, id)) called[id] = 1;
                e.s = sc;
                e.press = .5f;
                pl_begin(&e); pl_end(&e);
                pl_note_hit(&e, 50, 120); pl_note_hit(&e, 57, 60);
                for (i = 0; i < blocks; i++) {
                    if (i == blocks - 90) pl_note_off(&e, 50), pl_note_off(&e, 57);
                    pl_block(&e);
                    for (t = 0; t < PL_BLOCK; t += 7) { uint32_t w; memcpy(&w, &e.l[t], 4); same[turn] = (same[turn] ^ w) * 16777619u; }
                }
                if (!turn) { sc.version = pl_idle(&sc, id) != 0; }
            }
            if (same[0] != same[1]) heard[id] = 1;
            OK(!sc.version || same[0] == same[1], "%s is called idle, and is heard", PARAM[id].name);
        }
        for (i = 0; i < P_N; i++) OK(heard[i], "%s is never heard%s", PARAM[i].name, called[i] ? " (and called idle)" : "");
    }
    /* held down for a save: down and up without a click, all quiet between, and the notes as if nothing had been */
    {
        static pl_t a;
        static pl_mem_t am;
        uint32_t down = 0, wrong = 0, at = 0, n;
        float last = 1;
        plain();
        e.s.p[P_PICK] = PICK_LOOP, e.s.p[P_ECHO] = 50, e.s.p[P_SPACE] = 50;
        pl_init(&a, &am); a.s = e.s;
        for (i = 0; i < 1200; i++) {
            if (i == 3) { pl_note_on(&e, 48); pl_note_on(&a, 48); pl_note_on(&e, 55); pl_note_on(&a, 55); }
            if (i == 400) e.hush = 1;
            if (i == 460) { OK(e.hushed >= (uint32_t)(.06f * PL_SR), "not down after 0.17 s: %u", e.hushed); OK(!pl_quiet(&e), "held down is taken for silence"); e.hush = 0; }
            pl_block(&e); pl_block(&a);
            if (i >= 403 && i < 460) for (t = 0; t < PL_BLOCK; t++) down += e.l[t] != 0 || e.r[t] != 0;
            if (i < 400 || i >= 463) wrong += memcmp(e.l, a.l, sizeof e.l) != 0 || memcmp(e.r, a.r, sizeof e.r) != 0;
            else for (t = 0; t < PL_BLOCK; t++) if (fabsf(a.l[t]) > .02f) { const float g = e.l[t] / a.l[t]; n = i * PL_BLOCK + t; OK(g >= -.001f && g <= 1.001f && (!at || fabsf(g - last) < (float)(n - at) / 353 + .001f), "a step in the dip: %.3f to %.3f in %u", last, g, n - at); last = g, at = n; }
        }
        OK(!down && !wrong, "held down: %u samples heard, %u blocks changed around it", down, wrong);
    }
    /* anything at all: 3,000 random settings, with notes and scenes coming and going */
    pl_init(&e, &m);
    srand(3);
    for (k = 0; k < 3000; k++) {
        for (t = 0; t < 6; t++) { i = (uint32_t)rand() % P_N; e.s.p[i] = (uint8_t)(PARAM[i].min + rand() % (PARAM[i].max - PARAM[i].min + 1)); }
        if (e.s.p[P_LEVEL] < 40) e.s.p[P_LEVEL] = 90;
        e.press = (float)(rand() % 100) * .01f;
        e.latch = rand() % 9 == 0;
        for (i = 0; i < 16; i++) e.s.waves[i] = (uint8_t)(rand() & rand());
        e.s.waves[3] |= 1;
        pl_waves_changed(&e);
        pl_post_note(&e, (uint32_t)rand() % 128, rand() % 3 ? 90 : 0);
        if (k % 50 == 0) for (i = 0; i < 128; i++) pl_note_off(&e, i);
        for (i = 0; i < 12; i++) {
            pl_block(&e);
            for (t = 0; t < PL_BLOCK; t++) if (!(fabsf(e.l[t]) <= 1 && fabsf(e.r[t]) <= 1)) break;
            OK(t == PL_BLOCK, "setting %u: %g", k, e.l[t]);
        }
    }
    printf("engine: %d checks, %d failed\n", done, bad);
    return bad != 0;
}
