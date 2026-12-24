/* SPDX-License-Identifier: MPL-2.0 */
/* Pleroma: every parameter in one table, how each value reads, the scales and the 16 scenes built in. */
#include "pl_engine.h"

const param_t PARAM[P_N] = {
    [P_X] = {"DARK-BRIGHT", "Where on the map: left is dark, right is bright.", 0, 255, 128},
    [P_Y] = {"CALM-NOISY", "Where on the map: down is steady, up is noisy and snappy.", 0, 255, 100},
    [P_RATE] = {"GRAIN RATE", "Slow: separate hits. Over 30 a second they fuse into one texture.", 0, 127, 30},
    [P_SCATTER] = {"SCATTER", "How far from the cursor a grain may come. 0 takes only the nearest.", 0, 127, 40},
    [P_PICK] = {"PICK", "", 0, PICKS - 1, 0},
    [P_MOVE] = {"MOVE", "The cursor by itself: a circle, or a slow drift.", 0, MOVES - 1, 0},
    [P_SPEED] = {"SPEED", "How fast the cursor moves by itself.", 0, 127, 30},
    [P_SIZE] = {"SIZE", "How far the cursor strays from where you put it.", 0, 127, 45},
    [P_STRETCH] = {"STRETCH", "0: each grain dies away as it likes, with gaps. Up: it lasts until the next.", 0, 127, 40},
    [P_CHANGE] = {"CHANGE", "How often LOOP swaps one of its eight steps. 0 repeats for ever.", 0, 100, 10},
    [P_CLOCKS] = {"CLOCKS", "SHARED: a chord pulses together. OWN: each note goes its own way.", 0, 1, 0},
    [P_PRESS] = {"PRESSURE", "Lean on one of the lowest 20 keys to widen the scatter by this much.", 0, 127, 60},
    [P_RHYTHM] = {"RHYTHM", "FREE runs at GRAIN RATE. GRID keeps to the tempo. EUCLID spreads hits over steps.", 0, RHYTHMS - 1, 0},
    [P_TEMPO] = {"TEMPO", "Beats a minute. A MIDI clock coming in takes over.", 40, 240, 120},
    [P_DIV] = {"STEP", "How long a step is. T is a triplet.", 0, 8, 4},
    [P_SWING] = {"SWING", "Every second step comes late.", 0, 100, 0},
    [P_STEPS] = {"STEPS", "The length of the pattern.", 1, 16, 16},
    [P_HITS] = {"HITS", "How many of its steps sound, spread as evenly as they go.", 1, 16, 7},
    [P_ROTATE] = {"ROTATE", "Where the pattern begins.", 0, 15, 0},
    [P_ACCENT] = {"ACCENT", "The first hit stands out over the others.", 0, 100, 30},
    [P_KEY] = {"KEY", "The scale's first note.", 0, 11, 0},
    [P_SCALE] = {"SCALE", "Keeps every note in tune with the key, yours too. OFF leaves yours alone.", 0, PL_SCALES - 1, 0},
    [P_SPREAD] = {"NOTE SPREAD", "Grains leap up to this far above your note, on the scale. 0: none do.", 0, 24, 0},
    [P_SHIFT] = {"TRANSPOSE", "Everything up or down, before the scale.", 0, 48, 24},
    [P_DRIVE] = {"DRIVE", "Warmth, then dirt.", 0, 127, 0},
    [P_CRUSH] = {"CRUSH", "An old sampler: fewer steps, slower.", 0, 127, 0},
    [P_ECHO] = {"ECHO", "Two tapes that wobble.", 0, 127, 25},
    [P_SPACE] = {"SPACE", "The room around it.", 0, 127, 35},
    [P_ENGINES] = {"ENGINES", "", 1, 31, 31},
    [P_LEVEL] = {"LEVEL", "This scene's loudness.", 0, 127, 100},
};

