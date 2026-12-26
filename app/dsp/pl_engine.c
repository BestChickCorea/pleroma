/* SPDX-License-Identifier: MPL-2.0 */
/* Pleroma: clocks, the four ways to pick a grain, the five engines, the effects. Who runs what: pl_engine.h. */
#include <stdint.h>
/* fastmath's helpers are static inline, not always_inline: one the compiler keeps out of line lands in flash, which the
 * voices (RAM code) can't call. Here they are always_inline (Ohmblobs found this). */
#define inline inline __attribute__((always_inline))
#include "fastmath.h"
#undef inline
#include "pl_engine.h"
#include "wave_data.h"
#ifndef PL_NO_CORPUS
#include "corpus_data.h"
#else
static const micro_patch_t corpus[PL_CORPUS];           /* (tools/generate_corpus.py makes it, with this same code) */
#endif

#ifdef __PI32V2__
#define RAM_CODE __attribute__((section(".app_ram"), noinline))
static inline __attribute__((always_inline)) void *far_ptr(void *f) { void *volatile h = f; return h; }
#define FAR(f) ((__typeof__(&(f)))far_ptr((void *)&(f)))
#else
#define RAM_CODE __attribute__((noinline))
#define FAR(f) (&(f))
#endif
#define INL static inline __attribute__((always_inline))
#define STEP_S ((float)PL_STEP / PL_SR)
#define TURNS 0.15915494f                /* radians to turns */
#define NONE (-1)

static const float RATIO[14] = {.5f, 1, 1, 2, 2, 3, 4, 5, 7, 1.41f, 2.76f, 3.5f, 5.4f, 8.93f};

