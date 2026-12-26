/* SPDX-License-Identifier: MPL-2.0 */
/* Pleroma: the engine. Portable C99, single-precision float, no allocation, no platform headers.
 *
 * 256 tiny patches (corpus_data.h) lie on a map: dark to bright, steady to noisy. A clock keeps picking one near the
 * cursor and plays a short grain of it at the pitch of every held note, crossfading from grain to grain.
 *
 * ONE BLOCK (128 frames, 2.9 ms), BOTH CORES
 *   core 0  pl_begin      queued notes, then four control steps: cursor, clocks, which grains start and where.
 *                         Deals the sounding voices out, half to each core
 *   both    pl_voices(k)  k = 0 here, k = 1 on core 1: its own voices into its own bus
 *   core 0  pl_end        the buses summed, the effects, the compressor, the limiter
 * The cores write to different memory, so the sound is the same bit for bit on one core or two.
 *
 * The main loop talks to it through pl_post_* and single bytes of pl_t.s. Everything else belongs to the interrupt. */
#pragma once
#include <stdint.h>

#define PL_SR 44117.647f                 /* the FM-1's measured rate */
#define PL_BLOCK 128u
#define PL_STEP 32u                      /* a control step: 0.73 ms. Grains start on one */
#define PL_STEPS (PL_BLOCK / PL_STEP)
#define PL_NOTES 4u
#define PL_GRAINV (PL_NOTES * 2u)        /* each note: a grain coming in, one going out */
#define PL_VOICES (PL_GRAINV + PL_NOTES) /* and one steady voice each, for SMOOTH */
#define PL_CORPUS 256u
#define PL_WAVES 128u
#define PL_FADE_STEPS 5u                 /* the outgoing grain: 160 frames, 3.6 ms */
#define PL_LOOP 8u
#define PL_PLUCK 512u                    /* the longest string: down to 87 Hz */
#define PL_ECHO 36864u                   /* 835 ms a side: a quarter note down to 73 BPM */
#define PL_HITS 16u

enum { ENG_FM, ENG_WAVE, ENG_PLUCK, ENG_NOISE, ENG_VOICE, PL_ENGINES };
typedef struct {                         /* 12 bytes, all of them bytes: no padding, no unaligned loads */
    uint8_t x, y;                        /* the map: brightness; noise and snap */
    uint8_t engine;
    uint8_t a, b, c, d;                  /* the engine's own four (pl_engine.c, start) */
    uint8_t pick;                        /* FM: which ratio. WAVE: which wave */
    uint8_t drop;                        /* the pitch falls from this far up: 0 .. 24 semitones */
    uint8_t decay;                       /* 30 ms .. 1 s */
    uint8_t cutoff;                      /* a one-pole low-pass, 350 Hz .. 16 kHz at C4, follows the key */
    uint8_t level;                       /* evens the loudness out: from the generator */
} micro_patch_t;

/* ---------------------------------------------------------------- a scene --- */
enum { P_X, P_Y, P_RATE, P_SCATTER, P_PICK, P_MOVE, P_SPEED, P_SIZE, P_STRETCH, P_CHANGE, P_CLOCKS, P_PRESS,
       P_RHYTHM, P_TEMPO, P_DIV, P_SWING, P_STEPS, P_HITS, P_ROTATE, P_ACCENT, P_KEY, P_SCALE, P_SPREAD, P_SHIFT,
       P_DRIVE, P_CRUSH, P_ECHO, P_SPACE, P_ENGINES, P_LEVEL,
       P_PROG, P_EACH, P_CHORD, P_VOICING, P_COMPRESS,
       P_ATTACK, P_RELEASE, P_ECHOTIME, P_VELOCITY, P_MINE, P_MINE1, P_N = P_MINE1 + 8 };           /* new ones at the end: a stored scene keeps its order */
