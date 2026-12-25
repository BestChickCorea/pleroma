/* SPDX-License-Identifier: MPL-2.0 */
/* Pleroma: every parameter in one table, how each value reads, the scales and the 16 scenes built in. */
#include "pl_engine.h"
#define PL_REL_OLD 20                    /* 80 ms: every note's, before there was a RELEASE */
#define SCENE_NP_MIN 38u                  /* version 3 began with so many */
_Static_assert(P_N <= PL_PMAX && sizeof(scene_t) == 96u, "a scene's room");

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
    [P_KEY] = {"KEY", "The scale's first note. (With a chord progression, the key you hold is.)", 0, 11, 0},
    [P_SCALE] = {"SCALE", "Keeps every note in tune with the key, yours too. OFF leaves yours alone.", 0, PL_SCALES - 1, 0},
    [P_SPREAD] = {"NOTE SPREAD", "Grains leap up to this far above your note, on the scale. 0: none do.", 0, 24, 0},
    [P_SHIFT] = {"TRANSPOSE", "Everything up or down, before the scale.", 0, 48, 24},
    [P_DRIVE] = {"DRIVE", "Warmth, then dirt.", 0, 127, 0},
    [P_CRUSH] = {"CRUSH", "An old sampler: fewer steps, slower.", 0, 127, 0},
    [P_ECHO] = {"ECHO", "Two tapes that wobble.", 0, 127, 25},
    [P_SPACE] = {"SPACE", "The room around it.", 0, 127, 35},
    [P_ENGINES] = {"ENGINES", "", 1, 31, 31},
    [P_LEVEL] = {"LEVEL", "This scene's loudness.", 0, 127, 100},
    [P_PROG] = {"PROGRESSION", "Hold one key: it is home, 1, and the chords follow from it. SCALE sets the mood.", 0, PROGS - 1, 0},
    [P_EACH] = {"EACH LASTS", "How long a chord stays, at TEMPO. A bar is four beats.", 0, 4, 2},
    [P_CHORD] = {"CHORD", "How rich each chord is.", 0, CHORDS - 1, 0},
    [P_VOICING] = {"VOICING", "SMOOTH moves each note as little as it can. WIDE spreads out. BLOCK slides whole.", 0, VOICINGS - 1, 0},
    [P_COMPRESS] = {"COMPRESS", "Evens out loud and quiet. The limiter after it is always on.", 0, 100, 50},
    [P_ATTACK] = {"ATTACK", "How long a note takes to swell to its full loudness.", 0, 127, 0},
    [P_RELEASE] = {"RELEASE", "How long it goes on after you let go, its grains and all.", 0, 127, PL_REL_OLD},
    [P_ECHOTIME] = {"ECHO TIME", "TAPE is free. The others keep to TEMPO; when it is slow, the long ones halve.", 0, TIMES - 1, 0},
    [P_VELOCITY] = {"VELOCITY", "How much a MIDI key struck harder is louder. The FM-1's own keys are all alike.", 0, 100, 50},
    [P_MINE] = {"LENGTH", "How many chords your own progression has.", 1, 8, 4},
#define MINE(n, d) {"CHORD " #n, "A chord of your own progression, by its step of the scale: 1 is home.", 1, 7, d}
    [P_MINE1] = MINE(1, 1), MINE(2, 5), MINE(3, 6), MINE(4, 4), MINE(5, 1), MINE(6, 1), MINE(7, 1), MINE(8, 1),
};

const struct pl_scale SCALES[PL_SCALES] = {
    {"OFF", 0xFFF}, {"MAJOR", 2741}, {"MINOR", 1453}, {"HARM MINOR", 2477}, {"DORIAN", 1709}, {"PHRYGIAN", 1451}, {"LYDIAN", 2773},
    {"MIXOLYDIAN", 1717}, {"MAJ PENTA", 661}, {"MIN PENTA", 1193}, {"BLUES", 1257}, {"HIRAJOSHI", 397}, {"WHOLE TONE", 1365}, {"FIFTHS", 129}};