INL uint32_t rnd(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
INL float bip(uint32_t x) { return (float)(int32_t)x * (1.0f / 2147483648.0f); }
INL float uni(uint32_t *s) { return (float)(int32_t)(rnd(s) >> 8) * (1.0f / 16777216.0f); }
INL uint32_t inc_of(float hz) { return (uint32_t)(int32_t)(hz * (2147483648.0f / PL_SR)) << 1; }
INL uint32_t turn(float x) { return (uint32_t)(int32_t)(x * 16777216.0f) << 8; }     /* turns to phase; +-128 turns */
INL float look(const float *t, uint32_t p)               /* a 512-point table */
{
    const float f = (float)(int32_t)(p << 9 >> 8) * (1.0f / 16777216.0f), a = t[p >> 23];
    return a + (t[(p >> 23) + 1u] - a) * f;
}
INL float look8(const float *t, uint32_t p)              /* a 256-point one */
{
    const float f = (float)(int32_t)(p << 8 >> 8) * (1.0f / 16777216.0f), a = t[p >> 24];
    return a + (t[(p >> 24) + 1u] - a) * f;
}
INL float fold1(float x)                                 /* a triangle fold: x itself up to +-1 */
{
    x = x * 0.25f + 0.25f;
    x -= fm_floorf(x);
    return x < 0.5f ? 4.0f * x - 1.0f : 3.0f - 4.0f * x;
}
INL float soft(float x)                                  /* a cubic clip: slope 1 at 0, +-1 from +-1.5 on. No divide */
{
    x = x < -1.5f ? -1.5f : x > 1.5f ? 1.5f : x;
    return x - x * x * x * (4.0f / 27.0f);
}

const int8_t *pl_wave_pic(uint32_t w) { return WAVE_DATA[w % PL_WAVES][1]; }
const char *pl_wave_family(uint32_t f) { return WAVE_FAMILY[f & 15u]; }

/* ------------------------------------------------------------------ start --- */
void pl_waves_changed(pl_t *e)
{
    uint32_t i, k;
    for (i = 0; i < PL_WAVES; i++) {
        uint32_t best = i, bd = 1000u;
        for (k = 0; k < PL_WAVES; k++)
            if (e->s.waves[k >> 3] >> (k & 7u) & 1u) {
                const int32_t d = (int32_t)WAVE_BRIGHT[k] - (int32_t)WAVE_BRIGHT[i];
                const uint32_t a = (uint32_t)(d < 0 ? -d : d);
                if (a < bd)
                    bd = a, best = k;
            }
        e->wmap[i] = (uint8_t)best;
    }
}
static cell_t deal(pl_t *e)
{
    const float a = uni(&e->rng), q = fm_sqrtf(uni(&e->rng));
    cell_t c;
    c.dx = (int8_t)(q * fm_sin_turns(a) * 127.0f);
    c.dy = (int8_t)(q * fm_sin_turns(a < 0.75f ? a + 0.25f : a - 0.75f) * 127.0f);
    c.up = (uint8_t)(rnd(&e->rng) >> 24);
    return c;
}
void pl_init(pl_t *e, pl_mem_t *m)
{
    static const float WIDTH[4] = {5.0f, 14.0f, 32.0f, 62.0f};
    uint8_t *b = (uint8_t *)e;
    uint32_t i, k;
    for (i = 0; i < sizeof *e; i++)
        b[i] = 0;
    b = (uint8_t *)m;
    for (i = 0; i < sizeof *m; i++)
        b[i] = 0;
    e->mem = m;
    for (i = 0; i <= 512u; i++)
        m->sine[i] = fm_sin_turns((float)(i & 511u) * (1.0f / 512.0f));
    for (k = 0; k < 4u; k++) {
        float mean = 0.0f;
        for (i = 0; i <= 256u; i++) {
            m->pulse[k][i] = fm_expf(WIDTH[k] * (fm_sin_turns((float)((i + 64u) & 255u) * (1.0f / 256.0f)) - 1.0f));
            mean += i < 256u ? m->pulse[k][i] : 0.0f;
        }
        for (i = 0; i <= 256u; i++)
            m->pulse[k][i] -= mean * (1.0f / 256.0f);
    }
    for (i = 0; i < PL_CORPUS; i++)
        e->c[i] = corpus[i];
    for (i = 0; i < PL_VOICES; i++)
        e->v[i].rng = 0x9E3779B9u * (i + 1u), e->v[i].buf = (uint8_t)i, e->v[i].fade_at = 255u;
    for (i = 0; i < PL_NOTES; i++)
        e->n[i].note = -1, e->n[i].last = NONE;
    e->rng = 0x2545F491u;
    e->last = NONE;
    e->cap = PL_NOTES;
    e->press = e->tune = 0.0f;
    e->eb = 120.0f, e->et_l = 0.31f * PL_SR, e->et_r = 0.43f * PL_SR;
    e->hg = 1.0f;
    e->c_gain = e->lim = e->need = e->squeeze = e->held_back = 1.0f;
    e->sm_ratio = 1.0f, e->sm_cut = 3000.0f;
    pl_scene_factory(0, &e->s);
    e->cx = (float)e->s.p[P_X], e->cy = (float)e->s.p[P_Y];
    e->bpm = (float)e->s.p[P_TEMPO];
    for (i = 0; i < PL_LOOP; i++)
        e->loop[i] = deal(e);
    e->vel = 100u;
    e->home = 48u;                                       /* (for the screen, before any key) */
    pl_waves_changed(e);
    e->silent = (uint32_t)PL_SR;
}
void pl_post_scene(pl_t *e, const scene_t *s)
{
    e->pending_set = 0;
    e->pending = *s;
    e->pending_set = 1;
}
void pl_post_note(pl_t *e, uint32_t note, uint32_t vel)
{
    const uint32_t w = e->q_w;
    if (w - e->q_r >= sizeof e->q_note)
        return;
    e->q_note[w % sizeof e->q_note] = (uint8_t)(note & 127u);
    e->q_vel[w % sizeof e->q_note] = (uint8_t)(vel & 127u);
    e->q_w = w + 1u;
}
uint32_t pl_gated(const pl_t *e)
{
    uint32_t i, n = 0;
    for (i = 0; i < PL_NOTES; i++)
        n += e->n[i].gate;
    return n;
}
int pl_quiet(const pl_t *e) { return e->silent > (uint32_t)(PL_SR * 0.6f) && e->q_r == e->q_w && !pl_alive(e); }
uint32_t pl_alive(const pl_t *e)
{
    uint32_t i, n = 0;
    for (i = 0; i < PL_NOTES; i++)
        n += (e->n[i].gate | e->n[i].tail) != 0;
    return n;
}
float pl_attack_s(uint32_t v) { return v ? 0.005f * fm_exp2f((float)(v - 1u) * (10.0f / 126.0f)) : 0.0f; }       /* .. 5 s */
float pl_release_s(uint32_t v) { return 0.08f * fm_exp2f(((float)v - 20.0f) * (7.0f / 107.0f)); }                 /* 32 ms .. 10 s; 20: 80 ms */
float pl_echo_beats(uint32_t v, int right)
{
    static const float B[TIMES] = {0.0f, 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 0.5f};
    return right && v == TIME_PAIR ? 0.75f : B[v % TIMES];
}

/* ------------------------------------------------------- rhythm and pitch --- */
float pl_free_rate(uint32_t v) { return 5.0f * fm_exp2f((float)v * (4.0f / 127.0f)); }
static const uint8_t UNITS[9] = {48, 32, 24, 16, 12, 8, 6, 4, 3};         /* a step (P_DIV) in 48ths of a beat */
float pl_rate(const scene_t *s, float bpm)
{
    if (s->p[P_RHYTHM] == RHY_FREE)
        return pl_free_rate(s->p[P_RATE]);
    return bpm * (1.0f / 60.0f) * (48.0f / (float)UNITS[s->p[P_DIV] % 9u]);
}
int pl_euclid(uint32_t step, uint32_t steps, uint32_t hits, uint32_t rotate)     /* Bjorklund's spacing, by remainders */
{
    if (hits >= steps)
        return 1;
    return (step + rotate) % steps * hits % steps < hits;
}
static uint32_t octave(uint32_t n) { while (n >= 12u) n -= 12u; return n; }       /* % 12 without a 64-bit multiply beside loads (felucca-bsp docs/CPU.md) */
static uint32_t nearest(uint32_t m, uint32_t key, uint32_t note)         /* on a scale: a tie goes down */
{
    int32_t d;
    for (d = 0; d < 12; d++) {
        const int32_t lo = (int32_t)note - d, hi = (int32_t)note + d;
        if (lo >= 0 && m >> (((uint32_t)lo + 144u - key) % 12u) & 1u)
            return (uint32_t)lo;
        if (hi <= 127 && m >> (((uint32_t)hi + 144u - key) % 12u) & 1u)
            return (uint32_t)hi;
    }
    return note;
}
uint32_t pl_quantize(const scene_t *s, uint32_t note) { return nearest(SCALES[s->p[P_SCALE] % PL_SCALES].notes, s->p[P_KEY], note); }
static uint32_t grain_note(const pl_t *e, uint32_t note, uint32_t up)            /* up: 0 .. 255, how far into the spread */
{
    static const uint8_t OPEN[5] = {0, 7, 12, 19, 24};                           /* no scale: fifths and octaves */
    const scene_t *s = &e->s;
    int32_t n = (int32_t)note + (e->prog ? 0 : (int32_t)s->p[P_SHIFT] - 24);
    const uint32_t range = s->p[P_SPREAD];
    if (range) {
        uint32_t add = up * (range + 1u) >> 8;
        if (!s->p[P_SCALE]) {
            uint32_t k = 4;
            while (k && OPEN[k] > add)
                k--;
            add = OPEN[k];
        }
        n += (int32_t)add;
        if (e->prog && add)                              /* a chord's own notes are right as they are; a leap lands on home's scale */
            n = (int32_t)nearest(s->p[P_SCALE] ? SCALES[s->p[P_SCALE] % PL_SCALES].notes : pl_prog_scale(s, e->minor), octave(e->home), (uint32_t)n);
    }
    if (e->prog)
        n += (int32_t)s->p[P_SHIFT] - 24;
    while (n > 108) n -= 12;
    while (n < 12) n += 12;
    return s->p[P_SCALE] && !e->prog ? pl_quantize(s, (uint32_t)n) : (uint32_t)n;
}
static float note_hz(const pl_t *e, uint32_t n) { return 440.0f * fm_exp2f(((float)n + e->tune + e->bend - 69.0f) * (1.0f / 12.0f)); }

/* -------------------------------------------------------- choosing a grain --- */
typedef struct { int16_t i; uint8_t up; } pick_t;
static uint32_t gap(uint8_t a, uint8_t b) { return a > b ? (uint32_t)a - b : (uint32_t)b - a; }
static int recently(const int16_t *r, uint32_t i)
{
    uint32_t k;
    for (k = 0; k < 6u; k++)
        if (r[k] == (int16_t)i)
            return 1;
    return 0;
}
float pl_reach(const pl_t *e) { return fm_minf(180.0f, (float)e->s.p[P_SCATTER] + fm_maxf(e->press, e->wheel) * (float)e->s.p[P_PRESS]); }
static pick_t choose(pl_t *e, int16_t *last, int16_t *recent, uint8_t *nrec, uint32_t step)
{
    const uint32_t mode = e->s.p[P_PICK], eng = e->s.p[P_ENGINES];
    const float wide = pl_reach(e), r2 = wide * wide, per = 1.0f / (r2 + 1.0f);
    float x = e->cx, y = e->cy, nd = 1e9f, best = 1e9f, sum = 0.0f;
    const micro_patch_t *L = *last >= 0 ? &e->c[*last] : 0;
    int32_t near = NONE, got = NONE;
    uint32_t i;
    pick_t out = {NONE, 0};
    if (mode == PICK_LOOP) {
        cell_t *c = &e->loop[step % PL_LOOP];
        if ((rnd(&e->rng) >> 16) * 100u < (uint32_t)e->s.p[P_CHANGE] << 16)
            *c = deal(e);
        x += (float)c->dx * (1.0f / 127.0f) * wide;
        y += (float)c->dy * (1.0f / 127.0f) * wide;
        out.up = c->up;
    } else {
        out.up = (uint8_t)(rnd(&e->rng) >> 24);
    }
    for (i = 0; i < PL_CORPUS; i++) {
        const micro_patch_t *p = &e->c[i];
        const float dx = (float)p->x - x, dy = (float)p->y - y, d = dx * dx + dy * dy;
        if (!(eng >> p->engine & 1u))
            continue;
        if (d < nd)
            nd = d, near = (int32_t)i;
        if (mode == PICK_LOOP || d > r2 || (int16_t)i == *last)
            continue;
        if (mode == PICK_CHAIN) {                        /* close to the cursor, like the last one, and not one of the last six */
            float q = 0.8f * d * per + 0.15f * uni(&e->rng);
            if (recently(recent, i))
                q += 1.5f;
            if (L)
                q += (p->engine != L->engine ? 0.5f : 0.0f)
                     + (float)(gap(p->a, L->a) + gap(p->b, L->b) + gap(p->c, L->c) + gap(p->d, L->d)) * (0.5f / 255.0f);
            if (q < best)
                best = q, got = (int32_t)i;
        } else {                                         /* any in the circle, the middle likelier: one pass, no list */
            float w = 1.0f - d * per;
            w *= w;
            sum += w;
            if (uni(&e->rng) * sum < w)
                got = (int32_t)i;
        }
    }
    out.i = (int16_t)(got >= 0 ? got : near);
    if (out.i >= 0) {
        *last = out.i;
        recent[*nrec % 6u] = out.i;
        *nrec = (uint8_t)((*nrec + 1u) % 6u);
        e->hit[e->hits % PL_HITS] = (uint8_t)out.i;
        e->hits++;
    }
    return out;
}

/* --------------------------------------------------------- a grain begins --- */
static const float VOWEL[5][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {290, 2250, 3000}, {570, 840, 2410}, {310, 870, 2240}};
static float cut_hz(uint32_t c) { return 350.0f * fm_exp2f((float)c * (5.4919f / 255.0f)); }
static float decay_s(uint32_t d) { return 0.03f * fm_exp2f((float)d * (5.1293f / 255.0f)); }

static void start(pl_t *e, voice_t *v, const micro_patch_t *p, float hz, float len, float stretch, float gain, float pan, uint32_t step)
{
    const float a = (float)p->a * (1.0f / 255.0f), b = (float)p->b * (1.0f / 255.0f), c = (float)p->c * (1.0f / 255.0f), d = (float)p->d * (1.0f / 255.0f);
    pl_mem_t *m = e->mem;
    float dec = decay_s(p->decay);
    uint32_t i;
    dec *= fm_exp2f(stretch * fm_log2f(fm_maxf(1.0f, len * 5.0f / dec)));       /* towards five times the grain: nearly level */
    v->on = v->own = 1;
    v->engine = p->engine;
    v->from = (uint8_t)step;
    v->fade_at = 255u;
    v->ph = v->ph2 = v->n = 0;
    v->hz = hz;
    v->drop = (float)p->drop;
    v->env = v->fade = 1.0f;
    v->env_k = fm_expf(-4.6f * STEP_S / dec);
    v->gain = gain * (float)p->level * (1.0f / 28.0f);
    v->amp = 0.0f;
    v->pl = 0.7071f - 0.5f * pan - 0.2071f * pan * pan;
    v->pr = 0.7071f + 0.5f * pan - 0.2071f * pan * pan;
    v->lp = v->z1 = v->z2 = 0.0f;
    v->lp_k = 1.0f - fm_expf(-6.2831853f / PL_SR * fm_minf(cut_hz(p->cutoff) * fm_sqrtf(hz * (1.0f / 261.63f)), 0.45f * PL_SR));
    for (i = 0; i < 6u; i++)
        v->s[i] = 0.0f;
    switch (p->engine) {
    case ENG_FM: {
        v->ratio = RATIO[p->pick % 14u];
        v->fb = 0.45f * c * c;
        v->idx_to = fm_minf(8.0f * b * b, fm_maxf(0.0f, (0.5f * PL_SR - hz) / (hz * v->ratio) - 2.6f));     /* the index guard */
        v->idx = v->idx_to * TURNS;
        v->fold = d > 0.4f ? (d - 0.4f) * (1.0f / 0.6f) * fm_minf(1.0f, 700.0f / hz) : 0.0f;
        break;
    }
    case ENG_WAVE: {
        const int8_t *w0, *w1;
        const uint32_t second = e->wmap[(p->pick + 1u + p->a / 3u) % PL_WAVES];
        uint32_t mip = 0;
        while (mip < 4u && (float)(64u >> mip) * hz > 0.45f * PL_SR)
            mip++;
        w0 = WAVE_DATA[e->wmap[p->pick % PL_WAVES]][mip];
        w1 = WAVE_DATA[second][mip];
        for (i = 0; i < 256u; i++) {
            m->wa[v->buf][i] = (float)w0[i] * (1.0f / 76.0f);
            m->wb[v->buf][i] = (float)w1[i] * (1.0f / 76.0f);
        }
        m->wa[v->buf][256] = m->wa[v->buf][0];
        m->wb[v->buf][256] = m->wb[v->buf][0];
        v->det = c < 0.25f ? 1.0f : c < 0.7f ? 1.0f + (c - 0.25f) * 0.03f : c < 0.85f ? 1.5f : 2.0f;
        v->mix_lo = 0.3f * d;
        v->mix = 0.0f;
        break;
    }
    case ENG_PLUCK: {
        const float D = fm_clampf(PL_SR / hz - (0.05f + 0.45f * c), 4.0f, (float)PL_PLUCK - 1.0f), o = 0.08f + 0.9f * a * a, og = 1.0f / fm_sqrtf(o);
        float *s = m->string[v->buf], l = 0.0f;
        const uint32_t n = (uint32_t)(int32_t)D;
        uint32_t at = (uint32_t)(int32_t)((float)(int32_t)n * (0.08f + 0.4f * b));
        v->damp = 0.05f + 0.45f * c;
        v->len = n + 1u;
        v->frac = D - (float)(int32_t)n;
        v->w = 0;
        v->loss = fm_expf(-4.6f / (dec * 1.5f * hz));
        v->flip = d > 0.72f ? (d - 0.72f) * 1.7f : 0.0f;
        for (i = 0; i < v->len; i++)
            l += o * (bip(rnd(&v->rng)) - l), s[i] = l * og;
        if (!at)
            at = 1u;
        for (i = v->len; i-- > at;)                      /* where it is plucked: a comb */
            s[i] -= 0.8f * s[i - at];
        v->drop = 0.0f;
        break;
    }
    case ENG_NOISE: {
        static const float M[8] = {1, 1, 2, 3, 4, 6, 8, 1.5f};
        const float fc = fm_minf(hz * M[p->a >> 5], 0.42f * PL_SR), f2 = fm_minf(fc * (1.5f + 1.4f * d), 0.44f * PL_SR),
                    r = fm_clampf(0.9f + 0.0995f * fm_sqrtf(b), 0.8f, 0.9992f);
        v->k[0] = 2.0f * r * fm_cosf(6.2831853f / PL_SR * fc);
        v->k[1] = 2.0f * r * fm_cosf(6.2831853f / PL_SR * f2);
        v->k[2] = r * r;
        v->k[3] = fm_sqrtf(1.0f - r);
        v->breath = d;
        v->hold_n = 1u + (uint32_t)(int32_t)(c * c * 40.0f);
        v->hold_at = 0;
        v->hold = 0.0f;
        break;
    }
    default: {
        const uint32_t from = p->a * 5u >> 8, to = p->b * 5u >> 8;
        const float size = (0.8f + 0.5f * d) * (6.2831853f / PL_SR);
        for (i = 0; i < 3u; i++)
            v->f0[i] = fm_minf(VOWEL[from][i] * size, 0.9f), v->f1[i] = fm_minf(VOWEL[to][i] * size, 0.9f);
        v->pulse = m->pulse[3u - (p->c >> 6)];
        v->breath = d * 0.5f;
        break;
    }
    }
}
static void fade_out(voice_t *v, uint32_t step, float steps)
{
    if (v->on && v->fade_at == 255u && v->fade_d <= 0.0f)
        v->fade_at = (uint8_t)step, v->fade_d = 1.0f / (steps * (float)PL_STEP);
}
/* one note's next grain. If its slot is still fading out (a rhythm step just after a new key), it waits a step or two */
static void fire(pl_t *e, note_t *n, pick_t p, uint32_t step, float accent)
{
    voice_t *in = &e->v[(uint32_t)(n - e->n) * 2u + (n->cur ^ 1u)], *out = &e->v[(uint32_t)(n - e->n) * 2u + n->cur];
    const float r = pl_rate(&e->s, e->bpm), pan = 0.55f * bip(rnd(&e->rng));
    if (p.i < 0)
        return;
    if (in->on) {
        n->pend = 1, n->pend_i = p.i, n->pend_st = p.up, n->pend_acc = (uint8_t)(accent * 255.0f);
        return;
    }
    n->pend = 0;
    fade_out(out, step, (float)PL_FADE_STEPS);
    n->cur ^= 1u;
    in->fade_d = 0.0f;
    start(e, in, &e->c[p.i], note_hz(e, grain_note(e, (uint32_t)n->note, p.up)), 1.0f / r, (float)e->s.p[P_STRETCH] * (1.0f / 127.0f), accent, pan, step);
}

/* ------------------------------------------------------------------ notes --- */
#define REL_SHORT 110.0f                 /* 80 ms in control steps: up to here a note is simply faded out */
static void cut(pl_t *e, note_t *n, float steps)
{
    const uint32_t i = (uint32_t)(n - e->n), at[3] = {i * 2u, i * 2u + 1u, PL_GRAINV + i};
    uint32_t k;
    n->gate = n->held = n->pend = n->tail = 0;
    n->note = -1;
    for (k = 0; k < 3u; k++) {
        voice_t *v = &e->v[at[k]];
        fade_out(v, 0, steps);
        if (v->own)                                      /* its place may be another note's in a moment: it keeps the loudness it has */
            v->own = 0, v->swell[PL_STEPS - 1u] = n->amp * n->vg;
    }
    n->x = n->amp = 0.0f;
}
static void release(pl_t *e, note_t *n)                  /* let go: RELEASE's time from here */
{
    const float steps = fm_floorf(pl_release_s(e->s.p[P_RELEASE]) * (PL_SR / (float)PL_STEP));
    if (steps <= REL_SHORT) {
        cut(e, n, steps);
        return;
    }
    n->gate = n->held = 0;
    n->tail = 1;                                         /* (its note and its clock go on) */
}
static float struck(const pl_t *e, uint32_t vel) { return 1.0f + (float)e->s.p[P_VELOCITY] * 0.0001f * (float)((int32_t)vel - 100); }
static void gate_on(pl_t *e, note_t *n)                           /* from silence, or up again from where its tail is */
{
    n->x = n->tail ? fm_sqrtf(n->amp) : 0.0f;
    n->vel = e->vel;
    if (!n->tail)
        n->vg = struck(e, n->vel);
    n->gate = n->held = 1;
    n->tail = n->pend = 0;
}
static int alive(const note_t *n) { return n->gate || n->tail; }
static void swells(pl_t *e, uint32_t k, float a, float down)                /* one control step of every note's fade */
{
    uint32_t i;
    for (i = 0; i < PL_NOTES; i++) {
        note_t *n = &e->n[i];
        if (n->gate && n->x < 1.0f) {
            const float up = a > STEP_S ? STEP_S / a : 1.0f;
            n->x = fm_minf(1.0f, n->x + (n->x > 0.0f ? fm_minf(up, 0.15f) : up));
            n->amp = n->x * n->x;
        } else if (n->tail) {
            n->amp *= down;
            if (n->amp < 0.001f)
                cut(e, n, 10.0f);
        }
        n->vg += 0.15f * (struck(e, n->vel) - n->vg);
        n->ev[k] = n->amp * n->vg;
    }
}
/* ---- the chords: with a progression on, the notes that sound are its chord's, not the keys' ---- */
static uint32_t any_key(const pl_t *e) { return e->keys[0] | e->keys[1] | e->keys[2] | e->keys[3]; }
static uint32_t key_down(const pl_t *e, uint32_t k) { return e->keys[k >> 5] >> (k & 31u) & 1u; }
static void src_add(pl_t *e, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < e->nsrc; i++)
        if (e->src[i] == note)
            return;
    if (e->nsrc == PL_NOTES)
        for (e->nsrc--, i = 0; i < e->nsrc; i++)
            e->src[i] = e->src[i + 1u];
    e->src[e->nsrc++] = (uint8_t)note;
}
static void src_held(pl_t *e)                            /* only what a key still holds */
{
    uint32_t i, n = 0;
    for (i = 0; i < e->nsrc; i++)
        if (key_down(e, e->src[i]))
            e->src[n++] = e->src[i];
    e->nsrc = (uint8_t)n;
    for (i = 0; i < 128u && !e->nsrc && any_key(e); i++)
        if (key_down(e, i))
            src_add(e, i);
}
static void home_set(pl_t *e)                            /* the lowest key. A minor third over it, and no major one: minor */
{
    uint32_t i, thirds = 0;
    e->home = 127u;
    for (i = 0; i < e->nsrc; i++)
        if (e->src[i] < e->home)
            e->home = e->src[i];
    for (i = 0; i < e->nsrc; i++)
        thirds |= 1u << octave(e->src[i] - e->home);
    e->minor = (thirds >> 3 & 1u) && !(thirds >> 4 & 1u);
}
static void chord_set(pl_t *e)                           /* the notes that sound become the chord's: no gap, no new attack */
{
    uint8_t c[PL_NOTES];
    const uint32_t len = pl_prog_len(&e->s);
    uint32_t i, n;
    const note_t *lead = 0;
    if (len) {
        if (e->pg_i >= len)
            e->pg_i = 0;
        e->pg_deg = (uint8_t)pl_prog_degree(&e->s, e->pg_i);
    }
    n = pl_chord(&e->s, e->minor, e->home, e->pg_deg, c);
    for (i = 0; i < PL_NOTES && !lead; i++)
        if (e->n[i].gate)
            lead = &e->n[i];
    for (i = 0; i < PL_NOTES; i++) {
        note_t *q = &e->n[i];
        if (i >= n || i >= e->cap) {
            if (q->gate)
                release(e, q);
            continue;
        }
        q->note = (int8_t)c[i];
        if (q->gate)
            continue;
        gate_on(e, q);
        q->age = ++e->clock;
        q->clk = lead ? lead->clk : 1.0f;                /* (in step with the others) */
        q->step = lead ? lead->step : 0u;
        q->last = NONE;
    }
}
static void prog_start(pl_t *e) { e->pg_i = e->pg_deg = 0; e->pg_pos = 0.0f; }
static int prog_wanted(const pl_t *e) { return e->s.p[P_PROG] && !e->prog_mute; }
static void prog_on_off(pl_t *e)                         /* switched while notes sound: they become the chord, or the keys' own again */
{
    uint32_t i;
    e->prog = (uint8_t)prog_wanted(e);
    if (!pl_gated(e) || !e->nsrc)
        return;
    if (e->prog) {
        home_set(e);
        prog_start(e);
        chord_set(e);
        return;
    }
    for (i = 0; i < PL_NOTES; i++) {
        note_t *q = &e->n[i];
        if (i < e->nsrc && q->gate)
            q->note = (int8_t)e->src[i], q->held = (uint8_t)key_down(e, e->src[i]);
        else if (q->gate)
            release(e, q);
    }
}
static void prog_time(pl_t *e)                           /* is it time for the next chord */
{
    static const uint8_t NEXT[7][4] = {{3, 4, 5, 1}, {4, 4, 3, 0}, {5, 3, 5, 0}, {0, 4, 1, 5}, {0, 0, 5, 3}, {3, 1, 4, 2}, {0, 0, 2, 5}};    /* DRIFT: where a chord likes to go */
    const float len = (float)(48u << e->s.p[P_EACH]);
    if (!e->prog || e->pg_pos < len || !pl_gated(e))     /* (let go, the last chord dies away as it is) */
        return;
    e->pg_pos = e->pg_pos - len < len ? e->pg_pos - len : 0.0f;
    e->pg_i++;                                           /* (chord_set takes it round) */
    if (e->s.p[P_PROG] == PROG_DRIFT)
        e->pg_deg = NEXT[e->pg_deg % 7u][rnd(&e->rng) >> 30];
    chord_set(e);
}