enum { PICK_LOOP, PICK_CHAIN, PICK_SCATTER, PICK_SMOOTH, PICKS };
enum { MOVE_OFF, MOVE_ORBIT, MOVE_WANDER, MOVES };
enum { RHY_FREE, RHY_GRID, RHY_EUCLID, RHYTHMS };
enum { PROG_OFF, PROG_DRIFT = 14, PROG_MINE, PROGS };               /* between them: pl_prog_degree's table */
enum { CH_TRIAD, CH_SEVENTH, CH_NINTH, CH_SUS, CH_FIFTH, CHORDS };
enum { TIME_TAPE, TIME_16, TIME_8T, TIME_8, TIME_8D, TIME_4, TIME_PAIR, TIMES };        /* PAIR: an eighth left, a dotted one right */
enum { VO_SMOOTH, VO_WIDE, VO_BLOCK, VOICINGS };
#define PL_NAME 14u
#define PL_PMAX 60u
typedef struct {
    uint8_t p[PL_PMAX];                  /* P_N of them, then 0 */
    uint8_t waves[PL_WAVES / 8u];        /* a bit for each wave the WAVE grains may use */
    char name[PL_NAME];
    uint8_t version, np;                 /* np: how many parameters the firmware that stored it had. What it had not is filled in */
    uint8_t rsv[2];
    uint16_t crc;
} scene_t;                               /* 96 bytes, and a new parameter changes nothing here: only P_N */
#define SCENE_VERSION 3u
#define PL_NSCENES 16u                   /* built in */

typedef struct { const char *name, *help; uint8_t min, max, def; } param_t;
extern const param_t PARAM[P_N];
#define PL_SCALES 14u
extern const struct pl_scale { const char *name; uint16_t notes; } SCALES[PL_SCALES];   /* a bit for each semitone over the key */
void pl_param_text(const scene_t *s, uint32_t id, char *t);      /* how a value reads: at most 11 characters */
const char *pl_idle(const scene_t *s, uint32_t id);       /* why it changes nothing just now, or 0 */
void pl_scene_factory(uint32_t i, scene_t *s);
void pl_scene_seal(scene_t *s);
int pl_scene_valid(const scene_t *s);
char *pl_put(char *d, const char *s);                     /* small text, for the app too: each returns its end */
char *pl_num(char *d, int32_t v);
extern const char *const PL_NOTE[12];                    /* C, C# .. B */
void pl_scene_fill(scene_t *s);                          /* a valid one of an earlier firmware: what it lacked, silent about it */
#define SCENE_V1_SIZE 64u                                 /* 0.2.1 and before: 30 parameters */
#define SCENE_V2_SIZE 80u                                 /* 0.3.0: 35 */
int pl_scene_from_old(const uint8_t *b, uint32_t size, scene_t *s);      /* 1: it was a sound one, and plays as it did */
/* chords: a progression's steps are degrees of a scale of seven, built on the home note */
uint32_t pl_prog_len(const scene_t *s);                   /* how many chords; 0: OFF and DRIFT */
uint32_t pl_prog_degree(const scene_t *s, uint32_t i);    /* 0 .. 6 */
uint32_t pl_degree_near(uint32_t scale, int32_t over);    /* the scale's step nearest to so many semitones over home */
uint32_t pl_prog_scale(const scene_t *s, int minor);      /* the seven notes over home, a bit each */
uint32_t pl_degree(uint32_t scale, uint32_t deg);         /* semitones over home */
uint32_t pl_chord(const scene_t *s, int minor, uint32_t home, uint32_t deg, uint8_t *out);      /* 3 or 4 notes, low to high */

/* ------------------------------------------------------------- the engine --- */
typedef struct {
    uint8_t on, engine, from, fade_at;   /* from: the step it starts at in this block; fade_at: where it starts out, 255 not */
    uint8_t buf;                         /* its string and waves in pl_mem_t */
    uint32_t ph, ph2, rng, n;            /* n: steps since it began */
    float hz, drop;                      /* its pitch; semitones still to fall */
    float env, env_k, fade, fade_d, gain, amp, pl, pr;    /* amp: as last ramped to */
    float lp, lp_k;
    float z1, z2;
    /* FM */
    float ratio, idx, idx_to, fb, fold;
    /* WAVE */
    float det, mix, mix_lo;
    /* PLUCK */
    uint32_t len, w;
    float frac, damp, loss, flip;
    /* NOISE and VOICE: two resonators, or three formants */
    float s[6], k[4], hold;
    uint32_t hold_n, hold_at;
    float f0[3], f1[3], breath;
    const float *pulse;
    uint8_t own;                         /* it follows its note's fade (note_t.ev); a note cut short leaves it at swell[3] */
    float swell[PL_STEPS];               /* that fade, at each control step of this block */
} voice_t;