const struct pl_scale SCALES[PL_SCALES] = {
    {"OFF", 0xFFF}, {"MAJOR", 2741}, {"MINOR", 1453}, {"HARM MINOR", 2477}, {"DORIAN", 1709}, {"PHRYGIAN", 1451}, {"LYDIAN", 2773},
    {"MIXOLYDIAN", 1717}, {"MAJ PENTA", 661}, {"MIN PENTA", 1193}, {"BLUES", 1257}, {"HIRAJOSHI", 397}, {"WHOLE TONE", 1365}, {"FIFTHS", 129}};

static char *put(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *num(char *d, int32_t v)
{
    char t[8];
    uint32_t n = 0, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0) *d++ = '-';
    do t[n++] = (char)('0' + u % 10u); while (u /= 10u);
    while (n) *d++ = t[--n];
    *d = 0;
    return d;
}
void pl_param_text(const scene_t *s, uint32_t id, char *t)
{
    static const char *const PICK[PICKS] = {"LOOP", "CHAIN", "SCATTER", "SMOOTH"}, *const MOVE[MOVES] = {"OFF", "ORBIT", "WANDER"},
        *const RHY[RHYTHMS] = {"FREE", "GRID", "EUCLID"}, *const DIV[9] = {"1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64"},
        *const KEY[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const int32_t v = s->p[id];
    switch (id) {
    case P_PICK: put(t, PICK[v % PICKS]); break;
    case P_MOVE: put(t, MOVE[v % MOVES]); break;
    case P_RHYTHM: put(t, RHY[v % RHYTHMS]); break;
    case P_DIV: put(t, DIV[v % 9]); break;
    case P_KEY: put(t, KEY[v % 12]); break;
    case P_SCALE: put(t, SCALES[(uint32_t)v % PL_SCALES].name); break;
    case P_CLOCKS: put(t, v ? "OWN" : "SHARED"); break;
    case P_RATE: put(num(t, (int32_t)(pl_free_rate((uint32_t)v) + 0.5f)), "/S"); break;
    case P_STRETCH: if (v < 3) put(t, "NATURAL"); else if (v > 124) put(t, "FULL"); else put(num(t, v * 100 / 127), "%"); break;
    case P_CHANGE: case P_SWING: case P_ACCENT: put(num(t, v), "%"); break;
    case P_SPREAD: if (v) put(num(put(t, "+"), v), " ST"); else put(t, "NONE"); break;
    case P_SHIFT: num(v > 24 ? put(t, "+") : t, v - 24); break;
    case P_DRIVE: case P_CRUSH: case P_ECHO: case P_SPACE: if (!v) { put(t, "OFF"); break; }
        /* fall through */
    default: num(t, v); break;
    }
}

/* the scenes built in: a name, what differs from each parameter's own beginning, and the wave families lit (a bit each) */
typedef struct { const char *name; uint16_t fam; uint8_t set[40]; } fact_t;
#define E(f, w, p, n, v) ((f) | (w) << 1 | (p) << 2 | (n) << 3 | (v) << 4)
static const fact_t FACT[PL_NSCENES] = {
    {"FIRST LIGHT", 0xFFFF, {P_X, 120, P_Y, 90, P_RATE, 28, P_SCATTER, 55, P_STRETCH, 45, P_CHANGE, 8, P_ECHO, 45, P_SPACE, 45, P_SPREAD, 12, P_SCALE, 8, P_LEVEL, 112, 255}},
    {"MOSAIC GROOVE", 0xFFFF, {P_X, 120, P_Y, 130, P_RHYTHM, 1, P_TEMPO, 112, P_SCATTER, 60, P_STRETCH, 25, P_CHANGE, 6, P_DRIVE, 20, P_ECHO, 38, P_SPACE, 25, P_ACCENT, 45, P_LEVEL, 127, 255}},
    {"GLASS RAIN", 0x0068, {P_X, 190, P_Y, 70, P_RATE, 47, P_SCATTER, 55, P_PICK, 2, P_MOVE, 2, P_CLOCKS, 1, P_STRETCH, 12, P_ENGINES, E(1, 1, 1, 0, 0), P_ECHO, 57, P_SPACE, 75, P_SPREAD, 24, P_SCALE, 9, 255}},
    {"CHOIR SWARM", 0x0018, {P_X, 90, P_Y, 80, P_RATE, 75, P_SCATTER, 36, P_PICK, 1, P_MOVE, 1, P_SPEED, 15, P_CLOCKS, 1, P_STRETCH, 120, P_ENGINES, E(0, 1, 0, 0, 1), P_ECHO, 25, P_SPACE, 90, P_LEVEL, 80, 255}},
    {"BROKEN RADIO", 0xC000, {P_X, 170, P_Y, 190, P_RHYTHM, 2, P_TEMPO, 96, P_HITS, 9, P_SCATTER, 85, P_MOVE, 2, P_SPEED, 65, P_STRETCH, 32, P_CHANGE, 30, P_ENGINES, E(1, 1, 0, 1, 1), P_DRIVE, 70, P_CRUSH, 70, P_ECHO, 45, P_SPACE, 12, P_LEVEL, 122, 255}},
    {"BOWED METAL", 0xFFFF, {P_X, 110, P_Y, 60, P_RATE, 97, P_SCATTER, 27, P_PICK, 1, P_MOVE, 2, P_SPEED, 25, P_CLOCKS, 1, P_STRETCH, 127, P_ENGINES, E(1, 0, 1, 0, 0), P_DRIVE, 38, P_ECHO, 20, P_SPACE, 64, P_LEVEL, 78, 255}},
    {"13 MOONS", 0x0700, {P_X, 105, P_Y, 95, P_RHYTHM, 2, P_TEMPO, 104, P_STEPS, 13, P_HITS, 5, P_SCATTER, 50, P_STRETCH, 60, P_CHANGE, 4, P_SCALE, 4, P_KEY, 2, P_SPREAD, 12, P_ACCENT, 50, P_ECHO, 60, P_SPACE, 50, P_LEVEL, 127, 255}},
    {"KALIMBA CLOCK", 0xFFFF, {P_X, 175, P_Y, 105, P_RHYTHM, 2, P_TEMPO, 126, P_STEPS, 16, P_HITS, 11, P_SCATTER, 45, P_STRETCH, 8, P_ENGINES, E(1, 0, 1, 0, 0), P_SCALE, 8, P_SPREAD, 24, P_CHANGE, 5, P_ECHO, 50, P_SPACE, 40, P_LEVEL, 127, 255}},
    {"DEEP CURRENT", 0x0507, {P_X, 35, P_Y, 45, P_RHYTHM, 1, P_TEMPO, 100, P_DIV, 2, P_SCATTER, 35, P_SHIFT, 12, P_STRETCH, 90, P_DRIVE, 55, P_ENGINES, E(1, 1, 0, 0, 1), P_CHANGE, 10, P_ECHO, 25, P_SPACE, 25, P_LEVEL, 94, 255}},
    {"PAPER BIRDS", 0xFFFF, {P_X, 130, P_Y, 225, P_RATE, 40, P_SCATTER, 60, P_PICK, 2, P_MOVE, 2, P_CLOCKS, 1, P_STRETCH, 6, P_SCALE, 11, P_SPREAD, 24, P_ECHO, 70, P_SPACE, 80, P_LEVEL, 112, 255}},
    {"TELEGRAPH", 0xD002, {P_X, 200, P_Y, 40, P_RHYTHM, 1, P_TEMPO, 132, P_DIV, 6, P_SCATTER, 30, P_STRETCH, 5, P_ENGINES, E(0, 1, 0, 0, 0), P_CHANGE, 3, P_CRUSH, 45, P_ECHO, 40, P_SPACE, 10, P_LEVEL, 125, 255}},
    {"SLOW BREATH", 0x0018, {P_X, 80, P_Y, 210, P_RATE, 12, P_SCATTER, 50, P_PICK, 1, P_MOVE, 1, P_SPEED, 8, P_STRETCH, 127, P_ENGINES, E(0, 0, 0, 1, 1), P_ECHO, 40, P_SPACE, 105, P_LEVEL, 62, 255}},
    {"SMOOTH ORBIT", 0xFFFF, {P_X, 130, P_Y, 100, P_PICK, 3, P_MOVE, 1, P_SPEED, 20, P_SIZE, 85, P_ECHO, 45, P_SPACE, 60, 255}},
    {"BUZZ GARDEN", 0x3400, {P_X, 150, P_Y, 90, P_RATE, 120, P_SCATTER, 48, P_PICK, 2, P_MOVE, 1, P_SPEED, 22, P_STRETCH, 80, P_ENGINES, E(1, 1, 0, 0, 0), P_DRIVE, 25, P_ECHO, 15, P_SPACE, 45, P_LEVEL, 81, 255}},
    {"TIN PARADE", 0xC000, {P_X, 160, P_Y, 175, P_RHYTHM, 2, P_TEMPO, 118, P_STEPS, 8, P_HITS, 5, P_DIV, 4, P_SWING, 45, P_SCATTER, 70, P_STRETCH, 10, P_CHANGE, 12, P_CRUSH, 30, P_DRIVE, 40, P_ACCENT, 60, P_ECHO, 20, P_SPACE, 18, P_LEVEL, 122, 255}},
    {"FULLNESS", 0xFFFF, {P_X, 128, P_Y, 128, P_RATE, 88, P_SCATTER, 110, P_PICK, 2, P_MOVE, 2, P_SPEED, 12, P_SIZE, 100, P_CLOCKS, 1, P_STRETCH, 105, P_SCALE, 9, P_SPREAD, 19, P_ECHO, 55, P_SPACE, 110, P_LEVEL, 70, 255}},
};
void pl_scene_factory(uint32_t i, scene_t *s)
{
    const fact_t *f = &FACT[i % PL_NSCENES];
    uint32_t k;
    for (k = 0; k < sizeof *s; k++)
        ((uint8_t *)s)[k] = 0;
    for (k = 0; k < P_N; k++)
        s->p[k] = PARAM[k].def;
    for (k = 0; k + 1u < sizeof f->set && f->set[k] < P_N; k += 2u)
        s->p[f->set[k]] = f->set[k + 1u];
    for (k = 0; k < 16u; k++)
        s->waves[k] = f->fam >> k & 1u ? 0xFFu : 0u;
    for (k = 0; k + 1u < PL_NAME && f->name[k]; k++)
        s->name[k] = f->name[k];
    pl_scene_seal(s);
}
static uint16_t crc(const scene_t *s)
{
    const uint8_t *b = (const uint8_t *)s;
    uint32_t c = 0xFFFFu, i, k;
    for (i = 0; i < sizeof *s - 2u; i++)
        for (c ^= (uint32_t)b[i] << 8, k = 0; k < 8u; k++)
            c = (c & 0x8000u ? c << 1 ^ 0x1021u : c << 1) & 0xFFFFu;
    return (uint16_t)c;
}
void pl_scene_seal(scene_t *s) { s->version = SCENE_VERSION; s->rsv = 0; s->crc = crc(s); }
int pl_scene_valid(const scene_t *s)
{
    uint32_t i, any = 0;
    if (s->version != SCENE_VERSION || s->crc != crc(s) || s->name[PL_NAME - 1u])
        return 0;
    for (i = 0; i < P_N; i++)
        if (s->p[i] < PARAM[i].min || s->p[i] > PARAM[i].max)
            return 0;
    for (i = 0; i < sizeof s->waves; i++)
        any |= s->waves[i];
    return any != 0;
}