/* a MIDI clock leads: it keeps its own time. (None since the start: ck_last 0 is no clock) */
static int clocked(const pl_t *e) { return e->host_run || (e->ck_n && e->frames - e->ck_last <= (uint32_t)PL_SR); }

static void plain_on(pl_t *e, uint32_t note)
{
    note_t *n = 0;
    uint32_t i, first = !pl_gated(e), held = 0;
    for (i = 0; i < PL_NOTES; i++)
        held += e->n[i].held;
    if (e->latch && !held && !first) {                   /* latched: the first key after letting go starts a new chord */
        for (i = 0; i < PL_NOTES; i++)
            if (e->n[i].gate)
                release(e, &e->n[i]);
        first = 1;
    }
    for (i = 0; i < PL_NOTES; i++)
        if (e->n[i].gate && e->n[i].note == (int8_t)note) {
            e->n[i].held = 1, e->n[i].vel = e->vel;
            return;
        }
    for (i = 0; i < e->cap && !n; i++)                   /* the same key again, while it dies away: up from there */
        if (e->n[i].tail && e->n[i].note == (int8_t)note)
            n = &e->n[i];
    for (i = 0; i < e->cap && !n; i++)
        if (!alive(&e->n[i]))
            n = &e->n[i];
    for (i = 0; i < e->cap && (!n || !n->tail || n->note != (int8_t)note); i++)          /* no place: the faintest tail's */
        if (e->n[i].tail && (!n || (n->tail && e->n[i].amp < n->amp)))
            n = &e->n[i];
    for (i = 0; i < e->cap && (!n || n->gate); i++)      /* nor that: the oldest gives way */
        if (!n || (n->gate && (int32_t)(e->n[i].age - n->age) < 0))
            n = &e->n[i];
    if (alive(n) && !(n->tail && n->note == (int8_t)note))
        cut(e, n, REL_SHORT);
    n->note = (int8_t)note;
    gate_on(e, n);
    n->age = ++e->clock;
    n->clk = 1.0f;
    n->step = 0;
    n->last = NONE;
    if (first && (e->s.p[P_RHYTHM] == RHY_FREE || !clocked(e)))
        e->clk = 1.0f, e->step = 0;                      /* it speaks at once (a MIDI clock keeps its own time) */
    else if (!e->s.p[P_CLOCKS] && e->s.p[P_RHYTHM] == RHY_FREE && e->last >= 0 && e->s.p[P_PICK] != PICK_SMOOTH) {
        const pick_t p = {e->last, 0};
        fire(e, n, p, 0, 1.0f);
    }
}
void pl_note_on(pl_t *e, uint32_t note) { pl_note_hit(e, note, 100u); }
void pl_note_hit(pl_t *e, uint32_t note, uint32_t vel)
{
    const uint32_t fresh = !any_key(e);                  /* no key was down: a new chord */
    uint32_t i;
    note &= 127u;
    e->vel = (uint8_t)vel;
    e->kept[note >> 5] &= ~(1u << (note & 31u));
    e->lifted = 0;
    if (fresh)
        e->nsrc = 0;
    e->keys[note >> 5] |= 1u << (note & 31u);
    src_add(e, note);
    if (!e->prog) {
        plain_on(e, note);
        return;
    }
    home_set(e);
    if (fresh) {                                         /* the progression begins with the key: it speaks at once */
        prog_start(e);
        if (e->s.p[P_RHYTHM] == RHY_FREE || !clocked(e)) {
            e->clk = 1.0f, e->step = 0;
            for (i = 0; i < PL_NOTES; i++)
                e->n[i].clk = 1.0f, e->n[i].step = 0;
        }
    }
    for (i = 0; i < PL_NOTES; i++)
        e->n[i].vel = e->vel;
    chord_set(e);
}
void pl_note_off(pl_t *e, uint32_t note)
{
    uint32_t i;
    note &= 127u;
    if (e->pedal) {                                      /* the pedal has it: as if the key were down */
        if (key_down(e, note))
            e->kept[note >> 5] |= 1u << (note & 31u);
        return;
    }
    e->keys[note >> 5] &= ~(1u << (note & 31u));
    if (!e->latch)
        src_held(e);
    if (e->prog) {
        if (e->latch)
            return;
        if (!e->nsrc) {
            pl_all_off(e);
        } else {                                         /* fingers never leave a chord together: home waits (pl_begin) */
            e->lifted = 1;
            e->lift_at = e->frames;
        }
        return;
    }
    for (i = 0; i < PL_NOTES; i++)
        if (e->n[i].gate && e->n[i].note == (int8_t)note) {
            e->n[i].held = 0;
            if (!e->latch)
                release(e, &e->n[i]);
        }
}
void pl_all_off(pl_t *e)
{
    uint32_t i;
    e->nsrc = e->lifted = 0;
    e->kept[0] = e->kept[1] = e->kept[2] = e->kept[3] = 0;
    e->keys[0] = e->keys[1] = e->keys[2] = e->keys[3] = 0;
    for (i = 0; i < PL_NOTES; i++)
        if (e->n[i].gate)
            release(e, &e->n[i]);
}
void pl_pedal(pl_t *e, int down)
{
    uint32_t i;
    const uint8_t was = e->pedal;
    e->pedal = down != 0;
    for (i = 0; was && !down && i < 128u; i++)
        if (e->kept[i >> 5] >> (i & 31u) & 1u) {
            e->kept[i >> 5] &= ~(1u << (i & 31u));
            pl_note_off(e, i);
        }
}
void pl_bend(pl_t *e, float semitones) { e->bend_to = semitones; }
void pl_wheel(pl_t *e, float to) { e->wheel = to; }
void pl_all_cut(pl_t *e)
{
    uint32_t i;
    pl_all_off(e);
    for (i = 0; i < PL_NOTES; i++)
        if (e->n[i].tail)
            cut(e, &e->n[i], REL_SHORT);
}
void pl_midi_clock(pl_t *e, uint32_t st)
{
    if (st == 0xFAu) {
        e->ck_n = 0;
        e->step = 0;
        e->clk = 1.0f;
        prog_start(e);
    } else if (st == 0xF8u) {
        if (e->frames - e->ck_last > (uint32_t)PL_SR)
            e->ck_n = 0;
        if (e->ck_n % 24u == 0u) {                       /* a beat: how long the last one took */
            const float was = (float)(int32_t)(e->frames - e->ck_at);
            if (e->ck_n && was > 0.2f * PL_SR && was < 2.0f * PL_SR)
                e->bpm = 60.0f * PL_SR / was;
            e->ck_at = e->frames;
        }
        e->ck_n++;
        e->ck_last = e->frames;
    }
}

