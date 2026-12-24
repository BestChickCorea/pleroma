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