typedef struct {
    int8_t note;                         /* -1 free */
    uint8_t held, gate, cur;             /* held: a key is down. gate: it sounds (a latched one with no key too) */
    uint8_t pend;                        /* a grain waits for its slot: step count */
    int16_t pend_i, last;                /* corpus indices, -1 none */
    int16_t recent[6];
    uint8_t nrec, pend_st, pend_acc;
    uint32_t age, step;
    float clk;
    uint8_t tail;                        /* let go, and still dying away: its grains go on */
    uint8_t vel;                         /* how hard its key was struck; vg: what VELOCITY makes of it */
    float vg;
    float x, amp, ev[PL_STEPS];          /* ATTACK's way up, 0 .. 1; how loud it is; the same at each step of this block */
} note_t;

typedef struct { int8_t dx, dy; uint8_t up; } cell_t;     /* a loop's step: where in the circle, how far up the scale */

typedef struct {                         /* the big memory: the app places it */
    float sine[513];
    float pulse[4][257];
    float string[PL_GRAINV][PL_PLUCK + 2u];
    float wa[PL_GRAINV][257], wb[PL_GRAINV][257];
    int16_t el[PL_ECHO], er[PL_ECHO];
    float d0[1427], d1[1877], d2[2311], d3[2879];
} pl_mem_t;

typedef struct {
    pl_mem_t *mem;
    scene_t s, pending;                  /* s: what plays; single bytes edited live */
    volatile uint8_t pending_set, panic, shed, deal_loop, latch;
    volatile float press, tune;          /* 0 .. 1; semitones */
    uint8_t wmap[PL_WAVES];              /* each wave, or the lit one nearest in brightness (pl_waves_changed) */
    micro_patch_t c[PL_CORPUS];          /* in RAM: the chooser reads it all, and a flash miss costs 255 cycles */
    voice_t v[PL_VOICES];
    note_t n[PL_NOTES];
    uint8_t deal[2][PL_VOICES], ndeal[2];
    float bus[2][2][PL_BLOCK];
    uint8_t q_note[32];
    uint8_t q_vel[32];
    volatile uint32_t q_w, q_r;
    uint32_t rng, clock, latched;
    uint32_t keys[4];                    /* the keys down, a bit each */
    uint8_t src[PL_NOTES], nsrc;         /* the chord as it was pressed (latched keys too) */
    uint32_t kept[4], lift_at;           /* keys let go while the pedal is down; when a key came up */
    uint8_t pedal, lifted, vel;          /* lifted: home may move, once it is clear the others stay down */
    volatile uint8_t prog_mute;          /* the panel writes a progression: the keys are their own notes */
    float bend, bend_to, wheel;          /* semitones; 0 .. 1 */
    uint8_t prog, home, minor;           /* a progression runs; the note its chords stand on */
    volatile uint8_t pg_i, pg_deg;       /* the chord now: its place, its degree */
    volatile float pg_pos;               /* how far into it, in 48ths of a beat */
    /* the shared clock */
    float clk;
    uint32_t step;
    int16_t last, recent[6];
    uint8_t nrec, cap;                   /* cap: how many notes may sound (it falls under overload) */
    cell_t loop[PL_LOOP];
    float cx, cy, an, wx, wy, tx, ty;    /* where the cursor is; orbit's angle; wander's place and where it is going */
    float bpm;                           /* TEMPO, or the MIDI clock's */
    uint32_t ck_n, ck_at, ck_last;       /* MIDI clock: ticks, and frames */
    float host_bpm;                      /* a DAW's tempo (the plugin). 0: none, as on the FM-1 */
    uint8_t host_run;                    /* and its song runs: the steps lie on its beats (pl_host_at) */
    uint32_t frames;
    float sm_idx, sm_fb, sm_fold, sm_cut, sm_gain, sm_ratio;
    /* effects */
    float hx, hy, hn, e_l, e_r, lo1, lo2;
    float rl[4], ox, oy, dx, dy, m_lvl;
    float c_env, c_gain, lim, need;      /* the compressor's level and gain; the limiter's gain, and what the frames in ll, lr need */
    volatile uint8_t hush;               /* the main loop: hold the sound down, a save is to be written */
    volatile uint32_t hushed;            /* and since how many frames it is wholly down */
    float hg;                            /* 1: up */
    float ll[PL_STEP], lr[PL_STEP];      /* the limiter hears 0.7 ms ahead */
    uint32_t e_w, ri[4];
    float et_l, et_r, eb;                /* the echo's times as they are (they glide), and the tempo they were set by */
    uint8_t fx_idle;
    float l[PL_BLOCK], r[PL_BLOCK];
    /* for the screen and the saver */
    volatile uint8_t hit[PL_HITS];
    volatile uint32_t hits, silent;
    volatile float peak, squeeze, held_back;                      /* the compressor's and the limiter's gain, for the screen */
    volatile uint8_t beat;               /* the rhythm's step now */
} pl_t;