/* --------------------------------------------------------- a control step --- */
static void move(pl_t *e)
{
    const float speed = (float)e->s.p[P_SPEED] * (1.0f / 127.0f), size = (float)e->s.p[P_SIZE];
    float x = (float)e->s.p[P_X], y = (float)e->s.p[P_Y];
    if (e->s.p[P_MOVE] == MOVE_ORBIT) {
        e->an += STEP_S * (0.02f + 1.6f * speed * speed);
        if (e->an >= 1.0f)
            e->an -= 1.0f;
        x += size * fm_sin_turns(e->an < 0.75f ? e->an + 0.25f : e->an - 0.75f);
        y += size * fm_sin_turns(e->an);
    } else if (e->s.p[P_MOVE] == MOVE_WANDER) {          /* on its way to somewhere in the circle; near it, somewhere else */
        const float dx = e->tx - e->wx, dy = e->ty - e->wy, k = STEP_S * (0.15f + 6.0f * speed * speed);
        if (dx * dx + dy * dy < 0.02f) {
            const cell_t c = deal(e);
            e->tx = (float)c.dx * (1.0f / 127.0f), e->ty = (float)c.dy * (1.0f / 127.0f);
        }
        e->wx += dx * k, e->wy += dy * k;
        x += size * e->wx, y += size * e->wy;
    }
    x = fm_clampf(x, 0.0f, 255.0f), y = fm_clampf(y, 0.0f, 255.0f);
    e->cx += (x - e->cx) * 0.06f;                        /* 12 ms: a knob's click is no jump */
    e->cy += (y - e->cy) * 0.06f;
}
/* one clock, forward a step. 1: a grain is due, and *at says which step of the pattern */
static int tick(pl_t *e, float *clk, uint32_t *step, float rate, uint32_t *at)
{
    const float late = e->s.p[P_RHYTHM] != RHY_FREE && *step & 1u ? 1.0f + (float)e->s.p[P_SWING] * 0.005f : 1.0f;
    *clk += rate * STEP_S;
    if (*clk < late)
        return 0;
    *clk -= 1.0f;                                        /* (what is over is kept, swing's lateness too: the tempo is true) */
    if (*clk >= 1.0f)
        *clk = 0.0f;
    *at = *step;
    *step = (*step + 1u) % 720720u;                      /* (every length from 1 to 16 fits in it) */
    return 1;
}
#ifdef PL_HOST
void pl_host(pl_t *e, float bpm, int run) { e->host_bpm = bpm; e->host_run = (uint8_t)(run && bpm > 0.0f); }
/* the steps of GRID and EUCLID laid on the song's beats. Where it runs on as it did, a clock is only eased the last bit of the
 * way: no step comes twice, none is missed. After a jump it is set, and a step the jump landed just past (less than a block) still
 * comes: a loop's first beat falls inside a block, not on its edge */