/* ------------------------------------------------------------------ chords --- */
/* degrees, 1 the home chord. The scale makes each one major or minor: 1-5-6-4 is I V vi IV in MAJOR, i v VI iv in MINOR */
static const struct { const char *name; uint8_t n, d[12]; } PROG[PROGS] = {
    {"OFF", 0, {0}}, {"1-4", 2, {1, 4}}, {"1-7", 2, {1, 7}}, {"1-5-6-4", 4, {1, 5, 6, 4}}, {"6-4-1-5", 4, {6, 4, 1, 5}}, {"1-6-4-5", 4, {1, 6, 4, 5}},
    {"1-3-6-4", 4, {1, 3, 6, 4}}, {"2-5-1", 4, {2, 5, 1, 1}}, {"1-6-3-7", 4, {1, 6, 3, 7}}, {"1-7-6-5", 4, {1, 7, 6, 5}}, {"1-7-6-7", 4, {1, 7, 6, 7}},
    {"CIRCLE", 8, {1, 4, 7, 3, 6, 2, 5, 1}}, {"CANON", 8, {1, 5, 6, 3, 4, 1, 4, 5}}, {"12 BARS", 12, {1, 1, 1, 1, 4, 4, 1, 1, 5, 4, 1, 5}}, {"DRIFT", 0, {0}}, {"MINE", 0, {0}}};
uint32_t pl_prog_len(const scene_t *s)
{
    const uint32_t prog = s->p[P_PROG] % PROGS;
    return prog == PROG_MINE ? s->p[P_MINE] : PROG[prog].n;
}
uint32_t pl_prog_degree(const scene_t *s, uint32_t i)
{
    const uint32_t n = pl_prog_len(s), prog = s->p[P_PROG] % PROGS;
    return !n ? 0u : prog == PROG_MINE ? s->p[P_MINE1 + i % n] - 1u : PROG[prog].d[i % n] - 1u;
}
uint32_t pl_prog_scale(const scene_t *s, int minor)      /* a scale without seven notes borrows the one it is cut from */
{
    static const uint8_t FROM[PL_SCALES] = {1, 1, 2, 3, 4, 5, 6, 7, 1, 2, 2, 2, 6, 1};
    const uint32_t k = s->p[P_SCALE] % PL_SCALES;
    return SCALES[!k && minor ? 2u : FROM[k]].notes;
}
uint32_t pl_degree(uint32_t scale, uint32_t deg)
{
    uint32_t up = 0, at = 0;
    while (deg >= 7u) deg -= 7u, up += 12u;
    for (; at < 11u; at++)
        if (scale >> at & 1u && !deg--)
            break;
    return up + at;
}
uint32_t pl_degree_near(uint32_t scale, int32_t over)
{
    uint32_t deg, best = 0, least = 99;
    while (over < 0) over += 12;
    while (over >= 12) over -= 12;
    for (deg = 0; deg < 7u; deg++) {
        uint32_t d = (uint32_t)(over > (int32_t)pl_degree(scale, deg) ? over - (int32_t)pl_degree(scale, deg) : (int32_t)pl_degree(scale, deg) - over);
        d = d > 6u ? 12u - d : d;
        if (d < least)
            least = d, best = deg;
    }
    return best;
}
uint32_t pl_chord(const scene_t *s, int minor, uint32_t home, uint32_t deg, uint8_t *out)
{
    static const uint8_t OVER[CHORDS][3] = {{2, 4, 7}, {2, 4, 6}, {2, 6, 8}, {3, 4, 7}, {4, 7, 7}};     /* over its root, on the scale */
    const uint32_t scale = pl_prog_scale(s, minor), kind = s->p[P_CHORD] % CHORDS, n = kind == CH_FIFTH ? 3u : 4u, how = s->p[P_VOICING] % VOICINGS;
    int32_t v[4], h = (int32_t)home;
    uint32_t i, k;
    v[0] = h + (int32_t)pl_degree(scale, deg);
    for (i = 1; i < n; i++)
        v[i] = h + (int32_t)pl_degree(scale, deg + OVER[kind][i - 1u]);
    if (how != VO_BLOCK) {                               /* the root near home; the others in one octave over it, so they move by steps */
        if (v[0] > h + 6)
            v[0] -= 12;
        for (i = 1; i < n; i++) {
            while (v[i] >= h + 19) v[i] -= 12;
            while (v[i] < h + 7) v[i] += 12;
        }
        for (i = 1; i + 1u < n; i++)
            for (k = i + 1u; k < n; k++)
                if (v[k] < v[i]) { const int32_t t = v[i]; v[i] = v[k]; v[k] = t; }
        if (how == VO_WIDE) {
            const int32_t mid = v[2] + 12;
            v[0] -= 12;
            if (n == 4u) v[2] = v[3];
            v[n - 1u] = mid;
        }
    }
    for (i = 0; i < n; i++) {
        while (v[i] > 120) v[i] -= 12;
        while (v[i] < 0) v[i] += 12;
        out[i] = (uint8_t)v[i];
    }
    return n;
}