void pl_init(pl_t *e, pl_mem_t *m);
void pl_post_scene(pl_t *e, const scene_t *s);
void pl_post_note(pl_t *e, uint32_t note, uint32_t vel);         /* main loop; vel 0 lets go */
void pl_waves_changed(pl_t *e);                                   /* main loop: after s.waves changes */
void pl_note_on(pl_t *e, uint32_t note);                          /* the interrupt only, as these. At 100, as the FM-1's own keys */
void pl_note_hit(pl_t *e, uint32_t note, uint32_t vel);           /* vel: 1 .. 127 */
void pl_pedal(pl_t *e, int down);
void pl_bend(pl_t *e, float semitones);
void pl_wheel(pl_t *e, float to);                                 /* 0 .. 1: widens the scatter, as leaning on a key does */
void pl_note_off(pl_t *e, uint32_t note);
void pl_all_off(pl_t *e);                                         /* every note let go: they may take RELEASE's time */
void pl_all_cut(pl_t *e);                                         /* and here not */
void pl_midi_clock(pl_t *e, uint32_t status);                     /* F8, FA, FB, FC */
#ifdef PL_HOST                           /* the plugin only: doubles, which the FM-1 has not */
void pl_host(pl_t *e, float bpm, int run);                        /* the plugin, before each block: 0, 0 for no host */
void pl_host_at(pl_t *e, double beats);                           /* where the song is as this block begins */
#endif
void pl_begin(pl_t *e);
void pl_voices(pl_t *e, uint32_t core);
void pl_end(pl_t *e);                                             /* the block is in e->l, e->r, within +-1 */
void pl_block(pl_t *e);                                           /* all of it on one core */
uint32_t pl_gated(const pl_t *e);
uint32_t pl_alive(const pl_t *e);                                 /* gated, or dying away */
float pl_attack_s(uint32_t v);
float pl_release_s(uint32_t v);
float pl_echo_beats(uint32_t v, int right);                       /* 0: TAPE */
int pl_quiet(const pl_t *e);                                      /* nothing sounds or waits: the flash may be written */
float pl_free_rate(uint32_t v);                                    /* GRAIN RATE: 5 .. 80 a second */
float pl_rate(const scene_t *s, float bpm);                       /* grains (or steps) a second */
int pl_euclid(uint32_t step, uint32_t steps, uint32_t hits, uint32_t rotate);
float pl_reach(const pl_t *e);                                    /* the circle's radius now: SCATTER, and what leans on it */
uint32_t pl_quantize(const scene_t *s, uint32_t note);
#ifdef PL_TOOLS
void pl_render_patch(pl_t *e, const micro_patch_t *p, float hz, float len, float stretch, float *out, uint32_t n);
#endif
/* the wavetables' pictures and names, for the screen */
const int8_t *pl_wave_pic(uint32_t w);                            /* 256 samples */
const char *pl_wave_family(uint32_t f);                           /* 16 of 8 */