static void host_step(const pl_t *e, float *clk, uint32_t *step, double at, double block)
{
    double have = (double)*step - 1.0 + (double)*clk, off;
    const double whole = 720720.0;
    if (at < 0.0) {                                      /* just before the song's start: its first step is next */
        *step = 0;
        *clk = (float)(1.0 + at);
        return;
    }
    at -= whole * (double)(int64_t)(at * (1.0 / whole));
    off = at - have;
    if (off > whole * 0.5) off -= whole;
    if (off < -whole * 0.5) off += whole;
    if (off < 0.05 && off > -0.05) {
        *clk += (float)off;
        return;
    }
    {
        const uint32_t i = (uint32_t)at;
        const double in = at - (double)i, late = i & 1u ? (double)e->s.p[P_SWING] * 0.005 : 0.0;
        const int due = in <= late + block;                      /* this step itself is still to come (or falls just here) */
        *step = (i + (due ? 0u : 1u)) % 720720u;
        *clk = (float)(due ? 1.0 + in : in);
    }
}
void pl_host_at(pl_t *e, double beats)
{
    const double block = (double)pl_rate(&e->s, e->host_bpm) * (double)PL_BLOCK / (double)PL_SR, at = beats * 48.0 / (double)UNITS[e->s.p[P_DIV] % 9u];
    uint32_t i;
    if (!e->host_run || e->s.p[P_RHYTHM] == RHY_FREE || at <= -1.0)
        return;
    host_step(e, &e->clk, &e->step, at, block);
    for (i = 0; i < PL_NOTES; i++)
        host_step(e, &e->n[i].clk, &e->n[i].step, at, block);
}
#endif
static int sounds(const pl_t *e, uint32_t at, uint32_t turned, float *accent)
{
    const uint8_t *p = e->s.p;
    const float down = 1.0f - 0.65f * (float)p[P_ACCENT] * 0.01f;
    *accent = 1.0f;
    if (p[P_RHYTHM] == RHY_EUCLID) {
        *accent = at % p[P_STEPS] == 0u ? 1.0f : down;
        return pl_euclid(at, p[P_STEPS], p[P_HITS], p[P_ROTATE] + turned);
    }
    if (p[P_RHYTHM] == RHY_GRID)
        *accent = at % 4u == 0u ? 1.0f : down;
    return 1;
}
static void smooth(pl_t *e)                              /* the steady voice's sound: the FM patches around the cursor, by nearness */
{
    float w = 0.0f, idx = 0.0f, fb = 0.0f, fo = 0.0f, cut = 0.0f, g = 0.0f, nd = 1e9f, nr = 1.0f;
    const float z = 0.045f;
    uint32_t i;
    for (i = 0; i < PL_CORPUS; i++) {
        const micro_patch_t *p = &e->c[i];
        const float dx = (float)p->x - e->cx, dy = (float)p->y - e->cy, d = dx * dx + dy * dy;
        float q, b, c, f;
        if (p->engine != ENG_FM)
            continue;
        if (d < nd)
            nd = d, nr = RATIO[p->pick % 14u];
        if (d > 12000.0f)
            continue;
        q = 1.0f / (d + 80.0f);
        q *= q;
        b = (float)p->b * (1.0f / 255.0f), c = (float)p->c * (1.0f / 255.0f), f = (float)p->d * (1.0f / 255.0f);
        w += q, idx += q * 8.0f * b * b, fb += q * 0.45f * c * c, fo += q * (f > 0.4f ? (f - 0.4f) * (1.0f / 0.6f) : 0.0f);
        cut += q * (float)p->cutoff, g += q * (float)p->level * (1.0f / 28.0f);
    }
    if (w > 0.0f) {
        w = 1.0f / w;
        e->sm_idx += z * (idx * w - e->sm_idx), e->sm_fb += z * (fb * w - e->sm_fb), e->sm_fold += z * (fo * w - e->sm_fold);
        e->sm_cut += z * (cut_hz((uint32_t)(int32_t)(cut * w)) - e->sm_cut), e->sm_gain += z * (fm_minf(g * w, 2.0f) - e->sm_gain);
    }
    e->sm_ratio += z * (nr - e->sm_ratio);
    for (i = 0; i < PL_NOTES; i++) {
        voice_t *v = &e->v[PL_GRAINV + i];
        const note_t *n = &e->n[i];
        if (alive(n) && !v->on) {
            static const micro_patch_t STEADY = {0, 0, ENG_FM, 0, 0, 0, 0, 1, 0, 255, 200, 1};
            v->fade_d = 0.0f;
            start(e, v, &STEADY, note_hz(e, grain_note(e, (uint32_t)n->note, 0)), 1.0f, 1.0f, 1.0f, ((float)(int32_t)i - 1.5f) * 0.3f, 0);
            v->env_k = 1.0f;
        }
        if (!v->on)
            continue;
        if (alive(n))
            v->hz = note_hz(e, grain_note(e, (uint32_t)n->note, 0));
        v->ratio = e->sm_ratio, v->fb = e->sm_fb, v->gain = e->sm_gain * 0.55f;
        v->fold = e->sm_fold * fm_minf(1.0f, 700.0f / v->hz);
        v->idx_to = fm_minf(e->sm_idx, fm_maxf(0.0f, (0.5f * PL_SR - v->hz) / (v->hz * v->ratio) - 2.6f));
        v->lp_k = 1.0f - fm_expf(-6.2831853f / PL_SR * fm_minf(e->sm_cut * fm_sqrtf(v->hz * (1.0f / 261.63f)), 0.45f * PL_SR));
    }
}
void pl_begin(pl_t *e)
{
    static const float OWN[PL_NOTES] = {1.0f, 0.87f, 1.13f, 0.94f};
    uint32_t i, k, n = 0;
    float a, down;                                       /* ATTACK in seconds; RELEASE's fall in a control step */
    int steady;
    if (e->pending_set) {                                /* another scene: the notes play on, in its sound */
        const uint8_t was = e->s.p[P_RHYTHM];
        e->s = e->pending;
        e->pending_set = 0;
        if (e->s.p[P_RHYTHM] != was)
            e->clk = 0.0f;
    }
    if (e->panic) {
        e->panic = e->pedal = 0;
        e->bend_to = e->wheel = 0.0f;
        pl_all_cut(e);
        for (i = 0; i < PL_VOICES; i++)
            e->v[i].on = 0, e->v[i].fade_d = 0.0f, e->v[i].fade_at = 255u;
        for (i = 0; i < PL_ECHO; i++)
            e->mem->el[i] = e->mem->er[i] = 0;
        e->rl[0] = e->rl[1] = e->rl[2] = e->rl[3] = 0.0f;
        for (i = 0; i < 1427u; i++) e->mem->d0[i] = 0.0f;
        for (i = 0; i < 1877u; i++) e->mem->d1[i] = 0.0f;
        for (i = 0; i < 2311u; i++) e->mem->d2[i] = 0.0f;
        for (i = 0; i < 2879u; i++) e->mem->d3[i] = 0.0f;
    }
    if (e->deal_loop)
        for (e->deal_loop = 0, i = 0; i < PL_LOOP; i++)
            e->loop[i] = deal(e);
    if (e->latch != (uint8_t)e->latched) {
        e->latched = e->latch;
        if (!e->latch) {
            src_held(e);
            if (e->prog && !e->nsrc)
                pl_all_off(e);
            else if (e->prog)
                home_set(e);
        }
        for (i = 0; i < PL_NOTES && !e->latch && !e->prog; i++)  /* the latch off: what no key holds ends */
            if (e->n[i].gate && !e->n[i].held)
                release(e, &e->n[i]);
    }
    if (e->shed) {                                       /* overload: the oldest note goes, and one fewer until it has been quiet */
        note_t *old = 0;
        e->shed = 0;
        if (e->cap > 1u)
            e->cap--;
        for (i = 0; i < PL_NOTES; i++)
            if (e->n[i].gate && (!old || (int32_t)(e->n[i].age - old->age) < 0))
                old = &e->n[i];
        for (i = 0; i < PL_NOTES; i++)
            if (e->n[i].tail)                            /* (what only dies away goes first) */
                cut(e, &e->n[i], REL_SHORT);
        if (old && pl_gated(e) > e->cap)
            cut(e, old, REL_SHORT);
    } else if (e->cap < PL_NOTES && pl_quiet(e)) {
        e->cap = PL_NOTES;
    }
    if (e->prog != prog_wanted(e))
        prog_on_off(e);
    else if (e->prog && e->nsrc && pl_gated(e))
        chord_set(e);                                    /* (a knob may have turned: the chord, the voicing, the scale) */
    if (e->host_bpm > 0.0f)
        e->bpm = e->host_bpm;
    else if (!clocked(e))
        e->bpm = (float)e->s.p[P_TEMPO];
    while (e->q_r != e->q_w) {
        const uint32_t at = e->q_r % sizeof e->q_note;
        if (e->q_vel[at]) pl_note_hit(e, e->q_note[at], e->q_vel[at]);
        else pl_note_off(e, e->q_note[at]);
        e->q_r++;
    }
    if (e->lifted && e->frames - e->lift_at > (uint32_t)(0.15f * PL_SR)) {               /* some keys stayed: the lowest is home */
        e->lifted = 0;
        if (e->prog && e->nsrc && pl_gated(e))
            home_set(e), chord_set(e);
    }
    if (e->bend != e->bend_to) {                         /* what sounds bends too (a string only from its next grain) */
        const float d = e->bend_to - e->bend, by = fm_fabsf(d) < 0.002f ? d : d * 0.35f, ratio = fm_exp2f(by * (1.0f / 12.0f));
        e->bend = fm_fabsf(d) < 0.002f ? e->bend_to : e->bend + by;
        for (i = 0; i < PL_VOICES; i++)
            e->v[i].hz *= ratio;
    }
    steady = e->s.p[P_PICK] == PICK_SMOOTH;
    a = pl_attack_s(e->s.p[P_ATTACK]), down = fm_expf(-6.9f * STEP_S / pl_release_s(e->s.p[P_RELEASE]));
    for (k = 0; k < PL_STEPS; k++) {
        const float rate = pl_rate(&e->s, e->bpm);
        float accent;
        uint32_t at;
        move(e);
        swells(e, k, a, down);
        for (i = 0; i < PL_NOTES; i++)
            if (e->n[i].pend && !e->v[i * 2u + (e->n[i].cur ^ 1u)].on) {
                const pick_t p = {e->n[i].pend_i, e->n[i].pend_st};
                fire(e, &e->n[i], p, k, (float)e->n[i].pend_acc * (1.0f / 255.0f));
            }
        if (e->prog && pl_gated(e) && (steady || e->s.p[P_RHYTHM] == RHY_FREE)) {        /* no steps to count: time itself */
            prog_time(e);
            e->pg_pos += e->bpm * (48.0f / 60.0f) * STEP_S;
        }
        if (steady || !pl_alive(e))
            continue;
        if (!e->s.p[P_CLOCKS]) {
            if (tick(e, &e->clk, &e->step, rate, &at)) {
                e->beat = (uint8_t)(at % (e->s.p[P_RHYTHM] == RHY_EUCLID ? e->s.p[P_STEPS] : 16u));
                if (e->s.p[P_RHYTHM] != RHY_FREE) {      /* the chord changes exactly with a step, sounding or not */
                    prog_time(e);
                    e->pg_pos += (float)UNITS[e->s.p[P_DIV] % 9u];
                }
                if (sounds(e, at, 0, &accent)) {
                    const pick_t p = choose(e, &e->last, e->recent, &e->nrec, at);
                    for (i = 0; i < PL_NOTES; i++)
                        if (alive(&e->n[i]))
                            fire(e, &e->n[i], p, k, accent);
                }
            }
        } else {                                         /* each note its own: a little off in FREE, turned in EUCLID */
            const int free_ = e->s.p[P_RHYTHM] == RHY_FREE;
            uint32_t lead = 0;
            while (lead < PL_NOTES - 1u && !alive(&e->n[lead]))
                lead++;
            for (i = 0; i < PL_NOTES; i++) {
                note_t *q = &e->n[i];
                if (!alive(q) || !tick(e, &q->clk, &q->step, free_ ? rate * OWN[i] : rate, &at))
                    continue;
                if (i == lead && !free_) {
                    prog_time(e);
                    e->pg_pos += (float)UNITS[e->s.p[P_DIV] % 9u];
                }
                if (!i)
                    e->beat = (uint8_t)(at % (e->s.p[P_RHYTHM] == RHY_EUCLID ? e->s.p[P_STEPS] : 16u));
                if (sounds(e, at, i * 3u, &accent))
                    fire(e, q, choose(e, &q->last, q->recent, &q->nrec, at + i * 3u), k, accent);
            }
        }
    }
    if (steady) {
        for (i = 0; i < PL_GRAINV; i++)
            fade_out(&e->v[i], 0, 40.0f);
        smooth(e);
    } else {
        for (i = PL_GRAINV; i < PL_VOICES; i++)
            fade_out(&e->v[i], 0, 40.0f);
    }
    e->ndeal[0] = e->ndeal[1] = 0;
    for (i = 0; i < PL_VOICES; i++)                      /* dealt out in turn, so each core has half */
        if (e->v[i].on) {
            k = n++ & 1u;
            e->deal[k][e->ndeal[k]++] = (uint8_t)i;
            if (e->v[i].own)
                for (k = 0; k < PL_STEPS; k++)
                    e->v[i].swell[k] = e->n[i < PL_GRAINV ? i / 2u : i - PL_GRAINV].ev[k];
            else
                for (k = 0; k + 1u < PL_STEPS; k++)
                    e->v[i].swell[k] = e->v[i].swell[PL_STEPS - 1u];
        }
    e->frames += PL_BLOCK;
}