const char *const PL_NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
char *pl_put(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
char *pl_num(char *d, int32_t v)
{
    char t[12];
    uint32_t n = 0, u = (uint32_t)(v < 0 ? -v : v);
    if (v < 0) *d++ = '-';
    do t[n++] = (char)('0' + u % 10u); while (u /= 10u);
    while (n) *d++ = t[--n];
    *d = 0;
    return d;
}
static void secs(char *t, float s)
{
    const int32_t ms = (int32_t)(s * 1000.0f + 0.5f), tenths = (int32_t)(s * 10.0f + 0.5f);
    if (ms < 995) { pl_put(pl_num(t, ms < 100 ? ms : (ms + 5) / 10 * 10), " MS"); return; }
    t = pl_num(t, tenths / 10);
    *t++ = '.';
    pl_put(pl_num(t, tenths % 10), " S");
}
void pl_param_text(const scene_t *s, uint32_t id, char *t)
{
    static const char *const PICK[PICKS] = {"LOOP", "CHAIN", "SCATTER", "SMOOTH"}, *const MOVE[MOVES] = {"OFF", "ORBIT", "WANDER"},
        *const RHY[RHYTHMS] = {"FREE", "GRID", "EUCLID"}, *const DIV[9] = {"1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64"},
        *const EACH[5] = {"1 BEAT", "2 BEATS", "1 BAR", "2 BARS", "4 BARS"}, *const CHORD[CHORDS] = {"TRIAD", "SEVENTH", "NINTH", "SUS", "FIFTH"},
        *const TIME[TIMES] = {"TAPE", "1/16", "1/8T", "1/8", "1/8 DOT", "1/4", "1/8+DOT"}, *const VOICING[VOICINGS] = {"SMOOTH", "WIDE", "BLOCK"};
    const int32_t v = s->p[id];
    switch (id) {
    case P_PICK: pl_put(t, PICK[v % PICKS]); break;
    case P_MOVE: pl_put(t, MOVE[v % MOVES]); break;
    case P_RHYTHM: pl_put(t, RHY[v % RHYTHMS]); break;
    case P_DIV: pl_put(t, DIV[v % 9]); break;
    case P_KEY: pl_put(t, PL_NOTE[v % 12]); break;
    case P_SCALE: pl_put(t, SCALES[(uint32_t)v % PL_SCALES].name); break;
    case P_CLOCKS: pl_put(t, v ? "OWN" : "SHARED"); break;
    case P_RATE: pl_put(pl_num(t, (int32_t)(pl_free_rate((uint32_t)v) + 0.5f)), "/S"); break;
    case P_STRETCH: if (v < 3) pl_put(t, "NATURAL"); else if (v > 124) pl_put(t, "FULL"); else pl_put(pl_num(t, v * 100 / 127), "%"); break;
    case P_PROG: pl_put(t, PROG[(uint32_t)v % PROGS].name); break;
    case P_EACH: pl_put(t, EACH[v % 5]); break;
    case P_CHORD: pl_put(t, CHORD[v % CHORDS]); break;
    case P_VOICING: pl_put(t, VOICING[v % VOICINGS]); break;
    case P_ATTACK: if (v) secs(t, pl_attack_s((uint32_t)v)); else pl_put(t, "NONE"); break;
    case P_RELEASE: secs(t, pl_release_s((uint32_t)v)); break;
    case P_ECHOTIME: pl_put(t, TIME[v % TIMES]); break;
    case P_COMPRESS: if (v) pl_put(pl_num(t, v), "%"); else pl_put(t, "OFF"); break;
    case P_CHANGE: case P_SWING: case P_ACCENT: pl_put(pl_num(t, v), "%"); break;
    case P_VELOCITY: if (v) pl_put(pl_num(t, v), "%"); else pl_put(t, "OFF"); break;
    case P_SPREAD: if (v) pl_put(pl_num(pl_put(t, "+"), v), " ST"); else pl_put(t, "NONE"); break;
    case P_SHIFT: pl_num(v > 24 ? pl_put(t, "+") : t, v - 24); break;
    case P_DRIVE: case P_CRUSH: case P_ECHO: case P_SPACE: if (!v) { pl_put(t, "OFF"); break; }
        /* fall through */
    default: pl_num(t, v); break;
    }
}

/* The one place for this: the screen, the page of controls and the helper for Claude ask it. tests/engine holds it to the sound */
const char *pl_idle(const scene_t *s, uint32_t id)
{
    static const char SMO[] = "NOT WITH SMOOTH", TIMED[] = "NEEDS GRID OR EUCLID", MINE_[] = "NEEDS PROGRESSION MINE";
    const uint8_t *p = s->p;
    const uint32_t r = p[P_RHYTHM];
    const int grains = p[P_PICK] != PICK_SMOOTH;
    switch (id) {
    case P_SCATTER: case P_STRETCH: case P_CLOCKS: case P_PRESS: case P_SPREAD: case P_ENGINES: case P_RHYTHM: return grains ? 0 : SMO;
    case P_RATE: return !grains ? SMO : r != RHY_FREE ? "NEEDS FREE" : 0;
    case P_CHANGE: return p[P_PICK] != PICK_LOOP ? "NEEDS LOOP" : 0;
    case P_DIV: case P_SWING: case P_ACCENT: return !grains ? SMO : r == RHY_FREE ? TIMED : 0;
    case P_STEPS: case P_HITS: case P_ROTATE: return !grains ? SMO : r != RHY_EUCLID ? "NEEDS EUCLID" : 0;
    case P_TEMPO: return p[P_PROG] || (p[P_ECHO] && p[P_ECHOTIME]) || (r != RHY_FREE && grains) ? 0 : grains ? TIMED : SMO;
    case P_SPEED: case P_SIZE: return p[P_MOVE] ? 0 : "NEEDS MOVE";
    case P_KEY: return p[P_PROG] ? "YOUR KEY IS HOME" : !p[P_SCALE] ? "NEEDS A SCALE" : 0;
    case P_EACH: case P_CHORD: case P_VOICING: return p[P_PROG] ? 0 : "NEEDS A PROGRESSION";
    case P_ECHOTIME: return p[P_ECHO] ? 0 : "NEEDS ECHO";
    case P_MINE: return p[P_PROG] != PROG_MINE ? MINE_ : 0;
    default: break;
    }
    if (id < P_MINE1 || id >= P_N)
        return 0;
    return p[P_PROG] != PROG_MINE ? MINE_ : id - P_MINE1 >= p[P_MINE] ? "PAST THE LENGTH" : 0;
}

/* the scenes built in: a name, what differs from each parameter's own beginning, and the wave families lit (a bit each) */
typedef struct { const char *name; uint16_t fam; uint8_t set[40]; } fact_t;
#define E(f, w, p, n, v) ((f) | (w) << 1 | (p) << 2 | (n) << 3 | (v) << 4)
static const fact_t FACT[PL_NSCENES] = {
    {"FIRST LIGHT", 0xFFFF, {P_X, 120, P_Y, 90, P_RATE, 28, P_SCATTER, 55, P_STRETCH, 45, P_CHANGE, 8, P_ECHO, 45, P_SPACE, 45, P_SPREAD, 12, P_SCALE, 8, P_LEVEL, 112, 255}},
    {"MOSAIC GROOVE", 0xFFFF, {P_X, 120, P_Y, 130, P_RHYTHM, 1, P_TEMPO, 112, P_SCATTER, 60, P_STRETCH, 25, P_CHANGE, 6, P_DRIVE, 20, P_ECHO, 38, P_SPACE, 25, P_ACCENT, 45, P_LEVEL, 127, P_ECHOTIME, TIME_PAIR, 255}},
    {"GLASS RAIN", 0x0068, {P_X, 190, P_Y, 70, P_RATE, 47, P_SCATTER, 55, P_PICK, 2, P_MOVE, 2, P_CLOCKS, 1, P_STRETCH, 12, P_ENGINES, E(1, 1, 1, 0, 0), P_ECHO, 57, P_SPACE, 75, P_SPREAD, 24, P_SCALE, 9, P_RELEASE, 80, 255}},
    {"CHOIR SWARM", 0x0018, {P_X, 90, P_Y, 80, P_RATE, 75, P_SCATTER, 36, P_PICK, 1, P_MOVE, 1, P_SPEED, 15, P_CLOCKS, 1, P_STRETCH, 120, P_ENGINES, E(0, 1, 0, 0, 1), P_ECHO, 25, P_SPACE, 90, P_LEVEL, 80, P_ATTACK, 81, P_RELEASE, 85, 255}},
    {"BROKEN RADIO", 0xC000, {P_X, 170, P_Y, 190, P_RHYTHM, 2, P_TEMPO, 96, P_HITS, 9, P_SCATTER, 85, P_MOVE, 2, P_SPEED, 65, P_STRETCH, 32, P_CHANGE, 30, P_ENGINES, E(1, 1, 0, 1, 1), P_DRIVE, 70, P_CRUSH, 70, P_ECHO, 45, P_SPACE, 12, P_LEVEL, 122, P_ECHOTIME, TIME_PAIR, 255}},
    {"BOWED METAL", 0xFFFF, {P_X, 110, P_Y, 60, P_RATE, 97, P_SCATTER, 27, P_PICK, 1, P_MOVE, 2, P_SPEED, 25, P_CLOCKS, 1, P_STRETCH, 127, P_ENGINES, E(1, 0, 1, 0, 0), P_DRIVE, 38, P_ECHO, 20, P_SPACE, 64, P_LEVEL, 78, P_ATTACK, 63, P_RELEASE, 71, 255}},
    {"13 MOONS", 0x0700, {P_X, 105, P_Y, 95, P_RHYTHM, 2, P_TEMPO, 104, P_STEPS, 13, P_HITS, 5, P_SCATTER, 50, P_STRETCH, 60, P_CHANGE, 4, P_SCALE, 4, P_KEY, 2, P_SPREAD, 12, P_ACCENT, 50, P_ECHO, 60, P_SPACE, 50, P_LEVEL, 127, P_ECHOTIME, TIME_PAIR, 255}},
    {"KALIMBA CLOCK", 0xFFFF, {P_X, 175, P_Y, 105, P_RHYTHM, 2, P_TEMPO, 126, P_STEPS, 16, P_HITS, 11, P_SCATTER, 45, P_STRETCH, 8, P_ENGINES, E(1, 0, 1, 0, 0), P_SCALE, 8, P_SPREAD, 24, P_CHANGE, 5, P_ECHO, 50, P_SPACE, 40, P_LEVEL, 127, P_ECHOTIME, TIME_PAIR, 255}},
    {"DEEP CURRENT", 0x0507, {P_X, 35, P_Y, 45, P_RHYTHM, 1, P_TEMPO, 100, P_DIV, 2, P_SCATTER, 35, P_SHIFT, 12, P_STRETCH, 90, P_DRIVE, 55, P_ENGINES, E(1, 1, 0, 0, 1), P_CHANGE, 10, P_ECHO, 25, P_SPACE, 25, P_LEVEL, 94, P_ECHOTIME, TIME_PAIR, 255}},
    {"PAPER BIRDS", 0xFFFF, {P_X, 130, P_Y, 225, P_RATE, 40, P_SCATTER, 60, P_PICK, 2, P_MOVE, 2, P_CLOCKS, 1, P_STRETCH, 6, P_SCALE, 11, P_SPREAD, 24, P_ECHO, 70, P_SPACE, 80, P_LEVEL, 112, 255}},
    {"TELEGRAPH", 0xD002, {P_X, 200, P_Y, 40, P_RHYTHM, 1, P_TEMPO, 132, P_DIV, 6, P_SCATTER, 30, P_STRETCH, 5, P_ENGINES, E(0, 1, 0, 0, 0), P_CHANGE, 3, P_CRUSH, 45, P_ECHO, 40, P_SPACE, 10, P_LEVEL, 125, P_ECHOTIME, TIME_8D, 255}},
    {"SLOW BREATH", 0x0018, {P_X, 80, P_Y, 210, P_RATE, 12, P_SCATTER, 50, P_PICK, 1, P_MOVE, 1, P_SPEED, 8, P_STRETCH, 127, P_ENGINES, E(0, 0, 0, 1, 1), P_ECHO, 40, P_SPACE, 105, P_LEVEL, 62, P_ATTACK, 97, P_RELEASE, 100, 255}},
    {"SMOOTH ORBIT", 0xFFFF, {P_X, 130, P_Y, 100, P_PICK, 3, P_MOVE, 1, P_SPEED, 20, P_SIZE, 85, P_ECHO, 45, P_SPACE, 60, P_ATTACK, 51, P_RELEASE, 76, 255}},
    {"BUZZ GARDEN", 0x3400, {P_X, 150, P_Y, 90, P_RATE, 120, P_SCATTER, 48, P_PICK, 2, P_MOVE, 1, P_SPEED, 22, P_STRETCH, 80, P_ENGINES, E(1, 1, 0, 0, 0), P_DRIVE, 25, P_ECHO, 15, P_SPACE, 45, P_LEVEL, 81, 255}},
    {"TIN PARADE", 0xC000, {P_X, 160, P_Y, 175, P_RHYTHM, 2, P_TEMPO, 118, P_STEPS, 8, P_HITS, 5, P_DIV, 4, P_SWING, 45, P_SCATTER, 70, P_STRETCH, 10, P_CHANGE, 12, P_CRUSH, 30, P_DRIVE, 40, P_ACCENT, 60, P_ECHO, 20, P_SPACE, 18, P_LEVEL, 122, P_ECHOTIME, TIME_PAIR, 255}},
    {"FULLNESS", 0xFFFF, {P_X, 128, P_Y, 128, P_RATE, 88, P_SCATTER, 110, P_PICK, 2, P_MOVE, 2, P_SPEED, 12, P_SIZE, 100, P_CLOCKS, 1, P_STRETCH, 105, P_SCALE, 9, P_SPREAD, 19, P_ECHO, 55, P_SPACE, 110, P_LEVEL, 70, P_ATTACK, 88, P_RELEASE, 91, 255}},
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
static uint16_t crc(const void *s, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)s;
    uint32_t c = 0xFFFFu, i, k;
    for (i = 0; i < n; i++)
        for (c ^= (uint32_t)b[i] << 8, k = 0; k < 8u; k++)
            c = (c & 0x8000u ? c << 1 ^ 0x1021u : c << 1) & 0xFFFFu;
    return (uint16_t)c;
}
void pl_scene_seal(scene_t *s)
{
    uint32_t i;
    s->version = SCENE_VERSION;
    s->np = P_N;
    for (i = P_N; i < PL_PMAX; i++)
        s->p[i] = 0;
    for (i = 0; i < sizeof s->rsv; i++)
        s->rsv[i] = 0;
    s->crc = crc(s, sizeof *s - 2u);
}
int pl_scene_valid(const scene_t *s)
{
    uint32_t i, any = 0;
    if (s->version != SCENE_VERSION || s->np < SCENE_NP_MIN || s->np > PL_PMAX || s->crc != crc(s, sizeof *s - 2u) || s->name[PL_NAME - 1u])
        return 0;
    for (i = 0; i < P_N && i < s->np; i++)
        if (s->p[i] < PARAM[i].min || s->p[i] > PARAM[i].max)
            return 0;
    for (i = 0; i < sizeof s->waves; i++)
        any |= s->waves[i];
    return any != 0;
}
/* From an earlier firmware. What it had no word for keeps out of its sound: no progression, no compressor, the 80 ms release
 * and the tape echo there were. (PARAM's defaults are those, but for the compressor and VELOCITY) */
void pl_scene_fill(scene_t *s)
{
    uint32_t i;
    for (i = s->np; i < P_N; i++)
        s->p[i] = i == P_COMPRESS || i == P_VELOCITY ? 0u : PARAM[i].def;
    pl_scene_seal(s);
}
/* versions 1 and 2: 30 or 35 parameters, 16 bytes of waves, a name of 14, the version, 0 to the end, the crc */
int pl_scene_from_old(const uint8_t *b, uint32_t size, scene_t *s)
{
    const uint32_t v = size == SCENE_V1_SIZE ? 1u : 2u, np = v == 1u ? 30u : 35u;
    uint32_t i;
    if (b[np + 30u] != v || crc(b, size - 2u) != (uint32_t)(b[size - 2u] | b[size - 1u] << 8))
        return 0;
    for (i = 0; i < PL_PMAX; i++)
        s->p[i] = i < np ? b[i] : 0u;
    for (i = 0; i < sizeof s->waves; i++)
        s->waves[i] = b[np + i];
    for (i = 0; i < PL_NAME; i++)
        s->name[i] = (char)b[np + sizeof s->waves + i];
    s->np = (uint8_t)np;
    pl_scene_fill(s);
    return pl_scene_valid(s);
}