/* ------------------------------------------------------------ the engines --- */
RAM_CODE static void r_fm(voice_t *restrict v, const float *restrict sine, float *restrict t, uint32_t inc)
{
    const uint32_t inc2 = (uint32_t)(int32_t)((float)(int32_t)(inc >> 1) * fm_minf(v->ratio, 1073741824.0f / (float)(int32_t)((inc >> 1) + 1u))) << 1;
    uint32_t p = v->ph, q = v->ph2, i;
    float z1 = v->z1, z2 = v->z2, ix = v->idx;
    const float to = v->idx_to * TURNS * (0.25f + 0.75f * v->env), dx = (to - ix) * (1.0f / (float)PL_STEP), fb = v->fb * 0.5f, fo = v->fold,
                pre = (1.0f + 5.0f * fo) * 0.8f, bias = 0.1f * fo, wet = fm_minf(1.0f, 2.0f * fo);
    for (i = 0; i < PL_STEP; i++) {
        const float x = look(sine, q + turn((z1 + z2) * fb));
        z2 = z1, z1 = x;
        t[i] = look(sine, p + turn(x * ix));
        ix += dx;
        p += inc, q += inc2;
    }
    if (fo > 0.004f)
        for (i = 0; i < PL_STEP; i++)
            t[i] += (fold1(t[i] * pre + bias) - bias - t[i]) * wet;
    v->ph = p, v->ph2 = q, v->z1 = z1, v->z2 = z2, v->idx = to;
}
RAM_CODE static void r_wave(voice_t *restrict v, const float *restrict a, const float *restrict b, float *restrict t, uint32_t inc)
{
    const uint32_t inc2 = v->det == 1.0f ? 0u : (uint32_t)(int32_t)((float)(int32_t)(inc >> 1) * v->det) << 1;
    uint32_t p = v->ph, q = v->ph2, i;
    float m = v->mix;
    const float to = 1.0f - v->env * (1.0f - v->mix_lo), dm = (to - m) * (1.0f / (float)PL_STEP);
    if (!inc2) {
        for (i = 0; i < PL_STEP; i++, m += dm, p += inc) {
            const float x = look8(a, p);
            t[i] = x + (look8(b, p) - x) * m;
        }
    } else {
        for (i = 0; i < PL_STEP; i++, m += dm, p += inc, q += inc2) {
            const float x = look8(a, p) + look8(a, q);
            t[i] = 0.65f * (x + (look8(b, p) + look8(b, q) - x) * m);
        }
    }
    v->ph = p, v->ph2 = q, v->mix = to;
}
RAM_CODE static void r_pluck(voice_t *restrict v, float *restrict s, float *restrict t)
{
    uint32_t i, w = v->w, rng = v->rng;
    const uint32_t len = v->len;
    const float fr = 1.0f - v->frac, k = v->damp, g = v->loss, flip = v->flip;
    float was = v->z1;
    for (i = 0; i < PL_STEP; i++) {
        const uint32_t next = w + 1u < len ? w + 1u : 0u;
        const float o = s[w] + (s[next] - s[w]) * fr;
        float y = (o + (was - o) * k) * g;
        was = o;
        if (flip > 0.0f && uni(&rng) < flip)             /* a string that forgets which way it swings: a drum */
            y = -y;
        s[w] = y;
        w = next;
        t[i] = o;
    }
    v->w = w, v->z1 = was, v->rng = rng;
}
RAM_CODE static void r_noise(voice_t *restrict v, float *restrict t)
{
    uint32_t i, at = v->hold_at, rng = v->rng;
    float a1 = v->s[0], a2 = v->s[1], b1 = v->s[2], b2 = v->s[3], h = v->hold;
    const float c0 = v->k[0], c1 = v->k[1], rr = v->k[2], g = v->k[3], d = v->breath;
    for (i = 0; i < PL_STEP; i++) {
        float y, z;
        if (!at)
            at = v->hold_n, h = bip(rnd(&rng)) * g;
        at--;
        y = h + c0 * a1 - rr * a2;
        a2 = a1, a1 = y;
        z = h + c1 * b1 - rr * b2;
        b2 = b1, b1 = z;
        t[i] = y + z * d;
    }
    v->s[0] = fm_flush(a1), v->s[1] = fm_flush(a2), v->s[2] = fm_flush(b1), v->s[3] = fm_flush(b2);
    v->hold = h, v->hold_at = at, v->rng = rng;
}
RAM_CODE static void r_voice(voice_t *restrict v, float *restrict t, uint32_t inc)
{
    const float q = 1.0f - v->env, *pulse = v->pulse, br = v->breath;
    const float f0 = v->f0[0] + (v->f1[0] - v->f0[0]) * q, f1 = v->f0[1] + (v->f1[1] - v->f0[1]) * q, f2 = v->f0[2] + (v->f1[2] - v->f0[2]) * q;
    float a = v->s[0], b = v->s[1], c = v->s[2], d = v->s[3], g = v->s[4], h = v->s[5];
    uint32_t i, p = v->ph, rng = v->rng;
    for (i = 0; i < PL_STEP; i++, p += inc) {
        const float x = look8(pulse, p) + bip(rnd(&rng)) * 0.5f * br;
        a += f0 * b, b += f0 * (x - a - 0.1f * b);
        c += f1 * d, d += f1 * (x - c - 0.1f * d);
        g += f2 * h, h += f2 * (x - g - 0.1f * h);
        t[i] = b + 0.7f * d + 0.4f * h;
    }
    v->s[0] = fm_flush(a), v->s[1] = fm_flush(b), v->s[2] = fm_flush(c), v->s[3] = fm_flush(d), v->s[4] = fm_flush(g), v->s[5] = fm_flush(h);
    v->ph = p, v->rng = rng;
}
RAM_CODE static void voice_block(pl_mem_t *restrict m, voice_t *restrict v, float *restrict l, float *restrict r)
{
    float t[PL_STEP];
    uint32_t k, i;
    for (k = v->from; k < PL_STEPS; k++) {
        const float hz = v->drop > 0.01f ? fm_minf(v->hz * fm_exp2f(v->drop * (1.0f / 12.0f)), 0.45f * PL_SR) : v->hz;
        const uint32_t inc = inc_of(hz);
        float *restrict ol = l + k * PL_STEP, *restrict or = r + k * PL_STEP;
        float amp, to, d, y = v->lp, fade_to = v->fade;
        const float lk = v->lp_k, pl = v->pl, pr = v->pr;
        v->drop *= 0.94137f;                             /* a 12 ms fall */
        switch (v->engine) {
        case ENG_FM: r_fm(v, m->sine, t, inc); break;
        case ENG_WAVE: r_wave(v, m->wa[v->buf], m->wb[v->buf], t, inc); break;
        case ENG_PLUCK: r_pluck(v, m->string[v->buf], t); break;
        case ENG_NOISE: r_noise(v, t); break;
        default: r_voice(v, t, inc); break;
        }
        v->env *= v->env_k;
        if (v->fade_d > 0.0f && (v->fade_at == 255u || k >= v->fade_at)) {
            fade_to = v->fade - v->fade_d * (float)PL_STEP;
            if (fade_to < 0.001f)
                fade_to = 0.0f;
        }
        amp = v->amp;
        to = v->env * v->gain * fade_to * v->swell[k];                /* the first step ramps up from nothing: 0.7 ms */
        d = (to - amp) * (1.0f / (float)PL_STEP);
        for (i = 0; i < PL_STEP; i++) {
            float o;
            y += lk * (t[i] - y);
            o = y * amp;
            amp += d;
            ol[i] += o * pl;
            or[i] += o * pr;
        }
        v->lp = fm_flush(y), v->amp = to, v->fade = fade_to, v->n++;
        if (fade_to <= 0.0f || v->env < 0.0001f) {
            v->on = 0;
            v->fade_d = 0.0f;
            break;
        }
    }
    v->from = 0;
    v->fade_at = 255u;
}
void pl_voices(pl_t *e, uint32_t core)
{
    float *l = e->bus[core][0], *r = e->bus[core][1];
    uint32_t i;
    for (i = 0; i < PL_BLOCK; i++)
        l[i] = r[i] = 0.0f;
    for (i = 0; i < e->ndeal[core]; i++)
        FAR(voice_block)(e->mem, &e->v[e->deal[core][i]], l, r);
}

/* ------------------------------------------------------------ the effects --- */
RAM_CODE static void fx_drive(float *restrict l, float *restrict r, float amt, float make)
{
    const float g = 1.0f + amt * amt * 24.0f, b = 0.15f * amt, off = soft(b);
    uint32_t i;
    for (i = 0; i < PL_BLOCK; i++)
        l[i] = (soft(l[i] * g + b) - off) * make, r[i] = (soft(r[i] * g + b) - off) * make;
}
RAM_CODE static void fx_crush(pl_t *restrict e, float amt, float q)
{
    const float hold = 1.0f + amt * amt * 22.0f, per = 1.0f / q;
    float x = e->hx, y = e->hy, n = e->hn;
    uint32_t i;
    for (i = 0; i < PL_BLOCK; i++) {
        n -= 1.0f;
        if (n <= 0.0f) {
            n += hold;
            x = fm_floorf(e->l[i] * q + 0.5f) * per, y = fm_floorf(e->r[i] * q + 0.5f) * per;
        }
        e->l[i] = x, e->r[i] = y;
    }
    e->hx = x, e->hy = y, e->hn = n;
}
INL float tape(const int16_t *t, uint32_t w, float back)
{
    const int32_t n = (int32_t)back;
    const float f = back - (float)n;
    uint32_t a = w + PL_ECHO - (uint32_t)n, b;
    if (a >= PL_ECHO) a -= PL_ECHO;
    b = a ? a - 1u : PL_ECHO - 1u;
    return ((float)t[a] + ((float)t[b] - (float)t[a]) * f) * (1.0f / 16384.0f);
}
INL int16_t cut16(float x) { return (int16_t)(int32_t)(soft(x) * 16383.0f); }
RAM_CODE static void fx_echo(pl_t *restrict e, float amt, float tl, float tr, float dl, float dr)
{
    int16_t *restrict el = e->mem->el, *restrict er = e->mem->er;
    const float fb = 0.35f + 0.45f * amt, wet = 0.8f * amt;
    float a = e->e_l, b = e->e_r;
    uint32_t i, w = e->e_w;
    for (i = 0; i < PL_BLOCK; i++) {
        const float x = tape(el, w, tl), y = tape(er, w, tr);
        tl += dl, tr += dr;
        a += 0.28f * (x - a);
        b += 0.28f * (y - b);
        el[w] = cut16(e->l[i] + b * fb);
        er[w] = cut16(e->r[i] + a * fb);
        if (++w >= PL_ECHO) w = 0;
        e->l[i] += x * wet;
        e->r[i] += y * wet;
    }
    e->e_l = fm_flush(a), e->e_r = fm_flush(b), e->e_w = w;
}
RAM_CODE static void fx_space(pl_t *restrict e, float amt)       /* four delays feeding each other */
{
    float *restrict d0 = e->mem->d0, *restrict d1 = e->mem->d1, *restrict d2 = e->mem->d2, *restrict d3 = e->mem->d3;
    float a = e->rl[0], b = e->rl[1], c = e->rl[2], d = e->rl[3];
    uint32_t i, p0 = e->ri[0], p1 = e->ri[1], p2 = e->ri[2], p3 = e->ri[3];
    const float g = 0.72f + 0.24f * amt, wet = 0.7f * amt;
    for (i = 0; i < PL_BLOCK; i++) {
        const float x = (e->l[i] + e->r[i]) * 0.35f, o0 = d0[p0], o1 = d1[p1], o2 = d2[p2], o3 = d3[p3], h = (o0 + o1 + o2 + o3) * 0.5f;
        a += 0.45f * (o0 - h - a), b += 0.45f * (o1 - h - b), c += 0.45f * (o2 - h - c), d += 0.45f * (o3 - h - d);
        d0[p0] = x + a * g, d1[p1] = b * g - x, d2[p2] = x + c * g, d3[p3] = d * g - x;
        if (++p0 >= 1427u) p0 = 0;
        if (++p1 >= 1877u) p1 = 0;
        if (++p2 >= 2311u) p2 = 0;
        if (++p3 >= 2879u) p3 = 0;
        e->l[i] += (o0 + o2) * wet;
        e->r[i] += (o1 + o3) * wet;
    }
    e->rl[0] = fm_flush(a), e->rl[1] = fm_flush(b), e->rl[2] = fm_flush(c), e->rl[3] = fm_flush(d);
    e->ri[0] = p0, e->ri[1] = p1, e->ri[2] = p2, e->ri[3] = p3;
}
/* The compressor: how loud it is now (both sides together, 3 ms up, 150 ms down) sets a gain. Over THR it turns down; what that
 * takes is given back, so that a chord at REF stays as loud as it was and a single quiet note comes up to it.
 * The limiter: each 32 frames wait 0.7 ms, while the next are looked at, so its gain is down before the peak comes. Between two
 * marks it goes in a line, and each mark is low enough for the frames on both its sides: nothing passes CEIL, nothing clips. */
#define THR (-5.65f)                     /* log2: -34 dB */
#define REF (-1.744f)                    /* -10.5 dB: how loud a chord is while it is loud */
#define CEIL 0.85f
RAM_CODE static float dynamics(pl_t *restrict e, float amt)
{
    float env = e->c_env, cg = e->c_gain, lim = e->lim, pk = 0.0f, low = 1.0f;
    uint32_t k, i;
    for (k = 0; k < PL_STEPS; k++) {
        float *restrict l = e->l + k * PL_STEP, *restrict r = e->r + k * PL_STEP;
        float ms = 0.0f, top = 0.0f, to = 1.0f, d, need;
        for (i = 0; i < PL_STEP; i++)
            ms += l[i] * l[i] + r[i] * r[i];
        ms *= 0.5f / (float)PL_STEP;
        env += (ms > env ? 0.22f : 0.0048f) * (ms - env);
        if (amt > 0.0f)
            to = fm_minf(4.0f, fm_exp2f(amt * ((REF - THR) - fm_maxf(0.0f, 0.5f * fm_log2f(env + 1e-9f) - THR))));     /* 12 dB up at most */
        d = (to - cg) * (1.0f / (float)PL_STEP);
        for (i = 0; i < PL_STEP; i++) {
            cg += d;
            l[i] *= cg, r[i] *= cg;
            top = fm_maxf(top, fm_maxf(fm_fabsf(l[i]), fm_fabsf(r[i])));
        }
        cg = to;
        need = top > CEIL ? CEIL / top : 1.0f;           /* what these frames need; e->need: what the waiting ones do */
        to = fm_minf(fm_minf(e->need, need), lim + (1.0f - lim) * 0.012f);
        d = (to - lim) * (1.0f / (float)PL_STEP);
        for (i = 0; i < PL_STEP; i++) {
            const float x = l[i], y = r[i];
            lim += d;
            l[i] = e->ll[i] * lim, r[i] = e->lr[i] * lim;
            e->ll[i] = x, e->lr[i] = y;
            pk = fm_maxf(pk, fm_maxf(fm_fabsf(l[i]), fm_fabsf(r[i])));
        }
        lim = to;
        low = fm_minf(low, lim);
        e->need = need;
    }
    e->c_env = fm_flush(env), e->c_gain = cg, e->lim = lim;
    e->squeeze = cg;
    e->held_back = fm_minf(low, e->held_back + (1.0f - e->held_back) * 0.004f);         /* a peak is over in milliseconds: the meter falls back in a second */
    return pk;
}
RAM_CODE static void finish(pl_t *restrict e, float lvl)
{
    float x1 = e->ox, y1 = e->oy, a = e->dx, b = e->dy, g = e->m_lvl;
    const float dg = (lvl - g) * (1.0f / (float)PL_BLOCK);
    uint32_t i;
    for (i = 0; i < PL_BLOCK; i++) {
        const float x = e->l[i], y = e->r[i];
        a = x - x1 + 0.9985f * a, b = y - y1 + 0.9985f * b;      /* DC out: 10 Hz */
        x1 = x, y1 = y;
        g += dg;
        e->l[i] = a * g, e->r[i] = b * g;
    }
    e->ox = x1, e->oy = y1, e->dx = fm_flush(a), e->dy = fm_flush(b), e->m_lvl = lvl;
}
/* where the echo's two heads are to be. They glide there, as a tape's would. A MIDI clock's tempo trembles by half a
 * percent: only a change over 1.2 % moves them */
static float echo_to(const pl_t *e, int right)
{
    const float beats = pl_echo_beats(e->s.p[P_ECHOTIME], right);
    float t = beats * 60.0f * PL_SR / e->eb;
    if (beats <= 0.0f)
        return (right ? 0.43f : 0.31f) * PL_SR;
    while (t > (float)PL_ECHO - 400.0f)                  /* (the wobble needs 195 more) */
        t *= 0.5f;
    return t;
}
static void echo_time(pl_t *e)
{
    float l, r;
    if (!clocked(e) || e->host_bpm > 0.0f || fm_fabsf(e->bpm - e->eb) > 0.012f * e->eb)
        e->eb = e->bpm;
    l = echo_to(e, 0) - e->et_l, r = echo_to(e, 1) - e->et_r;
    e->et_l += fm_fabsf(l) < 0.05f ? l : l * 0.03f;      /* some 100 ms */
    e->et_r += fm_fabsf(r) < 0.05f ? r : r * 0.03f;
}
void pl_end(pl_t *e)
{
    const uint8_t *p = e->s.p;
    uint32_t i;
    float pk;
    for (i = 0; i < PL_BLOCK; i++) {
        e->l[i] = (e->bus[0][0][i] + e->bus[1][0][i]) * 0.42f;
        e->r[i] = (e->bus[0][1][i] + e->bus[1][1][i]) * 0.42f;
    }
    if (p[P_DRIVE]) {
        const float a = (float)p[P_DRIVE] * (1.0f / 127.0f);
        FAR(fx_drive)(e->l, e->r, a, fm_exp2f(-0.55f * fm_log2f(1.0f + a * a * 24.0f)));
    }
    if (p[P_CRUSH]) {
        const float a = (float)p[P_CRUSH] * (1.0f / 127.0f);
        FAR(fx_crush)(e, a, fm_exp2f(12.0f - 8.0f * a));
    }
    if (p[P_ECHO] && e->fx_idle < 255u) {
        const float a = (float)p[P_ECHO] * (1.0f / 127.0f), md = PL_SR * (0.0004f + 0.004f * a), per = (float)PL_BLOCK / PL_SR;
        const float was_l = e->et_l, was_r = e->et_r, s0 = fm_sin_turns(e->lo1), s1 = fm_sin_turns(e->lo2);
        float t0, u0;
        echo_time(e);
        e->lo1 += 0.7f * per, e->lo2 += 0.96f * per;
        if (e->lo1 >= 1.0f) e->lo1 -= 1.0f;
        if (e->lo2 >= 1.0f) e->lo2 -= 1.0f;
        t0 = was_l + md * s0, u0 = was_r + md * s1;
        FAR(fx_echo)(e, a, t0, u0, (e->et_l + md * fm_sin_turns(e->lo1) - t0) * (1.0f / (float)PL_BLOCK),
                     (e->et_r + md * fm_sin_turns(e->lo2) - u0) * (1.0f / (float)PL_BLOCK));
    }
    if (p[P_SPACE] && e->fx_idle < 255u)
        FAR(fx_space)(e, (float)p[P_SPACE] * (1.0f / 127.0f));
    {
        const float v = (float)p[P_LEVEL] * (1.0f / 100.0f);
        FAR(finish)(e, 1.35f * CEIL * v * v);
        pk = FAR(dynamics)(e, (float)p[P_COMPRESS] * 0.009f);        /* 100 %: ten to one */
    }
    e->peak = pk > e->peak ? pk : e->peak * 0.97f;
    if (pk > 0.0002f)
        e->silent = 0, e->fx_idle = 0;
    else {
        if (e->silent < 0x40000000u)
            e->silent += PL_BLOCK;
        if (e->ndeal[0])
            e->fx_idle = 0;
        else if (e->fx_idle < 255u)                      /* 0.74 s with nothing in or out: the effects rest */
            e->fx_idle++;
    }
    if (e->hush || e->hg < 1.0f) {                       /* down and up again in 8 ms. All goes on underneath, and pl_quiet hears it */
        const float d = e->hush ? -1.0f / 353.0f : 1.0f / 353.0f;
        for (i = 0; i < PL_BLOCK; i++) {
            e->hg = fm_clampf(e->hg + d, 0.0f, 1.0f);
            e->l[i] *= e->hg, e->r[i] *= e->hg;
        }
    }
    e->hushed = e->hg > 0.0f ? 0u : e->hushed + PL_BLOCK;
}
void pl_block(pl_t *e)
{
    pl_begin(e);
    pl_voices(e, 0);
    pl_voices(e, 1);
    pl_end(e);
}

#ifdef PL_TOOLS
void pl_render_patch(pl_t *e, const micro_patch_t *p, float hz, float len, float stretch, float *out, uint32_t n)
{
    static float r[PL_BLOCK];
    voice_t *v = &e->v[0];
    uint32_t i, k;
    v->fade_d = 0.0f;
    v->rng = 0x9E3779B9u;
    start(e, v, p, hz, len, stretch, 1.0f, -1.0f, 0);
    for (i = 0; i < PL_STEPS; i++)
        v->swell[i] = 1.0f;
    v->pl = 1.0f;
    for (i = 0; i + PL_BLOCK <= n; i += PL_BLOCK) {
        for (k = 0; k < PL_BLOCK; k++)
            out[i + k] = 0.0f;
        if (v->on)
            voice_block(e->mem, v, out + i, r);
    }
    v->on = 0;
}
#endif
