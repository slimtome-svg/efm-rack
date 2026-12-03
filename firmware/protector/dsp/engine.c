/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * PROTECTOR's engine (compiled apart at -O2: fm1.toml o2). Float throughout (the chip has a single-precision FPU; no
 * doubles, no libc but memset and memcpy). One block: the sequencer first works out every note of the block (which
 * 16-sample chunk it starts in), then the voices play: the lead and the pad on the second core, the rest on the first,
 * then the master effects and the punch-ins. The voices STRK, BONK, ANVIL, RASP, CLANG, GRIM, VOWL and DRONE are
 * float rewrites of our own Cycles voices (cycles-engines), with the same four knobs. */
/* memset and memcpy: the host's from its C library; on the FM-1 there are no C library headers, and fm1-base's
 * bsp/chip/libc.c defines them (in the unity build, before the app), so declare them as it does */
#ifdef PLAT_HOST
#include <string.h>
#else
void *memset(void *d, int c, unsigned n);
void *memcpy(void *d, const void *s, unsigned n);
#endif
#include "plat.h"
#include "fastmath.h"
#include "engine.h"

/* Build switches. The FM-1 build sets none of them.
 *   ENG_LITE          a lighter engine: 4 reverb lines (not 8), a 3-saw pad SUPER (not 5), 2 pad voices to start
 *   ENG_AFTER_SEQ(n)  a function-like macro called in eng_render right after the steps for the block are sent */
#ifdef ENG_LITE
#define ENG_SAWS 3
#define ENG_VOICES_START 2
#else
#define ENG_SAWS 5
#define ENG_VOICES_START NPADV
#endif
static int eclampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }   /* the core's own: no plat.h clamp() */

#define SR 44100.0f
#define ISR (1.0f / 44100.0f)
#define CH 16u                         /* a chunk: notes start on chunk edges, filters are set once a chunk */
#define NCHK (256u / CH)
#define NVO 11                         /* voices: parts 0..5 one each, the pad 6..9, the FX part 10 */
#define V_PAD 6
#define V_FX 10
#define NPADV 4

song_t eng_song;
live_t eng_live;

static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline int32_t fl(float x) { int32_t i = (int32_t)x; return (float)i > x ? i - 1 : i; }
static inline float frac(float x) { return x - (float)fl(x); }
static uint32_t hash32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
static inline float h01(uint32_t x) { return (float)(hash32(x) >> 8) * (1.0f / 16777216.0f); }
static inline uint32_t xs(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static inline float nz(uint32_t *s) { return (float)(int32_t)xs(s) * (1.0f / 2147483648.0f); }
static inline float sat(float x)       /* a soft clip, tanh-like to |x| 3 */
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
static inline float fold(float x)      /* a triangle wavefolder: any x back into -1..1 */
{
    float t = (x + 1.0f) * 0.25f;
    t -= (float)fl(t);
    return 4.0f * fm_fabsf(t - 0.5f) - 1.0f;
}
static inline float sn(float ph) { return fm_sin_turns(ph); }
static inline float mtof(float n) { return 440.0f * fm_exp2f((n - 69.0f) * (1.0f / 12.0f)); }
static inline float blep(float t, float dt)    /* polyBLEP: the step's correction at phase t */
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
static inline float saw(float ph, float dt) { return 2.0f * ph - 1.0f - blep(ph, dt); }
static inline float tsec(int v, float lo, float oct) { return lo * fm_exp2f((float)v * (oct / 127.0f)); }
static inline float coef(float sec) { return sec <= 0.0005f ? 0.0f : fm_expf(-6.9f / (sec * SR)); }   /* -60 dB in sec */

/* ================================================================ the scales === */
static const int8_t SCALES[8][7] = {
    {0, 2, 3, 5, 7, 8, 10},   /* minor */
    {0, 2, 3, 5, 7, 9, 10},   /* dorian */
    {0, 1, 3, 5, 7, 8, 10},   /* phrygian */
    {0, 2, 3, 5, 7, 8, 11},   /* harmonic minor */
    {0, 2, 4, 5, 7, 9, 11},   /* major */
    {0, 2, 4, 5, 7, 9, 10},   /* mixolydian */
    {0, 2, 4, 6, 7, 9, 11},   /* lydian */
    {0, 1, 3, 5, 6, 8, 10},   /* locrian */
};
const int8_t *eng_scale(int scale) { return SCALES[scale & 7]; }
int eng_scale_note(int key, int scale, int deg)
{
    int o = deg >= 0 ? deg / 7 : -((6 - deg) / 7);
    return key + 12 * o + SCALES[scale & 7][deg - 7 * o];
}

/* ================================================================ a part's sound, cooked once a block === */
typedef struct {
    int model;
    float color, shape, sweep, contour;  /* 0..1 */
    float semis;                         /* PITCH, OCTAVE and EDIT's pitch */
    float dec, att;                      /* seconds */
    float cut, res, env;                 /* the filter: cutoff 0..127 (as a note-ish scale), resonance 0..1, env 0..1 */
    float drive, crush;                  /* 0..1 */
    float gl, gr, verb, echo;            /* the pan gains and the sends */
    float glide;                         /* seconds */
    float gate;                          /* LENGTH on the notes' length */
    int filt;                            /* 0 none, 1 the state-variable low-pass, 2 the ladder */
} pc_t;
static pc_t pc[NPART];

/* ================================================================ the voices === */
typedef struct {
    uint8_t on, gate, part, model;
    int8_t note;
    uint8_t acc, slid;
    float vel;
    float pitch, target;                 /* semitones (MIDI), gliding */
    float amp, ac;                       /* the level and its per-sample fall */
    float atk, atk_inc;                  /* the attack ramp 0..1 */
    float e1, e1c, e2, e2c, fe, fec;     /* the fast envelopes (sweep, noise), the filter envelope */
    uint32_t gate_n;                     /* samples until the note lets go */
    uint32_t t;                          /* samples since the start */
    uint32_t seed;
    float ph[7], f[8];                   /* the oscillators' phases; the voice's own state */
    float s1, s2, s3, s4;                /* the filter's state */
    float crush_h, crush_c;              /* the sample-and-hold of CRUSH */
    float vib;                           /* the vibrato's phase */
    float dmul;                          /* this note's decay against the part's (an open hat: longer) */
} voice_t;
static voice_t vc[NVO];
static uint8_t pad_lim = NPADV;

/* BONK's nine kinds: semitones from the note, squares or sines, partials, noise, its decay and the partials' (as a
 * factor on DECAY), how far it bends, a high-pass, the ratios and the levels */
typedef struct { int8_t shift; uint8_t square, n; float noise, nzdec, hdec, bend, hp; float r[6], g[6]; } bonk_t;
static const bonk_t BONK[9] = {
    {-24, 0, 3, 0.0f, 0.1f, 0.2f, 1.0f, 0.0f, {1, 2, 3}, {0.92f, 0.18f, 0.08f}},
    {-24, 0, 2, 0.0f, 0.1f, 0.4f, 0.35f, 0.0f, {1, 2}, {0.98f, 0.09f}},
    {-12, 0, 4, 0.0f, 0.1f, 1.0f, 1.0f, 0.0f, {1, 2.01f, 3.02f, 4.04f}, {0.67f, 0.34f, 0.21f, 0.15f}},
    {-12, 0, 4, 0.78f, 0.8f, 0.25f, 0.24f, 0.0f, {1, 1.47f, 2.09f, 2.56f}, {0.61f, 0.34f, 0.21f, 0.15f}},
    {-12, 0, 3, 0.16f, 0.2f, 0.4f, 0.43f, 0.0f, {1, 1.5f, 2.2f}, {0.92f, 0.24f, 0.11f}},
    {-12, 0, 2, 1.0f, 1.0f, 0.2f, 0.16f, 0.06f, {1, 1.71f}, {0.27f, 0.15f}},
    {12, 1, 6, 0.12f, 0.7f, 1.0f, 0.0f, 0.37f, {1, 1.48f, 1.8f, 2.55f, 2.63f, 3.9f}, {0.27f, 0.27f, 0.27f, 0.27f, 0.27f, 0.27f}},
    {12, 0, 5, 0.0f, 0.1f, 1.4f, 0.0f, 0.0f, {1, 2, 2.76f, 5.4f, 8.93f}, {0.43f, 0.18f, 0.18f, 0.09f, 0.06f}},
    {12, 1, 2, 0.0f, 0.1f, 1.0f, 0.0f, 0.09f, {1, 1.48f}, {0.34f, 0.34f}},
};
static const float CLANG_R[12] = {0.5f, 1.0f, 1.41f, 2.0f, 2.76f, 3.0f, 3.5f, 4.2f, 5.4f, 6.8f, 8.0f, 11.3f};
static const float DRONE_R[12] = {0.5f, 0.75f, 1.0f, 1.333f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f};
static const float VOWF[5][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240}};
static const float VOWA[5][3] = {{1.0f, 0.5f, 0.2f}, {1.0f, 0.4f, 0.25f}, {1.0f, 0.2f, 0.15f}, {1.0f, 0.55f, 0.1f}, {1.0f, 0.3f, 0.05f}};
static const float HAT_R[6] = {1.0f, 1.4846f, 1.8006f, 2.5465f, 2.6322f, 3.8981f};   /* the six metal squares */

/* the note a model sits on when a drum part plays it (its PITCH moves it) */
static const int8_t DRUM_BASE[NMODEL] = {33, 50, 50, 64, 45, 48, 40, 72, 60, 36, 60, 48, 36, 48, 36, 60, 60};

static void voice_on(voice_t *v, const pc_t *c, int note, int vel, int flags, uint32_t gate_n)
{
    int legato = v->on && v->gate && (v->slid || 0) && MODEL_SUSTAINS(c->model) && v->model == c->model;
    float n = (float)note + c->semis;
    v->note = (int8_t)note;
    v->target = n;
    v->gate_n = gate_n;
    v->gate = 1;
    v->acc = (uint8_t)((flags & SF_VEL) == 3u);
    v->vel = (float)vel * (1.0f / 127.0f);
    v->slid = (uint8_t)((flags & SF_SLIDE) != 0);
    if (legato) return;                  /* a slide: on to the new pitch, no new start */
    if (!v->on || c->glide <= 0.0f || !MODEL_SUSTAINS(c->model)) v->pitch = n;
    v->on = 1;
    v->model = (uint8_t)c->model;
    v->t = 0;
    v->amp = 1.0f;
    v->atk = c->att > 0.001f ? 0.0f : 1.0f;
    v->atk_inc = c->att > 0.001f ? ISR / c->att : 1.0f;
    v->e1 = v->e2 = v->fe = 1.0f;
    v->f[0] = (c->model == M_BYTE || c->model == M_DRONE || c->model == M_CLANG) ? 0.0f : 1.0f;
    v->dmul = c->model == M_HATS && (flags & SF_SLIDE) ? 5.0f : 1.0f;
    v->seed = v->seed ? v->seed : 0x9e3779b9u ^ (uint32_t)(v - vc) * 0x1234567u;
    switch (c->model) {                  /* the oscillators start where each model wants them */
    case M_KICK: case M_STRK: case M_BONK: case M_ANVIL: case M_CLANG:
        memset(v->ph, 0, sizeof v->ph);
        break;
    default:
        break;
    }
    if (c->model == M_RASP || c->model == M_VOWL || c->model == M_CLAP || c->model == M_SNARE) {
        /* a fresh start for the resonant filters inside, so each hit rings the same */
        v->f[1] = v->f[2] = v->f[3] = v->f[4] = v->f[5] = v->f[6] = 0.0f;
    }
}

static void voice_off(voice_t *v) { v->gate = 0; }

/* the state-variable filter (Simper's), a coefficient set */
typedef struct { float a1, a2, a3, k; } svc_t;
static inline void svc_set(svc_t *s, float hz, float q)   /* q 0..1: 0 flat, 1 near self-oscillation */
{
    float g = fm_tanf(FM_PI * clampf(hz, 20.0f, 18000.0f) * ISR);
    s->k = 2.0f - 1.96f * q;
    s->a1 = 1.0f / (1.0f + g * (g + s->k));
    s->a2 = g * s->a1;
    s->a3 = g * s->a2;
}
static inline float sv_run(const svc_t *s, float x, float *ic1, float *ic2, float *bp)
{
    float v3 = x - *ic2, v1 = s->a1 * *ic1 + s->a2 * v3, v2 = *ic2 + s->a2 * *ic1 + s->a3 * v3;
    *ic1 = 2.0f * v1 - *ic1;
    *ic2 = 2.0f * v2 - *ic2;
    *bp = v1;
    return v2;
}

/* one chunk of a voice's raw sound (before its filter, drive and level), into o (and a stereo side, sd) */
static void model_run(voice_t *v, const pc_t *c, float *o, float *sd, int n)
{
    int i;
    float f0, inc;
    float C = c->color, Sh = c->shape, Sw = c->sweep, Co = c->contour;
    /* the pitch: gliding to its target */
    if (v->pitch != v->target) {
        float g = c->glide > 0.0f ? 1.0f - fm_expf(-(float)n / (c->glide * 0.35f * SR)) : 1.0f;
        if (v->model == M_ACID && v->slid) g = 1.0f - fm_expf(-(float)n / ((0.02f + Co * 0.2f) * SR));
        v->pitch += (v->target - v->pitch) * g;
        if (fm_fabsf(v->target - v->pitch) < 0.002f) v->pitch = v->target;
    }
    f0 = mtof(v->pitch);
    switch (v->model) {
    case M_KICK: {      /* a sine with a falling pitch, folded by COLOR, a click from CONTOUR */
        float drop = Sw * 5.0f, c1 = coef(0.01f + Sh * 0.12f), drv = 1.0f + C * C * 8.0f, ck = Co * Co;
        for (i = 0; i < n; i++) {
            float f = f0 * fm_exp2f(drop * v->e1 * v->e1), x;
            v->ph[0] += f * ISR; v->ph[0] -= (float)fl(v->ph[0]);
            x = sn(v->ph[0]);
            if (C > 0.0f) x = sat(x * drv);
            x += ck * v->e2 * nz(&v->seed) * 0.6f + (v->t < 40u ? ck * 0.8f : 0.0f);
            v->e1 *= c1; v->e2 *= 0.995f;
            o[i] = x; v->t++;
        }
        break;
    }
    case M_SNARE: {     /* two tones and a band of noise; SHAPE the balance, CONTOUR the snap */
        svc_t s; float bp, c1 = coef(0.02f + Sw * 0.05f), nd = coef(c->dec * (0.3f + Co * 0.7f)), bd = coef(c->dec * 0.35f);
        svc_set(&s, 1200.0f + C * 6000.0f, 0.3f);
        for (i = 0; i < n; i++) {
            float f = f0 * (1.0f + Sw * 1.5f * v->e1), x, ns;
            v->ph[0] += f * ISR; v->ph[0] -= (float)fl(v->ph[0]);
            v->ph[1] += f * 1.47f * ISR; v->ph[1] -= (float)fl(v->ph[1]);
            x = (sn(v->ph[0]) + 0.5f * sn(v->ph[1])) * v->f[0];
            ns = nz(&v->seed);
            sv_run(&s, ns, &v->f[1], &v->f[2], &bp);
            o[i] = x * (1.0f - Sh * 0.8f) + (bp * 1.6f + ns * 0.25f * Co) * v->e2 * (0.3f + Sh);
            v->e1 *= c1; v->e2 *= nd;
            v->f[0] = v->t ? v->f[0] * bd : 1.0f;
            v->t++;
        }
        break;
    }
    case M_CLAP: {      /* a burst of claps (SHAPE spaces them), then the room (SWEEP) */
        svc_t s; float bp, sp = (0.004f + Sh * 0.012f) * SR, tail = coef(c->dec * (0.3f + Sw * 1.5f));
        svc_set(&s, 900.0f + C * 2400.0f, 0.45f);
        for (i = 0; i < n; i++) {
            float ns = nz(&v->seed), e, k = (float)v->t / sp;
            if (k < 3.0f) e = 1.0f - frac(k) * 0.8f;   /* three quick hits */
            else { e = v->f[0]; v->f[0] *= tail; }
            if (v->t == 0) v->f[0] = 1.0f;
            sv_run(&s, ns, &v->f[1], &v->f[2], &bp);
            o[i] = (bp * 2.2f + (ns - bp) * Co * 0.5f) * e;
            v->t++;
        }
        break;
    }
    case M_HATS: {      /* six metal squares and noise (SHAPE), through a high band (COLOR); CONTOUR rings it */
        svc_t s; float bp, hp, mt = Sh, base = f0 * 0.66f;
        svc_set(&s, 5000.0f + C * 8000.0f, 0.2f + Co * 0.6f);
        for (i = 0; i < n; i++) {
            float m = 0.0f, x; int k;
            for (k = 0; k < 6; k++) {
                v->ph[k] += base * HAT_R[k] * ISR; v->ph[k] -= (float)fl(v->ph[k]);
                m += v->ph[k] < 0.5f ? 1.0f : -1.0f;
            }
            x = m * 0.17f * mt + nz(&v->seed) * (1.0f - mt);
            hp = x - sv_run(&s, x, &v->f[1], &v->f[2], &bp);
            o[i] = hp * 0.8f + bp * Co * 0.8f;
            v->t++;
        }
        break;
    }
    case M_STRK: {      /* four sine partials, spread by SHAPE, folded by COLOR, swept by SWEEP, a strike (CONTOUR) */
        float sp = Sh <= 0.5f ? Sh * 2.0f : 1.0f + (Sh - 0.5f) * 3.0f, cc = 0.25f + 0.75f * C;
        float g1 = cc * 0.5f, g2 = cc * 0.333f, g3 = cc * 0.25f, fg = 1.0f + C * 8.0f;
        float bc = coef(c->dec * 0.5f), pcf = coef(0.01f + c->dec * 0.04f), att = Co * (0.5f + v->vel * 0.5f);
        for (i = 0; i < n; i++) {
            float f = f0 * fm_exp2f(Sw * 4.0f * v->e1), x, h, nn;
            v->ph[0] += f * ISR; v->ph[1] += f * (1.0f + sp) * ISR;
            v->ph[2] += f * (1.0f + 2.0f * sp) * ISR; v->ph[3] += f * (1.0f + 3.0f * sp) * ISR;
            v->ph[0] -= (float)fl(v->ph[0]); v->ph[1] -= (float)fl(v->ph[1]);
            v->ph[2] -= (float)fl(v->ph[2]); v->ph[3] -= (float)fl(v->ph[3]);
            h = sn(v->ph[1]) * g1 + sn(v->ph[2]) * g2 + sn(v->ph[3]) * g3;
            x = sn(v->ph[0]) + h * v->e2;
            nn = v->f[0] > 0.001f ? nz(&v->seed) * att * v->f[0] : 0.0f;
            x = x * 0.5f + nn * 0.25f;
            x = fold(x * (1.0f + (fg - 1.0f) * v->e2)) + nn * 0.5f;
            o[i] = x;
            v->e1 *= pcf; v->e2 *= bc;
            v->f[0] = v->t ? v->f[0] * 0.9985f : 1.0f;
            v->t++;
        }
        break;
    }
    case M_BONK: {      /* nine quick drums (SHAPE picks); COLOR the wack, SWEEP the bend, CONTOUR the click */
        const bonk_t *K = &BONK[(int)(Sh * 8.99f)];
        float fb = f0 * fm_exp2f((float)K->shift * (1.0f / 12.0f)), hc = coef(c->dec * K->hdec * 0.6f);
        float nc = coef(c->dec * K->nzdec * 0.5f), pcf = coef(0.008f + c->dec * 0.02f), fg = 1.0f + C * 4.0f;
        float ck = Co * (0.6f + v->vel * 0.4f);
        for (i = 0; i < n; i++) {
            float f = fb * fm_exp2f(Sw * 3.0f * K->bend * v->e1), x = 0.0f, w; int k;
            for (k = 0; k < K->n; k++) {
                float r = K->r[k] * (1.0f + C * 0.15f * (float)k);
                v->ph[k] += f * r * ISR; v->ph[k] -= (float)fl(v->ph[k]);
                w = K->square ? (v->ph[k] < 0.5f ? 1.0f : -1.0f) : sn(v->ph[k]);
                x += w * K->g[k] * (k ? v->e2 : 1.0f);
            }
            x += nz(&v->seed) * K->noise * v->f[0];
            if (K->hp > 0.0f) { v->f[1] += K->hp * (x - v->f[1]); x -= v->f[1]; }
            x = fold(x * fg * 0.8f);
            if (v->t < 64u) x += ck * (1.0f - (float)v->t * (1.0f / 64.0f));
            o[i] = x;
            v->e1 *= pcf; v->e2 *= hc;
            v->f[0] = v->t ? v->f[0] * nc : 1.0f;
            v->t++;
        }
        break;
    }
    case M_ANVIL: {     /* a sine phase-modulated by a sine (SHAPE the ratio) that hits hard (COLOR), rattle (CONTOUR) */
        float r = Sh < 0.5f ? 0.5f + Sh : fm_exp2f((Sh - 0.5f) * 4.0f), idx = C * (2.0f + v->vel * 2.0f);
        float pcf = coef(0.01f + c->dec * 0.05f), mc = coef(0.02f + c->dec * 0.1f), nc = coef(c->dec * 0.3f);
        for (i = 0; i < n; i++) {
            float f = f0 * fm_exp2f(Sw * 4.0f * v->e1), m;
            v->ph[1] += f * r * ISR; v->ph[1] -= (float)fl(v->ph[1]);
            m = sn(v->ph[1]) * idx * v->e2 + nz(&v->seed) * Co * v->f[0] * 0.5f;
            v->ph[0] += f * ISR; v->ph[0] -= (float)fl(v->ph[0]);
            o[i] = sn(v->ph[0] + m * 0.16f);
            v->e1 *= pcf; v->e2 *= mc;
            v->f[0] = v->t ? v->f[0] * nc : 1.0f;
            v->t++;
        }
        break;
    }
    case M_RASP: {      /* noise held at a rate the note sets, a ringing band (CONTOUR), folded (COLOR), rectified (SHAPE) */
        svc_t s; float bp, pcf = coef(0.008f + c->dec * 0.03f), rect = Sh, fg = 1.0f + C * 6.0f, fo;
        fo = f0 * fm_exp2f(Sw * 4.0f * v->e1);
        svc_set(&s, fm_minf(fo * 2.0f, 8000.0f), Co * 0.95f);
        for (i = 0; i < n; i++) {
            float x;
            v->ph[0] += fo * 8.0f * ISR;
            if (v->ph[0] >= 1.0f) { v->ph[0] -= (float)fl(v->ph[0]); v->f[0] = nz(&v->seed); }
            sv_run(&s, v->f[0], &v->f[1], &v->f[2], &bp);
            x = bp * (1.0f + Co * 2.0f);
            x = fold(x * fg);
            if (rect > 0.0f) {
                float hr = x > 0.0f ? x : 0.0f, fr = fm_fabsf(x);
                x = rect < 0.5f ? x + (hr - x) * rect * 2.0f : hr + (fr - hr) * (rect - 0.5f) * 2.0f;
                x = x * 1.6f - 0.4f * rect;
            }
            o[i] = x;
            v->t++;
        }
        v->e1 *= fm_expf(-(float)n * (1.0f - pcf));
        break;
    }
    case M_CLANG: {     /* FM: a ratio from SHAPE, depth COLOR, the strike's life CONTOUR (grit past 3/4), drop SWEEP */
        float r = CLANG_R[(int)(Sh * 11.99f)], mc = coef(0.01f + Co * Co * c->dec * 2.0f), pcf = coef(0.01f + c->dec * 0.03f);
        float fbk = Co > 0.75f ? (Co - 0.75f) * 4.0f : 0.0f, idx = C * 3.0f;
        for (i = 0; i < n; i++) {
            float f = f0 * fm_exp2f(Sw * 3.0f * v->e1), m;
            v->ph[1] += f * r * ISR; v->ph[1] -= (float)fl(v->ph[1]);
            m = sn(v->ph[1] + v->f[0] * fbk * 0.2f);
            v->f[0] = m;
            v->ph[0] += f * ISR; v->ph[0] -= (float)fl(v->ph[0]);
            o[i] = sn(v->ph[0] + m * idx * (Co >= 0.99f ? 1.0f : v->e2) * 0.16f);
            v->e1 *= pcf; v->e2 *= mc;
            v->t++;
        }
        break;
    }
    case M_ACID: {      /* a saw to a square (COLOR); the ladder and its accent are in the filter */
        float dt = f0 * ISR;
        for (i = 0; i < n; i++) {
            float s;
            v->ph[0] += dt; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
            s = saw(v->ph[0], dt);
            if (C > 0.02f) {
                float p2 = v->ph[0] + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
                s = s * (1.0f - C) + (s - saw(p2, dt)) * C * 0.5f;   /* toward a square: two saws half a cycle apart */
            }
            o[i] = s * 0.7f;
        }
        break;
    }
    case M_SCREAM: {    /* three saws (COLOR detunes) hard-synced to a master; SHAPE the sync, SWEEP a dive in, CONTOUR vibrato */
        float vb = Co * 0.6f * fm_minf(1.0f, (float)v->t * (1.0f / 9000.0f)), dive, ratio, dm, d[3];
        int k;
        v->vib += 5.6f * (float)n * ISR; v->vib -= (float)fl(v->vib);
        dive = Sw * 12.0f * v->e1;
        f0 = mtof(v->pitch - dive + vb * sn(v->vib));
        ratio = 1.0f + Sh * 3.0f * (0.6f + 0.4f * v->fe);
        dm = f0 * ISR;
        d[0] = dm * ratio; d[1] = d[0] * (1.0f + C * 0.012f); d[2] = d[0] * (1.0f - C * 0.011f);
        for (i = 0; i < n; i++) {
            float x = 0.0f;
            v->ph[6] += dm;
            if (v->ph[6] >= 1.0f) {        /* the master wraps: the slaves start again (that edge is the scream) */
                v->ph[6] -= 1.0f;
                if (Sh > 0.02f) for (k = 0; k < 3; k++) v->ph[k] = v->ph[6] * ratio;
            }
            for (k = 0; k < 3; k++) {
                v->ph[k] += d[k]; v->ph[k] -= (float)fl(v->ph[k]);
                x += saw(v->ph[k], d[k]);
            }
            o[i] = x * 0.4f;
        }
        v->e1 *= fm_expf(-(float)n / (0.08f * SR));
        break;
    }
    case M_SUPER: {     /* five saws (COLOR spreads them), SHAPE the side saws' level, SWEEP an octave layer, CONTOUR width */
        static const float DET[5] = {0.0f, -0.11f, 0.11f, -0.31f, 0.33f};
        float d[5], side = 0.3f + Sh * 0.7f, oct = (Sw - 0.5f) * 2.0f, w = Co, lay;
        int k;
        for (k = 0; k < 5; k++) d[k] = f0 * fm_exp2f(DET[k] * C * (1.0f / 12.0f) * 3.0f) * ISR;
        lay = f0 * (oct >= 0.0f ? 2.0f : 0.5f) * ISR;
        for (i = 0; i < n; i++) {
            float m, l = 0.0f, r = 0.0f, x;
            for (k = 0; k < ENG_SAWS; k++) {
                v->ph[k] += d[k]; if (v->ph[k] >= 1.0f) v->ph[k] -= 1.0f;
            }
            m = saw(v->ph[0], d[0]);
#ifdef ENG_LITE                  /* three saws: the middle and the inner pair, the side pair doubled to keep the level */
            l = saw(v->ph[1], d[1]) * 2.0f;
            r = saw(v->ph[2], d[2]) * 2.0f;
#else
            l = saw(v->ph[1], d[1]) + saw(v->ph[3], d[3]);
            r = saw(v->ph[2], d[2]) + saw(v->ph[4], d[4]);
#endif
            v->ph[5] += lay; if (v->ph[5] >= 1.0f) v->ph[5] -= 1.0f;
            x = m + (l + r) * side * 0.5f + saw(v->ph[5], lay) * fm_fabsf(oct) * 0.6f;
            o[i] = x * 0.35f;
            sd[i] = (l - r) * side * w * 0.25f;
        }
        break;
    }
    case M_GRIM: {      /* three triangle-to-ramp oscillators (CONTOUR), spread (SHAPE), folded (COLOR), swept (SWEEP) */
        float sp, r1, r2, up = 0.5f + Co * 0.49f, fg;
        if (Sh < 0.33f) { sp = Sh * 3.0f; r1 = fm_exp2f(sp * 0.25f / 12.0f); r2 = 1.0f / r1; }
        else if (Sh < 0.66f) { sp = (Sh - 0.33f) * 3.0f; r1 = 1.0f + sp * 0.5f; r2 = 1.0f - sp * 0.25f; }
        else { sp = (Sh - 0.66f) * 3.0f; r1 = 1.5f + sp * 0.5f; r2 = 0.75f - sp * 0.25f; }
        fg = 1.0f + C * 5.0f * (0.3f + 0.7f * v->fe);
        f0 *= fm_exp2f(Sw * 2.0f * v->e1);
        for (i = 0; i < n; i++) {
            float x = 0.0f; int k;
            float fr[3]; fr[0] = 1.0f; fr[1] = r1; fr[2] = r2;
            for (k = 0; k < 3; k++) {
                float p;
                v->ph[k] += f0 * fr[k] * ISR; v->ph[k] -= (float)fl(v->ph[k]);
                p = v->ph[k];
                x += p < up ? 2.0f * p / up - 1.0f : 1.0f - 2.0f * (p - up) / (1.0f - up);
            }
            o[i] = fold(x * 0.4f * fg);
        }
        v->e1 *= fm_expf(-(float)n / (0.05f * SR));
        break;
    }
    case M_VOWL: {      /* a buzz through three formants: COLOR the vowel, SHAPE the throat, SWEEP talks, CONTOUR buzz */
        svc_t s[3]; float pos = C * 4.0f, th = fm_exp2f((Sh - 0.5f) * 1.2f), q = 0.95f - Co * 0.6f, bp, a[3];
        int k, va; float vf;
        if (Sw != 0.5f) pos += (Sw - 0.5f) * 4.0f * v->e1;
        pos = clampf(pos, 0.0f, 3.999f); va = (int)pos; vf = pos - (float)va;
        for (k = 0; k < 3; k++) {
            float hz = (VOWF[va][k] + (VOWF[va + 1][k] - VOWF[va][k]) * vf) * th;
            a[k] = VOWA[va][k] + (VOWA[va + 1][k] - VOWA[va][k]) * vf;
            svc_set(&s[k], hz, q);
        }
        for (i = 0; i < n; i++) {
            float dt = f0 * ISR, x, y = 0.0f;
            v->ph[0] += dt; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
            x = saw(v->ph[0], dt);
            for (k = 0; k < 3; k++) { sv_run(&s[k], x, &v->f[1 + 2 * k], &v->f[2 + 2 * k], &bp); y += bp * a[k]; }
            o[i] = y * (1.0f + (1.0f - q));
        }
        v->e1 *= fm_expf(-(float)n / (0.12f * SR));
        break;
    }
    case M_DRONE: {     /* a modulator on an interval (SHAPE) and two carriers, wired by SWEEP, detuned by CONTOUR */
        float r = DRONE_R[(int)(Sh * 11.99f)], idx = C * 2.5f * (1.0f + 0.5f * v->e2), wire = Sw * 2.99f, det = 1.0f + Co * 0.03f;
        int w = (int)wire;
        for (i = 0; i < n; i++) {
            float m, x;
            v->ph[1] += f0 * r * ISR; v->ph[1] -= (float)fl(v->ph[1]);
            m = sn(v->ph[1] + (w == 2 ? v->f[0] * 0.25f : 0.0f));
            v->f[0] = m;
            v->ph[0] += f0 * ISR; v->ph[0] -= (float)fl(v->ph[0]);
            v->ph[2] += f0 * (w == 1 ? 0.5f : det) * ISR; v->ph[2] -= (float)fl(v->ph[2]);
            x = sn(v->ph[0] + m * idx * 0.16f);
            x += sn(v->ph[2] + m * idx * (w == 1 ? 0.16f : 0.08f)) * (w == 1 ? 0.8f : Co);
            o[i] = x * 0.6f;
        }
        v->e2 *= fm_expf(-(float)n / (0.2f * SR));
        break;
    }
    case M_BYTE: {      /* bytebeat: COLOR picks the formula, SHAPE its speed, SWEEP a drop, CONTOUR the grit */
        int fm = (int)(C * 7.99f);
        float rate = 8000.0f * fm_exp2f((v->pitch - 60.0f) * (1.0f / 12.0f) + (Sh - 0.5f) * 2.0f - Sw * 3.0f * (1.0f - v->e1));
        for (i = 0; i < n; i++) {
            uint32_t t, b;
            v->f[0] += rate * ISR;
            t = (uint32_t)v->f[0];
            switch (fm) {
            case 0: b = t * (t >> 5 | t >> 8); break;
            case 1: b = t * ((t >> 12 | t >> 8) & 63u & t >> 4); break;
            case 2: b = (t * 5u & t >> 7) | (t * 3u & t >> 10); break;
            case 3: b = t * (t >> 11 & t >> 8 & 123u & t >> 3); break;
            case 4: b = (t >> 6 | t | t >> ((t >> 16) & 15u)) * 10u + ((t >> 11) & 7u); break;
            case 5: b = t * (42u & t >> 10); break;
            case 6: b = (t >> 7 | t | t >> 6) * 10u + 4u * ((t & t >> 13) | t >> 6); break;
            default: b = ((t >> 10) & 42u) * t; break;
            }
            o[i] = ((float)(b & 255u) - 127.5f) * (1.0f / 128.0f) * (0.5f + Co * 0.5f);
        }
        v->e1 *= fm_expf(-(float)n / (0.15f * SR));
        break;
    }
    case M_ZAP: default: {   /* COLOR picks: laser, riser, downer, blip, blast; SHAPE the speed, SWEEP the depth, CONTOUR tone */
        int kind = (int)(C * 4.99f);
        float sp = 0.03f + (1.0f - Sh) * 0.6f, life = (float)v->t * ISR / (c->dec > 0.01f ? c->dec : 0.01f);
        svc_t s = {0.0f, 0.0f, 0.0f, 2.0f}; float bp = 0.0f, x;
        life = clampf(life, 0.0f, 1.0f);
        switch (kind) {
        case 0: inc = f0 * 4.0f * fm_exp2f(-Sw * 6.0f * fm_minf(1.0f, (float)v->t * ISR / sp)) * ISR; break;
        case 1: svc_set(&s, 200.0f * fm_exp2f(life * (3.0f + Sw * 5.0f)), 0.5f + Co * 0.45f); inc = 0.0f; break;
        case 2: svc_set(&s, 12000.0f * fm_exp2f(-life * (3.0f + Sw * 5.0f)), 0.5f + Co * 0.45f); inc = 0.0f; break;
        case 3: inc = f0 * fm_exp2f(Sw * 3.0f * fm_minf(1.0f, (float)v->t * ISR / sp)) * ISR; break;
        default: svc_set(&s, 300.0f + Co * 3000.0f, 0.2f); inc = 0.0f; break;
        }
        for (i = 0; i < n; i++) {
            if (kind == 0) { v->ph[0] += inc; v->ph[0] -= (float)fl(v->ph[0]); x = sn(v->ph[0]) + 0.3f * Co * (v->ph[0] < 0.5f ? 1.0f : -1.0f); }
            else if (kind == 3) { v->ph[0] += inc; v->ph[0] -= (float)fl(v->ph[0]); x = v->ph[0] < 0.5f ? 0.6f : -0.6f; }
            else if (kind == 4) { float ns = nz(&v->seed); x = sv_run(&s, ns * (h01(v->seed) > 0.97f ? 3.0f : 1.0f), &v->f[1], &v->f[2], &bp) * 1.5f; }
            else { sv_run(&s, nz(&v->seed), &v->f[1], &v->f[2], &bp); x = bp * 1.4f; }
            o[i] = x;
            v->t++;
        }
        break;
    }
    }
    if (v->model >= M_ACID && v->model != M_ZAP) v->t += (uint32_t)n;   /* (the drums count their own samples) */
}

/* one chunk of a voice, its filter, drive, crush and envelope, added into the part's buffers */
static void voice_chunk(voice_t *v, const pc_t *c, float *o, float *sd, int n)
{
    float raw[CH], side[CH];
    int i, sustain = MODEL_SUSTAINS(v->model), acid = v->model == M_ACID;
    float rel = coef(c->dec * v->dmul * (sustain ? 0.6f : 1.0f));
    float fec = coef(acid ? 0.05f + c->shape * 1.4f * (v->acc ? 0.5f : 1.0f) : c->dec * 0.5f);
    float cutn, hz, res = c->res, env = c->env, dr, cr;
    if (!v->on) return;
    memset(side, 0, sizeof side);
    model_run(v, c, raw, side, n);
    /* the filter, set once a chunk from its envelope (the ladder's accent opens it further) */
    if (c->filt) {
        float acc = acid && v->acc ? c->sweep : 0.0f;
        cutn = c->cut + (env + acc * 0.5f) * v->fe * 96.0f;
        hz = 16.35f * fm_exp2f(clampf(cutn, 0.0f, 127.0f) * (1.0f / 12.0f) * 0.86f);   /* 16 Hz .. ~18 kHz */
        if (c->filt == 2) {
            float g = 1.0f - fm_expf(-FM_TWO_PI * clampf(hz, 20.0f, 16000.0f) * ISR), k = res * 4.2f + acc * 0.6f;
            for (i = 0; i < n; i++) {
                float x = raw[i] * (1.0f + acc) - k * sat(v->s4);
                v->s1 += g * (sat(x) - v->s1); v->s2 += g * (v->s1 - v->s2);
                v->s3 += g * (v->s2 - v->s3); v->s4 += g * (v->s3 - v->s4);
                raw[i] = v->s4 * (1.0f + k * 0.45f);
            }
        } else {
            svc_t s; float bp;
            svc_set(&s, hz, res * 0.97f);
            for (i = 0; i < n; i++) raw[i] = sv_run(&s, raw[i], &v->s1, &v->s2, &bp);
        }
    }
    v->fe *= fm_expf((float)n * fm_logf(fec > 0.0f ? fec : 1e-6f));
    v->e2 = v->model >= M_ACID ? v->e2 * fm_expf(-(float)n / (0.3f * SR)) : v->e2;
    dr = c->drive;
    cr = c->crush;
    for (i = 0; i < n; i++) {
        float x = raw[i], a;
        if (dr > 0.0f) x = sat(x * (1.0f + dr * dr * 14.0f)) * (1.0f - dr * 0.35f);
        if (cr > 0.0f) {                 /* CRUSH: fewer samples, fewer steps */
            v->crush_c += 1.0f;
            if (v->crush_c >= 1.0f + cr * cr * 24.0f) { v->crush_c = 0.0f; v->crush_h = x; }
            x = v->crush_h;
            if (cr > 0.3f) { float q = 2.0f + (1.0f - cr) * 40.0f; x = (float)fl(x * q + 0.5f) / q; }
        }
        /* the level: the attack, then a held note lets go after its gate (the drums fall from the start) */
        if (v->atk < 1.0f) { v->atk += v->atk_inc; if (v->atk > 1.0f) v->atk = 1.0f; }
        if (sustain) {
            if (v->gate) { if (v->gate_n) { if (--v->gate_n == 0) v->gate = 0; } }
            else v->amp *= rel;
        } else v->amp *= rel;
        a = v->amp * v->atk * (0.35f + 0.65f * v->vel) * (v->acc ? 1.25f : 1.0f);
        o[i] += x * a;
        sd[i] += side[i] * a;
    }
    if (v->amp < 0.0005f) { v->on = 0; v->gate = 0; }
}

/* ================================================================ the sequencer === */
typedef struct { uint8_t chunk, flags, vel; int8_t note, n; uint32_t gate; } ev_t;
/* a ratchet's later hits, when they fall in a later block */
typedef struct { uint32_t at; int8_t note, n; uint8_t vel, flags; uint32_t gate; } pend_t;
#define NPEND 8
static pend_t pend[NPART][NPEND];
static uint8_t npend[NPART];
/* the parameter locks: each part's targets on the step it is on (-1 none), and where the slewed ones have got to */
static int16_t lk_tgt[NPART][NPP];
static float lk_cur[NPART][NPP];
static int8_t played[NPART];
static float scene_x, g_lmul = 1.0f, g_morph;
static void cook_part(int p, float slew_k);
#define NEV 24
static ev_t evq[NPART][NEV];
static uint8_t nev[NPART];

typedef struct {
    float next, grid;                    /* when the next step plays (in 16ths of song time), and the unswung grid */
    uint32_t count;                      /* steps played */
    int8_t pos[3], dir[3];               /* each playhead's step and its ping-pong way */
    uint8_t wrapped;
    uint8_t hown[3];                     /* playheads 2 and 3: stepping on their own clock (a SPEED not SAME) */
    float hnext[3], hgrid[3];            /* ... and that clock, as next and grid above */
    uint32_t hcount[3];
} track_t;
static track_t trk[NPART];
static float q16;                        /* the song's time, in 16ths, within 4 bars (wraps at 64) */
static uint32_t bar_n, rng = 74565u;   /* the random seed (any number but 0) */
static uint8_t playing, sect, chord_i, chain_i, song_bar;
static int8_t last_note[NPART];
static uint32_t hits[NPART];
static uint8_t hitvel[NPART];
static float bpm_now = 124.0f;
static uint32_t blocks;
/* MIDI clock in */
static uint32_t ext_last, ext_beat_block, tick_count, ext_ticks_pend;
static float ext_bpm;
static uint8_t ext_seen, ext_start, ext_stop;
static float clk_out_acc;
/* the chop's dice */
static uint8_t chop_fx[16];
static uint8_t chop_map[16];
static uint8_t chop_seed_was = 0xFF, reroll_was;
static float pump_e;                     /* the pump's envelope: 1 at a kick, falling */
static float duck[256];                  /* this block's duck on everything but the kick */
static uint8_t kick_at[NCHK];            /* the kick started in this chunk */
static uint8_t aud_part = 0xFF, aud_vel;
/* the auto-glitch and the chop asking the master's repeat */
static uint8_t chop_rpt, glitch_rpt;
static float glitch_left;

static int dur_steps_len(int p) { int L = eng_song.pp[p][PP_LEN]; return L < 1 ? 1 : L > NSTEP ? NSTEP : L; }

static void chop_roll(void)             /* the dice: which slices move, and each slice's effect */
{
    int i;
    uint32_t sd = (uint32_t)eng_song.sg[SG_CHSEED] * 7919u + eng_live.reroll * 104729u + 17u;
    float ord = (float)eng_song.sg[SG_CHOP] * (1.0f / 127.0f), fxd = (float)eng_song.sg[SG_FXDENS] * (1.0f / 127.0f);
    for (i = 0; i < 16; i++) {
        chop_map[i] = (uint8_t)i;
        if (h01(sd + (uint32_t)i * 31u) < ord) chop_map[i] = (uint8_t)(hash32(sd ^ (uint32_t)i * 977u) & 15u);
        chop_fx[i] = h01(sd + 5000u + (uint32_t)i * 13u) < fxd ? (uint8_t)(1u + hash32(sd + 900u + (uint32_t)i) % 6u) : 0u;
    }
}

static void advance(track_t *t, int h, int L, int dir)
{
    int p = t->pos[h];
    switch (dir) {
    case DIR_BACK: p--; if (p < 0) { p = L - 1; if (!h) t->wrapped = 1; } break;
    case DIR_PING:
        if (L <= 1) p = 0;
        else {
            if (!t->dir[h]) t->dir[h] = 1;
            p += t->dir[h];
            if (p >= L) { p = L - 2; t->dir[h] = -1; }
            if (p < 0) { p = 1; t->dir[h] = 1; if (!h) t->wrapped = 1; }
        }
        break;
    case DIR_RAND: p = (int)(xs(&rng) % (uint32_t)L); if (!h && t->count % (uint32_t)L == 0u) t->wrapped = 1; break;
    case DIR_DRUNK: p += (xs(&rng) & 1u) ? 1 : -1; if (p < 0) p = L - 1; if (p >= L) { p = 0; if (!h) t->wrapped = 1; } break;
    default: p++; if (p >= L) { p = 0; if (!h) t->wrapped = 1; } break;
    }
    t->pos[h] = (int8_t)(p % L);
}

static void mutate(int p)               /* a living pattern: a few steps change each time round */
{
    int L = dur_steps_len(p), k, amt = eng_song.pp[p][PP_MUTATE];
    step_t *st = eng_song.st[sect][p];
    if (!amt) return;
    for (k = 0; k < L; k++) {
        if ((int)(xs(&rng) % 512u) >= amt) continue;
        if (PART_IS_DRUM(p)) {
            if (st[k].f & SF_VEL) { if (p != PT_KICK || (k & 3)) st[k].f &= (uint8_t)~SF_VEL; }
            else st[k].f = (uint8_t)((st[k].f & ~SF_VEL) | (1u + xs(&rng) % 3u));
        } else if (st[k].f & SF_VEL) {
            int d = (int)(xs(&rng) % 5u) - 2;
            st[k].n = (int8_t)eclampi(st[k].n + d, -7, 14);
        }
    }
}

static void emit(int p, int chunk, int note, int vel, int flags, uint32_t gate, int n)
{
    ev_t *e;
    if (nev[p] >= NEV) return;
    e = &evq[p][nev[p]++];
    e->chunk = (uint8_t)chunk; e->note = (int8_t)note; e->vel = (uint8_t)vel; e->flags = (uint8_t)flags; e->gate = gate;
    e->n = (int8_t)n;
}
static void emit_at(int p, uint32_t at, int note, int vel, int flags, uint32_t gate, int n)   /* at: samples from now */
{
    if (at < NCHK * CH) { emit(p, (int)(at / CH), note, vel, flags, gate, n); return; }
    if (npend[p] < NPEND) {
        pend_t *q = &pend[p][npend[p]++];
        q->at = at - NCHK * CH; q->note = (int8_t)note; q->n = (int8_t)n; q->vel = (uint8_t)vel; q->flags = (uint8_t)flags;
        q->gate = gate;
    }
}
static void pend_block(void)            /* the ratchets that fall in this block */
{
    int p, k;
    for (p = 0; p < NPART; p++)
        for (k = 0; k < npend[p];) {
            pend_t *q = &pend[p][k];
            if (q->at < NCHK * CH) {
                emit(p, (int)(q->at / CH), q->note, q->vel, q->flags, q->gate, q->n);
                *q = pend[p][--npend[p]];
            } else { q->at -= NCHK * CH; k++; }
        }
}
static void locks_step(int p, int idx)  /* the step a part has reached: its locks become the targets */
{
    int i, any = 0;
    for (i = 0; i < NPP; i++) lk_tgt[p][i] = -1;
    for (i = 0; i < NLOCK; i++) {
        uint32_t l = eng_song.lock[i];
        if (l && LK_PART(l) == p && LK_STEP(l) == idx && LK_SECT(l) == sect) { lk_tgt[p][LK_PP(l) % NPP] = (int16_t)LK_VAL(l); any = 1; }
    }
    if (any || !(eng_song.slew >> p & 1u)) cook_part(p, 0.0f);   /* stepped: the sound changes on this note */
}

static const uint8_t VEL[4] = {0, 52, 100, 127};

/* the note a step plays: drums on their model's note, the others on the scale from the chord's root */
static int step_note(int p, int n)
{
    if (PART_IS_DRUM(p)) return DRUM_BASE[eng_song.pp[p][PP_MODEL]] + n;
    {
        static const int8_t BASE[NPART] = {0, 0, 0, 0, 36, 60, 48, 60};
        int root = eng_song.chord[chord_i % NCHORD] & CH_DEG, oct = eng_song.pp[p][PP_OCT] - 2;
        return BASE[p] + 12 * oct + eng_scale_note(eng_song.sg[SG_KEY], eng_song.sg[SG_SCALE], root + n);
    }
}

static void fire(int p, int chunk, float step_samples, unsigned mask, float grid)   /* mask: the playheads that step now */
{
    track_t *t = &trk[p];
    int L = dur_steps_len(p), dir = eng_song.pp[p][PP_DIR], heads = eng_song.pp[p][PP_HEADS], h;
    int g16 = (int)(grid) & 15, slen = 1 << eng_song.sg[SG_SLICE], sl = g16 / slen, fx = 0, shift = eng_song.pp[p][PP_SHIFT];
    float dens = (float)eng_song.sg[SG_DENS] * (1.0f / 64.0f) - 1.0f;   /* -1 thin .. +1 fill */
    if (heads < 1) heads = 1;
    if (heads > 3) heads = 3;
    if (PART_IS_DRUM(p) && eng_live.shuffle) dir = DIR_RAND;
    if (sl < 16 / slen) fx = chop_fx[sl];
    for (h = 0; h < heads; h++) {
        int pos = t->pos[h], idx, vel, fl_, note, rat, k;
        step_t s;
        if (!(mask >> h & 1u)) continue;
        if (eng_song.sg[SG_CHOP]) {      /* the chop: this slice read from another slice's place */
            int ns = chop_map[sl % 16] % (16 / slen);
            pos += (ns - sl) * slen;
        }
        if (fx == 4) pos = pos - (g16 % slen) + (slen - 1 - g16 % slen);   /* the slice backwards */
        idx = ((pos + shift) % L + L) % L;
        if (!h) { played[p] = (int8_t)idx; locks_step(p, idx); }
        s = eng_song.st[sect][p][idx];
        fl_ = s.f;
        vel = (int)(fl_ & SF_VEL);
        if (eng_live.fill && PART_IS_DRUM(p)) {   /* a fill: the snare rolls up, the kick on fours, the hats tight */
            int b = (int)t->grid & 15;
            if (p == PT_SNARE) { vel = b > 7 ? 3 : 2; fl_ = (fl_ & ~SF_RAT) | (b > 11 ? 2u << SF_RAT_SH : 0u); }
            else if (p == PT_KICK) vel = (b & 3) == 0 ? 3 : 0;
            else if (p == PT_HATS) { vel = 2; fl_ = (fl_ & ~SF_RAT) | 1u << SF_RAT_SH; }
        }
        if (dens < 0.0f && vel && h01(eng_song.seed + (uint32_t)(idx * 8 + p) * 131u + bar_n * 7u) < -dens * 0.9f
            && !(p == PT_KICK && (idx & 3) == 0)) vel = 0;
        if (dens > 0.0f && !vel && PART_IS_DRUM(p) && h01(eng_song.seed + (uint32_t)(idx * 8 + p) * 977u + bar_n) < dens * 0.45f)
            vel = 1;
        if (dens > 0.0f && vel && h01((uint32_t)(idx * 8 + p) * 1597u + bar_n * 3u) < dens * 0.25f)
            fl_ = (fl_ & ~SF_RAT) | 1u << SF_RAT_SH;
        if ((fl_ & SF_CHANCE) && (xs(&rng) & 1u)) vel = 0;
        if (fx == 5) vel = 0;            /* the dice: a gap */
        if (!vel) continue;
        if (eng_live.kb_on && p == eng_live.kb_part) continue;   /* PLAY mode: the keys play this part, its steps rest */
        if (fx == 1) fl_ = (fl_ & ~SF_RAT) | 2u << SF_RAT_SH;   /* the dice: a stutter */
        note = step_note(p, s.n);
        if (fx == 2 && !PART_IS_DRUM(p)) note += 12;
        if (fx == 3 && !PART_IS_DRUM(p)) note -= 12;
        if (fx == 2 && PART_IS_DRUM(p)) note += 5;
        if (eng_live.pi == PI_OCTUP && !PART_IS_DRUM(p)) note += 12;
        if (eng_live.pi == PI_OCTDN && !PART_IS_DRUM(p)) note -= 12;
        rat = 1 + (int)((fl_ & SF_RAT) >> SF_RAT_SH);
        {   /* the note's length: GATE (64 a step), LENGTH and TIE */
            float g = (float)eng_song.pp[p][PP_GATE] * (1.0f / 64.0f), gs;
            if (g > 1.0f) g = 1.0f + (g - 1.0f) * 7.0f;
            if (fl_ & SF_TIE) g += 1.0f;
            gs = g * step_samples * pc[p].gate / (float)rat;
            if (gs < 64.0f) gs = 64.0f;
            for (k = 0; k < rat; k++) {
                emit_at(p, (uint32_t)chunk * CH + (uint32_t)((float)k * step_samples / (float)rat), note,
                        VEL[vel] - (k && k == rat - 1 ? 0 : k * 6), fl_, (uint32_t)gs, s.n);
            }
        }
        if (p == PT_KICK && chunk < (int)NCHK) kick_at[chunk] = 1;
        hits[p]++; hitvel[p] = VEL[vel];
        last_note[p] = (int8_t)note;
    }
    for (h = 0; h < heads; h++) {        /* the playheads move on: the second the other way, the third drunk */
        int d = h == 0 ? dir : h == 1 ? (dir == DIR_FWD ? DIR_BACK : dir == DIR_BACK ? DIR_FWD : dir) : DIR_DRUNK;
        if (mask >> h & 1u) advance(t, h, L, d);
    }
    if (!(mask & 1u)) return;            /* (a playhead on its own clock: the rest is the first head's) */
    if (fx == 6 && !chop_rpt) chop_rpt = 1;
    t->count++;
    if (t->wrapped) { t->wrapped = 0; mutate(p); }
}

static void seq_reset(void)
{
    int p, h;
    for (p = 0; p < NPART; p++) {
        int L = dur_steps_len(p);
        trk[p].next = trk[p].grid = (float)fl(q16 + 0.999f);
        trk[p].count = 0;
        for (h = 0; h < 3; h++) { trk[p].pos[h] = (int8_t)(h == 1 ? L / 2 : 0); trk[p].dir[h] = 1; trk[p].hown[h] = 0; }
        if (eng_song.pp[p][PP_DIR] == DIR_BACK) trk[p].pos[0] = (int8_t)(L - 1);
    }
}

static void new_bar(void)               /* the bar line: the section asked for, the song, the chord */
{
    int ns = -1;
    bar_n++;
    if (eng_live.song_mode == 2 && eng_song.narr) {   /* the recorded song plays itself */
        uint16_t a;
        song_bar = (uint8_t)((song_bar + 1) % eng_song.narr);
        a = eng_song.arr[song_bar];
        ns = (a >> 8) & 3;
        eng_song.mutes = (uint8_t)a;
    } else if (eng_live.want_sect != 0xFF) {
        ns = eng_live.want_sect & 3;
        eng_live.want_sect = 0xFF;
        chain_i = 0;
    } else if (eng_song.chain[0] != 0xFF && eng_song.chain[1] != 0xFF) {   /* a chain: the next section each bar */
        int k = 0;
        while (k < NSECT && eng_song.chain[k] != 0xFF) k++;
        if ((bar_n & 1u) == 0u) {        /* (two bars each) */
            chain_i = (uint8_t)((chain_i + 1) % k);
            ns = eng_song.chain[chain_i] & 3;
        }
    }
    if (ns >= 0 && ns != sect) { sect = (uint8_t)ns; eng_song.sect = sect; seq_reset(); }
    if (eng_live.song_mode == 1 && eng_song.narr < NARR) {   /* recording the song: each bar as it was */
        eng_song.arr[eng_song.narr++] = (uint16_t)((uint16_t)sect << 8 | eng_live.mutes);
        song_bar = (uint8_t)(eng_song.narr - 1);
    }
    {   /* the chord: CHORDS of the progression, CHORD BARS each */
        int nc = eng_song.sg[SG_CHORDS], cb = eng_song.sg[SG_CBARS];
        if (nc < 1) nc = 1;
        if (cb < 1) cb = 1;
        chord_i = (uint8_t)((bar_n / (uint32_t)cb) % (uint32_t)nc);
    }
}

static void clock_out(float d16)        /* MIDI clock out: 24 a beat, 6 a 16th */
{
    if (!eng_live.clock_out || !playing) return;
    clk_out_acc += d16 * 6.0f;
    while (clk_out_acc >= 1.0f) { clk_out_acc -= 1.0f; plat_midi_send(0x0Fu | 0xF8u << 8, TO_USB); }
}

static void seq_block(uint32_t n)
{
    int p, c, ext = eng_live.clock_in && ext_seen && (blocks - ext_last) * 256u < 22050u;
    float d16, spd = eng_song.sg[SG_SPEED] == 0 ? 0.5f : eng_song.sg[SG_SPEED] == 2 ? 2.0f : 1.0f;
    for (p = 0; p < NPART; p++) nev[p] = 0;
    memset(kick_at, 0, sizeof kick_at);
    pend_block();
    if (ext) { bpm_now = ext_bpm > 0.0f ? ext_bpm : bpm_now; }
    else bpm_now = (float)eng_song.sg[SG_BPM];
    if (ext_start) { ext_start = 0; eng_live.play = 1; }
    if (ext_stop) { ext_stop = 0; eng_live.play = 0; }
    if (eng_live.play != playing) {
        playing = eng_live.play;
        if (playing) {
            q16 = 0.0f; bar_n = 0; chain_i = 0; song_bar = 0;
            sect = eng_song.sect & 3;
            if (eng_live.song_mode == 1) eng_song.narr = 0;
            if (eng_live.song_mode == 2 && eng_song.narr) { sect = (uint8_t)(eng_song.arr[0] >> 8 & 3); eng_song.mutes = (uint8_t)eng_song.arr[0]; }
            if (eng_live.song_mode == 1) eng_song.arr[eng_song.narr++] = (uint16_t)((uint16_t)sect << 8 | eng_live.mutes);
            chord_i = 0;
            seq_reset();
            clk_out_acc = 0.0f;
            if (eng_live.clock_out) plat_midi_send(0x0Fu | 0xFAu << 8, TO_USB);
        } else {
            for (p = 0; p < NVO; p++) voice_off(&vc[p]);
            for (p = 0; p < NPART; p++) { npend[p] = 0; played[p] = -1; }
            if (eng_live.clock_out) plat_midi_send(0x0Fu | 0xFCu << 8, TO_USB);
        }
    }
    {   /* the chop's dice: cheap, rolled each block from the seed (the same seed, the same dice) */
        chop_seed_was = eng_song.sg[SG_CHSEED]; reroll_was = eng_live.reroll;
        chop_roll();
    }
    if (!playing) return;
    if (ext) { d16 = (float)ext_ticks_pend * (1.0f / 6.0f) / (float)NCHK; ext_ticks_pend = 0; }
    else d16 = (float)CH * bpm_now * (4.0f / 60.0f) * ISR;
    clock_out(d16 * (float)NCHK);
    d16 *= spd;
    {
        float sw = (float)eng_song.sg[SG_SWING] * 0.005f;   /* up to half a 16th late on the off 16ths */
        float step_samples_1 = 60.0f / (bpm_now * 4.0f) * SR / spd;
        for (c = 0; c < (int)NCHK; c++) {
            float qe = q16 + d16;
            if (fl(qe / 16.0f) != fl(q16 / 16.0f)) new_bar();
            for (p = 0; p < NPART; p++) {
                track_t *t = &trk[p];
                static const uint8_t RN[9] = RATE_NUM, RD[9] = RATE_DEN;
                int ri = eng_song.pp[p][PP_RATE] % 9;
                float len = (float)RD[ri] / (float)RN[ri];
                int guard = 0, h, heads = eng_song.pp[p][PP_HEADS];
                unsigned mask = 1u;
                for (h = 1; h < 3; h++) {        /* playheads 2 and 3: with the first, or on their own clock */
                    int sp = eng_song.pp[p][PP_SPD2 + h - 1] % 9;
                    if (h >= heads) t->hown[h] = 0;
                    else if (sp == HEAD_SAME) { t->hown[h] = 0; mask |= 1u << h; }
                    else if (!t->hown[h]) { t->hown[h] = 1; t->hgrid[h] = t->grid; t->hnext[h] = t->next; t->hcount[h] = t->count; }
                }
                while (t->next < qe && guard++ < 4) {
                    fire(p, c, step_samples_1 * len, mask, t->grid);
                    t->grid += len;
                    t->next = t->grid + ((t->count & 1u) && len <= 1.0f ? sw * len : 0.0f);
                }
                for (h = 1; h < 3; h++) {
                    static const uint8_t HN[9] = HEAD_NUM, HD[9] = HEAD_DEN;
                    int sp = eng_song.pp[p][PP_SPD2 + h - 1] % 9;
                    float hl = len * (float)HD[sp] / (float)HN[sp];
                    if (!t->hown[h]) continue;
                    guard = 0;
                    while (t->hnext[h] < qe && guard++ < 8) {
                        fire(p, c, step_samples_1 * hl, 1u << h, t->hgrid[h]);
                        t->hgrid[h] += hl;
                        t->hcount[h]++;
                        t->hnext[h] = t->hgrid[h] + ((t->hcount[h] & 1u) && hl <= 1.0f ? sw * hl : 0.0f);
                    }
                }
            }
            q16 = qe;
            if (q16 >= 64.0f) {
                q16 -= 64.0f;
                for (p = 0; p < NPART; p++) {
                    trk[p].next -= 64.0f; trk[p].grid -= 64.0f;
                    trk[p].hnext[1] -= 64.0f; trk[p].hgrid[1] -= 64.0f; trk[p].hnext[2] -= 64.0f; trk[p].hgrid[2] -= 64.0f;
                }
            }
        }
    }
    (void)n;
}

/* ================================================================ the master effects === */
#ifdef ENG_LITE                         /* a lighter build (the SMK-37): four reverb lines, spread over the same range */
#define RVN 4
static const uint16_t RVL[RVN] = {1361, 1847, 2389, 3011};
static float rvb1[1361] PLAT_POOL, rvb3[1847] PLAT_POOL, rvb5[2389] PLAT_POOL, rvb7[3011] PLAT_POOL;
static float *const RVB[RVN] = {rvb1, rvb3, rvb5, rvb7};
#else
#define RVN 8
static const uint16_t RVL[RVN] = {1123, 1361, 1597, 1847, 2081, 2389, 2711, 3011};
static float rvb0[1123] PLAT_POOL, rvb1[1361] PLAT_POOL, rvb2[1597] PLAT_POOL, rvb3[1847] PLAT_POOL;
static float rvb4[2081] PLAT_POOL, rvb5[2389] PLAT_POOL, rvb6[2711] PLAT_POOL, rvb7[3011] PLAT_POOL;
static float *const RVB[RVN] = {rvb0, rvb1, rvb2, rvb3, rvb4, rvb5, rvb6, rvb7};
#endif
#define AP1 241
#define AP2 383
static float rap1[AP1] PLAT_POOL, rap2[AP2] PLAT_POOL;
#define DLN 24576                       /* the delay, at half rate: 1.1 s */
static int16_t dll[DLN] PLAT_POOL, dlr[DLN] PLAT_POOL;
#define RBN 24576                       /* the punch-ins' last half second, full rate */
static int16_t rbl[RBN] PLAT_POOL, rbr[RBN] PLAT_POOL;
#define FLN 1024
static float fll[FLN] PLAT_POOL, flr[FLN] PLAT_POOL;
#define CBN 1024                        /* the comb: down to 43 Hz */
static float cbl[CBN] PLAT_POOL, cbr[CBN] PLAT_POOL;
#define RUN 4096                        /* the rumble's line, at an eighth of the rate */
static float rum[RUN] PLAT_POOL;

static struct {
    uint32_t rvw[RVN], ap1w, ap2w, dlw, flw, cbw, rbw, ruw;
    float rvlp[RVN];
    float dfl, dfr, dlp_l, dlp_r, dhalf_l, dhalf_r;
    int half;
    float djl[2], djb[2], djl2[2], djb2[2];
    float php, phs[2][6], phfb[2];
    float flp, cbs[2];
    float crh[2], crc;
    float rud, rulp, rulp2, ruacc, ruacc_n, ruout;
    /* the punch-ins */
    uint8_t pi_was, frozen, tape_held;   /* tape_held: the tape stop has stopped recording (its buffer is full) */
    float tape_len;                      /* the tape stop's length in samples, set by the hit */
    float rd, rspeed, rlen, rpos0, rx;   /* the read head, its speed, the loop's length and start */
    float rcount;
    float tgate, wob;
    float smooth_lp[2], smooth_hp[2];
    float lvl, gain_now;
    float ring;
    float vin_lp[2];
} fx;

/* 0.3.5: the phone's effects pad. CC 102 to 115 (any channel) play FILTER (the DJ filter: 64 off), REVERB, DELAY, ECHO,
 * GLITCH, PUMP, RUMBLE, DRIVE, COMB, PHASER, FLANGER, CRUSH, SCENE and MORPH over their knobs, 0-127 their whole range;
 * CC 116 0 (the finger lifted) springs every one back to its knob, as the snap-back macros do. Nothing is saved and
 * nothing is sent back out */
#define PAD_CC0 102u
#define NPAD 14
#define PAD_CC_TOUCH 116u
static const uint8_t PAD_SG[NPAD] = {SG_FILTER, SG_REVERB, SG_DELAY, SG_ECHO, SG_GLITCH, SG_PUMP, SG_RUMBLE, SG_DRIVE,
                                     SG_COMB, SG_PHASER, SG_FLANGER, SG_CRUSH, SG_SCENE, SG_MORPH};
static uint8_t pad_v[NPAD];
static volatile uint16_t pad_set;        /* the ones the pad holds (bit = PAD_SG index) */
static float pad_sg(int i, int sg) { return pad_set >> i & 1u ? (float)pad_v[i] : (float)eng_song.sg[sg]; }
static float eff_sg[NSG];
static float fx_val(int id) { return eff_sg[id] * (1.0f / 127.0f); }
static float beat_samples(void) { return 60.0f / bpm_now * SR; }

static inline float rb_read(const int16_t *b, float pos)   /* the punch-in buffer at a fractional place */
{
    int32_t i = fl(pos);
    float f = pos - (float)i, a, c;
    i %= RBN; if (i < 0) i += RBN;
    a = (float)b[i];
    c = (float)b[(i + 1) % RBN];
    return (a + (c - a) * f) * (1.0f / 32767.0f);
}

/* the punch-ins and the auto-glitch on the last half second: repeats, tape stop, freeze, reverse, half time */
static void punch_buf(float *b, uint32_t n)
{
    int pi = eng_live.pi;
    float depth = (float)eng_live.pi_vel * (1.0f / 127.0f), bs = beat_samples();
    int mode = 0;                        /* 0 thru, 1 loop, 2 tape, 3 reverse, 4 half, 5 spin, 6 scatter */
    float len = 0.0f;
    uint32_t i;
    switch (pi) {
    case PI_RPT4: mode = 1; len = bs; break;
    case PI_RPT8: mode = 1; len = bs * 0.5f; break;
    case PI_RPT16: mode = 1; len = bs * 0.25f; break;
    case PI_RPT32: mode = 1; len = bs * 0.125f; break;
    case PI_RPT8T: mode = 1; len = bs / 3.0f; break;
    case PI_RPT16T: mode = 1; len = bs / 6.0f; break;
    case PI_ROLL: mode = 1; len = bs * 0.5f; break;
    case PI_RPTDN: mode = 1; len = bs * 0.25f; break;
    case PI_FREEZE: mode = 1; len = bs * 0.125f; break;
    case PI_TAPE: mode = 2; break;
    case PI_REV: mode = 3; len = bs; break;
    case PI_HALF: mode = 4; len = bs * 0.5f; break;
    case PI_SPIN: mode = 5; break;
    case PI_SCATTER: mode = 6; len = bs * 0.25f; break;
    default: break;
    }
    if (!mode && (chop_rpt || glitch_left > 0.0f)) {   /* the chop's dice or GLITCH: a short repeat */
        mode = 1; len = bs * (glitch_rpt ? 0.0625f : 0.125f);
    }
    if (len > (float)(RBN - 512)) len = (float)(RBN - 512);
    if (mode != fx.pi_was) {             /* a new punch-in: the loop starts from what just played */
        fx.pi_was = (uint8_t)mode;
        fx.rlen = len;
        fx.rpos0 = (float)fx.rbw - len;
        fx.rd = 0.0f; fx.rspeed = 1.0f; fx.rcount = 0.0f; fx.rx = 0.0f;
        /* the tape stop: 1 beat (soft) to 4 beats (hard), at most what the buffer can hold (8 x its length) */
        fx.tape_len = fm_minf(bs * (1.0f + 3.0f * depth), (float)(RBN - 1024) * 7.5f);
        fx.tape_held = 0;
    }
    for (i = 0; i < n; i++) {
        float l = b[2 * i], r = b[2 * i + 1], ol = l, or_ = r, pos, x, fade;
        int write = mode == 0 || mode == 4 || mode == 6 || (mode == 2 && !fx.tape_held);
        switch (mode) {
        case 1: {                        /* a loop of the last len samples, its seam faded */
            float L2 = fx.rlen;
            if (pi == PI_ROLL) { L2 = fx.rlen * fm_exp2f(-fm_minf(fx.rcount / bs, 1.0f) * 2.0f); if (L2 < 64.0f) L2 = 64.0f; }
            if (fx.rd >= L2) { fx.rd -= L2; if (pi == PI_RPTDN) fx.rspeed *= 0.94f; }
            pos = fx.rpos0 + fx.rd;
            fade = fm_minf(1.0f, fm_minf(fx.rd, L2 - fx.rd) * (pi == PI_FREEZE ? 1.0f / 600.0f : 1.0f / 48.0f));
            ol = rb_read(rbl, pos) * fade; or_ = rb_read(rbr, pos) * fade;
            fx.rd += pi == PI_RPTDN ? fx.rspeed : 1.0f;
            break;
        }
        case 2: {                        /* the tape stops: the read head slows from full speed to nothing */
            /* The music keeps recording while the read head falls behind it. When the head is a whole buffer
             * behind, the recording stops and the head plays out what's left (it's slow by then). */
            float g;
            fx.rspeed = fm_maxf(0.0f, 1.0f - fx.rcount / fx.tape_len);
            pos = fx.rpos0 - 2.0f + fx.rd;
            if (fx.tape_held) pos = fm_minf(pos, fx.rpos0 - 3.0f + fx.rx);   /* never past the last sample recorded */
            g = fm_minf(1.0f, fx.rspeed * 5.0f);   /* full level until the last fifth */
            ol = rb_read(rbl, pos) * g;
            or_ = rb_read(rbr, pos) * g;
            fx.rd += fx.rspeed;
            if (!fx.tape_held && fx.rcount - fx.rd >= (float)(RBN - 1024)) { fx.tape_held = 1; fx.rx = fx.rcount + 1.0f; }
            break;
        }
        case 3:                          /* the last beat backwards, again and again */
            if (fx.rd >= fx.rlen) fx.rd -= fx.rlen;
            pos = fx.rpos0 + fx.rlen - fx.rd;
            fade = fm_minf(1.0f, fm_minf(fx.rd, fx.rlen - fx.rd) * (1.0f / 64.0f));
            ol = rb_read(rbl, pos) * fade; or_ = rb_read(rbr, pos) * fade;
            fx.rd += 1.0f;
            break;
        case 4: {                        /* half time: each half beat played at half speed */
            float seg = fx.rlen;
            if (fx.rd >= seg * 2.0f) { fx.rd = 0.0f; fx.rpos0 = (float)fx.rbw - seg * 0.5f; }
            pos = fx.rpos0 + fx.rd * 0.5f;
            fade = fm_minf(1.0f, fm_minf(fx.rd, seg * 2.0f - fx.rd) * (1.0f / 128.0f));
            ol = rb_read(rbl, pos) * fade; or_ = rb_read(rbr, pos) * fade;
            fx.rd += 1.0f;
            break;
        }
        case 5:                          /* a spin back: backwards, faster, then gone */
            fx.rspeed = 1.0f + fx.rcount / (bs * 0.25f) * 3.0f;
            fx.rd += fx.rspeed;
            pos = fx.rpos0 + fx.rlen - fx.rd;
            fade = fm_maxf(0.0f, 1.0f - fx.rcount / (bs * 0.75f));
            ol = rb_read(rbl, pos) * fade; or_ = rb_read(rbr, pos) * fade;
            break;
        case 6: {                        /* scatter: each 16th from somewhere in the last beat */
            float seg = bs * 0.25f;
            if (fx.rd >= seg || fx.rcount == 0.0f) {
                fx.rd = 0.0f;
                fx.rpos0 = (float)fx.rbw - seg * (1.0f + (float)(xs(&rng) % 3u));
            }
            pos = fx.rpos0 + fx.rd;
            fade = fm_minf(1.0f, fm_minf(fx.rd, seg - fx.rd) * (1.0f / 48.0f));
            ol = rb_read(rbl, pos) * fade; or_ = rb_read(rbr, pos) * fade;
            fx.rd += 1.0f;
            break;
        }
        default: break;
        }
        fx.rcount += 1.0f;
        if (write) {
            x = l; x = clampf(x, -1.0f, 1.0f); rbl[fx.rbw] = (int16_t)(x * 32767.0f);
            x = r; x = clampf(x, -1.0f, 1.0f); rbr[fx.rbw] = (int16_t)(x * 32767.0f);
            fx.rbw = (fx.rbw + 1u) % RBN;
        }
        b[2 * i] = ol; b[2 * i + 1] = or_;
    }
    if (glitch_left > 0.0f) { glitch_left -= (float)n; if (glitch_left <= 0.0f) { glitch_left = 0.0f; chop_rpt = 0; } }
    else if (chop_rpt == 1) { chop_rpt = 2; glitch_left = bs * 0.25f; glitch_rpt = 0; }
}

static void effects(float *b, const float *vs, const float *es, const float *kk, uint32_t n)
{
    uint32_t i;
    int pi = eng_live.pi;
    float depth = (float)eng_live.pi_vel * (1.0f / 127.0f);
    float rv = fx_val(SG_REVERB), dl = fx_val(SG_DELAY), ec = fx_val(SG_ECHO);
    float filt = fx_val(SG_FILTER), pump = fx_val(SG_PUMP), rumble = fx_val(SG_RUMBLE), drive = fx_val(SG_DRIVE);
    float comb = fx_val(SG_COMB), ph = fx_val(SG_PHASER), fla = fx_val(SG_FLANGER), crush = fx_val(SG_CRUSH);
    const float comb_d = SR / mtof((float)(eng_song.sg[SG_KEY] + 36)), comb_fb = 0.5f + fx_val(SG_COMBFB) * 0.47f;
    float size = fx_val(SG_SIZE), damp = fx_val(SG_DAMP), bs = beat_samples();
    float rvg[RVN], rvdamp, dtime, dfb;
    svc_t djs = {0.0f, 0.0f, 0.0f, 2.0f};
    int dj_on, dj_lp;
    float dj_res, dj_gain;
    int k;
    static const float DT[8] = {0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 2.0f / 3.0f, 1.0f, 1.5f, 2.0f};
    /* the wander's two dots on the space */
    rv = clampf(rv + (float)eng_live.w_off[6] * (1.0f / 64.0f) * 0.5f, 0.0f, 1.0f);
    dl = clampf(dl + (float)eng_live.w_off[7] * (1.0f / 64.0f) * 0.5f, 0.0f, 1.0f);
    /* the punch-ins that move the knobs */
    switch (pi) {
    case PI_COMB: comb = fm_maxf(comb, 0.4f + depth * 0.6f); break;
    case PI_PHASE: ph = fm_maxf(ph, 0.5f + depth * 0.5f); break;
    case PI_FLANGE: fla = fm_maxf(fla, 0.5f + depth * 0.5f); break;
    case PI_CRUSH: crush = fm_maxf(crush, 0.5f + depth * 0.5f); break;
    case PI_BITS: crush = 1.0f; break;
    case PI_THROW: dl = 1.0f; ec = 0.92f; break;
    case PI_WASH: rv = 1.0f; size = 1.0f; break;
    default: break;
    }
    if (eng_live.pi == PI_LPSW) filt = fm_minf(filt, 0.5f - (0.2f + depth * 0.3f) * fm_minf(1.0f, fx.rcount / (bs * 2.0f) + 0.3f));
    if (eng_live.pi == PI_HPSW) filt = fm_maxf(filt, 0.5f + (0.2f + depth * 0.3f) * fm_minf(1.0f, fx.rcount / (bs * 2.0f) + 0.3f));
    /* the reverb: eight lines, their feedback from SIZE (about 0.3 .. 8 s) */
    {
        float rt = 0.3f * fm_exp2f(size * 5.0f);
        if (pi == PI_WASH) rt = 20.0f;
        for (k = 0; k < RVN; k++) rvg[k] = fm_exp2f(-3.0f * 3.3219f * (float)RVL[k] / (rt * SR));
        rvdamp = 0.15f + (1.0f - damp) * 0.75f;
    }
    dtime = DT[eng_song.sg[SG_DTIME] & 7] * bs * 0.5f;   /* in half-rate samples */
    /* EDIT held + K4 (0.3.4): the same DJ filter, from the middle; left a low-pass, right a high-pass,
       with more resonance the further it goes (snaps back to off when EDIT is let go) */
    filt = clampf(filt + (float)eng_live.g_cut * (1.0f / 128.0f), 0.0f, 1.0f);
    dj_on = filt < 0.47f || filt > 0.53f;
    dj_lp = filt < 0.5f;
    {   /* the phone's pad on FILTER (0.3.5) gets the same rising resonance */
        int dj = pad_set & 1u ? (int)pad_v[0] - 64 : eng_live.g_cut;   /* the same scale as EDIT + K4 */
        dj_res = 0.35f + 0.33f * fm_minf(1.0f, (float)(dj < 0 ? -dj : dj) * (1.0f / 24.0f));
    }
    dj_gain = 1.0f - (dj_res - 0.35f) * 0.6f;   /* keep the level steady as the peak rises */
    if (dj_on) {   /* the DJ filter: left of the middle a low-pass closing to 60 Hz, right a high-pass opening to 8 kHz */
        float hz = dj_lp ? 60.0f * fm_exp2f((filt / 0.47f) * 8.2f) : 30.0f * fm_exp2f(((filt - 0.53f) / 0.47f) * 8.0f);
        svc_set(&djs, hz, dj_res);
    }
    if (dtime > (float)(DLN - 4)) dtime = (float)(DLN - 4);
    dfb = ec * 0.9f;
    /* the rumble's delay: a 16th */
    for (i = 0; i < n; i++) {
        float l = b[2 * i], r = b[2 * i + 1], vin = vs[i], ein = es[i], wl, wr, h;
        /* the reverb */
        {
            float in = vin * 0.35f, a, o[RVN], sum = 0.0f, ol, or_;
            a = rap1[fx.ap1w]; rap1[fx.ap1w] = in + a * 0.6f; in = a - in * 0.6f; fx.ap1w = (fx.ap1w + 1u) % AP1;
            a = rap2[fx.ap2w]; rap2[fx.ap2w] = in + a * 0.6f; in = a - in * 0.6f; fx.ap2w = (fx.ap2w + 1u) % AP2;
            for (k = 0; k < RVN; k++) { o[k] = RVB[k][fx.rvw[k]]; sum += o[k]; }
#ifdef ENG_LITE
            sum *= 0.5f;                 /* the same Householder matrix for four lines (2 / 4) */
#else
            sum *= 0.25f;                /* a Householder matrix: each line gets the others, less twice its own share */
#endif
            for (k = 0; k < RVN; k++) {
                float y = (sum - o[k]) * rvg[k];
                fx.rvlp[k] += (y - fx.rvlp[k]) * (1.0f - rvdamp * 0.9f);
                RVB[k][fx.rvw[k]] = fx.rvlp[k] + (k & 1 ? in : -in);
                if (++fx.rvw[k] >= RVL[k]) fx.rvw[k] = 0;
            }
#ifdef ENG_LITE
            ol = (o[0] + o[2]) * 1.414f; or_ = (o[1] + o[3]) * 1.414f;   /* half the lines: keep the level */
#else
            ol = o[0] + o[2] + o[4] + o[6]; or_ = o[1] + o[3] + o[5] + o[7];
#endif
            l += ol * rv * 0.5f; r += or_ * rv * 0.5f;
            if (pi == PI_WASH) { l *= 0.6f; r *= 0.6f; }
        }
        /* the delay: half rate, ping-pong, darker and dirtier with ECHO */
        {
            float rp = (float)fx.dlw - dtime, f, a1, a2, yl, yr;
            int32_t j = fl(rp);
            f = rp - (float)j;
            j = (j % DLN + DLN) % DLN;
            a1 = (float)dll[j]; a2 = (float)dll[(j + 1) % DLN]; yl = (a1 + (a2 - a1) * f) * (1.0f / 16384.0f);
            a1 = (float)dlr[j]; a2 = (float)dlr[(j + 1) % DLN]; yr = (a1 + (a2 - a1) * f) * (1.0f / 16384.0f);
            l += yl * dl; r += yr * dl;
            if (fx.half) {               /* every other sample written: half rate */
                float inl = (ein + fx.dhalf_l) * 0.5f;
                fx.dlp_l += (yr * dfb - fx.dlp_l) * (0.25f + (1.0f - ec) * 0.6f);
                fx.dlp_r += (yl * dfb - fx.dlp_r) * (0.25f + (1.0f - ec) * 0.6f);
                wl = sat(inl + fx.dlp_l); wr = sat(fx.dlp_r + inl * 0.3f);
                dll[fx.dlw] = (int16_t)(clampf(wl, -1.9f, 1.9f) * 16384.0f);
                dlr[fx.dlw] = (int16_t)(clampf(wr, -1.9f, 1.9f) * 16384.0f);
                fx.dlw = (fx.dlw + 1u) % DLN;
            } else fx.dhalf_l = ein;
            fx.half ^= 1;
        }
        /* the rumble: the kick through a dark 16th delay, under the next kicks */
        if (rumble > 0.0f || fx.ruout != 0.0f) {
            fx.ruacc += kk[i]; fx.ruacc_n += 1.0f;
            if (fx.ruacc_n >= 8.0f) {
                float d = bs * 0.25f / 8.0f, rp = (float)fx.ruw - d, y;
                int32_t j = fl(rp);
                j = (j % RUN + RUN) % RUN;
                y = rum[j];
                fx.rulp += (fx.ruacc * 0.125f * rumble + y * (0.55f + rumble * 0.35f) - fx.rulp) * 0.35f;
                rum[fx.ruw] = sat(fx.rulp * 1.5f);
                fx.ruw = (fx.ruw + 1u) % RUN;
                fx.ruacc = 0.0f; fx.ruacc_n = 0.0f;
                fx.ruout = y;
            }
            fx.rulp2 += (fx.ruout - fx.rulp2) * 0.02f;
            h = fx.rulp2 * rumble * 1.6f * (0.3f + 0.7f * duck[i]);
            l += h; r += h;
        }
        /* the DJ filter: low-pass to the left, high-pass to the right */
        if (dj_on) {
            float bp, x;
            x = sv_run(&djs, l, &fx.djl[0], &fx.djb[0], &bp); l = dj_lp ? x : l - x - bp * djs.k;
            x = sv_run(&djs, r, &fx.djl[1], &fx.djb[1], &bp); r = dj_lp ? x : r - x - bp * djs.k;
            l *= dj_gain; r *= dj_gain;
        }
        /* the comb: tuned to the key, ringing with COMB RING */
        if (comb > 0.0f) {
            float d = comb_d, fb = comb_fb, yl, yr;
            int32_t j = (int32_t)fx.cbw - (int32_t)d;
            j = (j % CBN + CBN) % CBN;
            yl = cbl[j]; yr = cbr[(j + 3) % CBN];
            fx.cbs[0] += (yl - fx.cbs[0]) * 0.6f; fx.cbs[1] += (yr - fx.cbs[1]) * 0.6f;
            cbl[fx.cbw] = l + fx.cbs[0] * fb; cbr[fx.cbw] = r + fx.cbs[1] * fb;
            fx.cbw = (fx.cbw + 1u) % CBN;
            l += (yl - l * 0.3f) * comb; r += (yr - r * 0.3f) * comb;
        }
        /* the phaser: six all-passes a side, swept */
        if (ph > 0.0f) {
            float sw, a, xl = l + fx.phfb[0] * 0.55f, xr = r + fx.phfb[1] * 0.55f, y;
            if ((i & 15u) == 0u) { fx.php += 16.0f * (0.05f + fx_val(SG_PHRATE) * fx_val(SG_PHRATE) * 4.0f) * ISR; fx.php -= (float)fl(fx.php); }
            sw = 0.5f + 0.5f * sn(fx.php);
            {
                float hz = 200.0f * fm_exp2f(sw * 4.5f), t = fm_tanf(FM_PI * hz * ISR);
                a = (t - 1.0f) / (t + 1.0f);
            }
            for (k = 0; k < 6; k++) { y = a * xl + fx.phs[0][k]; fx.phs[0][k] = xl - a * y; xl = y; }
            for (k = 0; k < 6; k++) { y = a * xr + fx.phs[1][k]; fx.phs[1][k] = xr - a * y; xr = y; }
            fx.phfb[0] = xl; fx.phfb[1] = xr;
            l += (xl - l * 0.5f) * ph; r += (xr - r * 0.5f) * ph;
        }
        /* the flanger */
        if (fla > 0.0f) {
            float m, d, f, yl, yr; int32_t j;
            fx.flp += (0.03f + fx_val(SG_FLRATE) * 1.5f) * ISR; fx.flp -= (float)fl(fx.flp);
            m = 0.5f + 0.5f * sn(fx.flp);
            d = 22.0f + m * 300.0f;
            j = fl((float)fx.flw - d); f = (float)fx.flw - d - (float)j;
            j = (j % FLN + FLN) % FLN;
            yl = fll[j] + (fll[(j + 1) % FLN] - fll[j]) * f;
            yr = flr[j] + (flr[(j + 1) % FLN] - flr[j]) * f;
            fll[fx.flw] = l + yl * 0.7f; flr[fx.flw] = r - yr * 0.7f;
            fx.flw = (fx.flw + 1u) % FLN;
            l += yl * fla * 0.8f; r += yr * fla * 0.8f;
        }
        /* the crush */
        if (crush > 0.0f) {
            float q = 4.0f + (1.0f - crush) * 120.0f;
            fx.crc += 1.0f;
            if (fx.crc >= 1.0f + crush * crush * 14.0f) { fx.crc = 0.0f; fx.crh[0] = l; fx.crh[1] = r; }
            l = (float)fl(fx.crh[0] * q + 0.5f) / q; r = (float)fl(fx.crh[1] * q + 0.5f) / q;
        }
        /* the punch-ins that work on the level */
        if (pi == PI_TGATE) { float g = frac(fx.rcount / (bs * 0.25f)) < 0.5f ? 1.0f : 0.05f; fx.tgate += (g - fx.tgate) * 0.02f; l *= fx.tgate; r *= fx.tgate; }
        if (pi == PI_WOBBLE || pi == PI_BAND || pi == PI_VINYL) {
            static svc_t s;
            float bp, hz, x;
            if (pi == PI_WOBBLE) { fx.wob += 2.0f / bs; fx.wob -= (float)fl(fx.wob); hz = 150.0f * fm_exp2f(3.5f + 3.0f * sn(fx.wob)); }
            else if (pi == PI_BAND) { fx.wob += 0.5f / bs; fx.wob -= (float)fl(fx.wob); hz = 300.0f * fm_exp2f(2.5f + 2.5f * sn(fx.wob)); }
            else hz = 3000.0f;
            if ((i & 15u) == 0u) svc_set(&s, hz, pi == PI_VINYL ? 0.1f : 0.7f);
            x = sv_run(&s, l, &fx.smooth_lp[0], &fx.smooth_hp[0], &bp); l = pi == PI_BAND ? bp * 1.5f : x;
            x = sv_run(&s, r, &fx.smooth_lp[1], &fx.smooth_hp[1], &bp); r = pi == PI_BAND ? bp * 1.5f : x;
            if (pi == PI_VINYL && (xs(&rng) & 4095u) == 0u) { l += 0.3f; r += 0.3f; }
        }
        if (pi == PI_RING) { fx.ring += 220.0f * fm_exp2f(depth * 2.0f) * ISR; fx.ring -= (float)fl(fx.ring); l *= sn(fx.ring); r *= sn(fx.ring); }
        /* the drive */
        if (drive > 0.0f) { float g = 1.0f + drive * drive * 10.0f; l = sat(l * g) / fm_minf(g, 2.5f); r = sat(r * g) / fm_minf(g, 2.5f); }
        b[2 * i] = l; b[2 * i + 1] = r;
    }
    (void)pump;
}

/* ================================================================ MIDI in === */
/* 0.3.5: following another PROTECTOR (the SMK-37's, by a cable into the TRS jack, or a computer): its clock, start and
 * stop as before, and its section on CC 85 (any channel; 0-3 for A-D, or 0-127 in four quarters): while playing, taken
 * at the next bar as the OCT- keys take one; while stopped, the section PLAY starts in, so both start together (the
 * SMK-37 sends it just before its start). Only while CLOCK IN is on */
#define SYNC_CC_SECT 85u
static void midi_read(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu;
        if ((st & 0xF0u) == 0xB0u && ((pkt >> 16) & 0x7Fu) == SYNC_CC_SECT) {   /* 0.3.5: a leader's section */
            uint32_t v = (pkt >> 24) & 0x7Fu;
            if (eng_live.clock_in) {
                uint8_t ns = (uint8_t)(v < 4u ? v : v >> 5);
                if (playing) eng_live.want_sect = ns;   /* playing: at the next bar */
                else { sect = ns; eng_song.sect = ns; eng_live.want_sect = 0xFF; }   /* stopped: the section PLAY starts in */
            }
            continue;
        }
        if ((st & 0xF0u) == 0xB0u) {
            uint32_t cc = (pkt >> 16) & 0x7Fu, v = (pkt >> 24) & 0x7Fu;
            if (cc >= PAD_CC0 && cc < PAD_CC0 + NPAD) { pad_v[cc - PAD_CC0] = (uint8_t)v; pad_set |= (uint16_t)(1u << (cc - PAD_CC0)); continue; }
            if (cc == PAD_CC_TOUCH) { if (v < 64u) pad_set = 0; continue; }
        }
        if ((st & 0xF0u) != 0xF0u) continue;
        if (st == 0xF8u) {
            if (ext_seen && (tick_count % 24u) == 0u) {
                uint32_t gap = blocks - ext_beat_block;
                if (gap > 2u && gap < 400u) {
                    float bb = 60.0f / ((float)gap * 256.0f * ISR);
                    ext_bpm = ext_bpm > 0.0f ? ext_bpm + (bb - ext_bpm) * 0.5f : bb;
                }
                ext_beat_block = blocks;
            }
            ext_last = blocks; ext_seen = 1; ext_ticks_pend++; tick_count++;
        } else if (st == 0xFAu) { tick_count = 0; if (eng_live.clock_in) { ext_start = 1; } }
        else if (st == 0xFBu) { if (eng_live.clock_in) ext_start = 1; }
        else if (st == 0xFCu) { if (eng_live.clock_in) ext_stop = 1; }
    }
}

/* ================================================================ cooking the parts === */

/* one part's sound from its settings: the scene morph, then its locks (stepped or slewed), then the perform macros,
 * the EDIT hold and the wander */
static void cook_part(int p, float slew_k)
{
    const uint8_t *q = eng_song.pp[p];
    pc_t *c = &pc[p];
    float v[NPP], col, shp, swp, con, pit, dec, pan, cut, m1, m2, m3, m4, verb, echo, drive, crush, lvl;
    int i, slew = eng_song.slew >> p & 1u;
    for (i = 0; i < NPP; i++) v[i] = (float)q[i];
    if (scene_x > 0.0f)
        for (i = 0; i < NSCP; i++) { int k = SCENE_PP[i]; v[k] += ((float)eng_song.scp[p][i] - v[k]) * scene_x; }
    for (i = 1; i < NPP; i++) {
        float tg;
        if (!PP_LOCKABLE(i)) continue;
        tg = lk_tgt[p][i] >= 0 ? (float)lk_tgt[p][i] : v[i];
        if (slew) { if (slew_k > 0.0f) lk_cur[p][i] += (tg - lk_cur[p][i]) * slew_k; }
        else lk_cur[p][i] = tg;
        v[i] = lk_cur[p][i];
    }
    col = v[PP_COLOR]; shp = v[PP_SHAPE]; swp = v[PP_SWEEP]; con = v[PP_CONTOUR]; pit = v[PP_PITCH]; dec = v[PP_DECAY];
    if (PART_IS_DRUM(p)) {               /* the drums: their A side to their B side */
        float m = g_morph;
        col += (v[PP_BCOLOR] - col) * m; shp += (v[PP_BSHAPE] - shp) * m;
        swp += (v[PP_BSWEEP] - swp) * m; con += (v[PP_BCONTOUR] - con) * m;
        pit += (v[PP_BPITCH] - pit) * m; dec += (v[PP_BDECAY] - dec) * m;
    }
    m1 = (v[PP_M1] - 64.0f) * (1.0f / 64.0f); m2 = (v[PP_M2] - 64.0f) * (1.0f / 64.0f);
    m3 = (v[PP_M3] - 64.0f) * (1.0f / 64.0f); m4 = (v[PP_M4] - 64.0f) * (1.0f / 64.0f);
    if (p == PT_LEAD) col += (float)eng_live.w_off[1];
    if (p == PT_BASS) shp += (float)eng_live.w_off[3];
    cut = v[PP_CUT];   /* ALL CUTOFF (EDIT + K4) is the master DJ filter now (0.3.4) */
    if (p == PT_LEAD) cut += (float)eng_live.w_off[0] * 0.6f;
    if (p == PT_BASS) cut += (float)eng_live.w_off[2] * 0.6f;
    if (eng_live.kb_on && p == eng_live.kb_part) cut += (float)eng_live.kb_press * 0.3f;   /* PLAY mode: press harder */
    /* TONE: darker to brighter (the filter, and the voice's own colour) */
    cut += m1 * (m1 > 0.0f ? 60.0f : 70.0f);
    col += m1 * 36.0f;
    /* GRIT: cleaner to dirtier (drive, then crush) */
    drive = v[PP_DRIVE]; crush = v[PP_CRUSH];
    if (m2 > 0.0f) { drive += m2 * 110.0f; crush += m2 * m2 * 70.0f; con += m2 * 20.0f; }
    else { drive *= 1.0f + m2; crush *= 1.0f + m2; cut += m2 * 20.0f; }
    crush += (float)(eng_live.g_crush > 0 ? eng_live.g_crush * 2 : 0);
    /* DECAY: shorter to longer */
    dec += m3 * 40.0f;
    /* SPACE: drier to wetter */
    verb = v[PP_VERB] + m4 * (m4 > 0.0f ? 100.0f : 60.0f);
    echo = v[PP_ECHO] + (m4 > 0.0f ? m4 * 70.0f : m4 * 60.0f);
    c->model = q[PP_MODEL] % NMODEL;
    c->color = clampf(col * (1.0f / 127.0f), 0.0f, 1.0f);
    c->shape = clampf(shp * (1.0f / 127.0f), 0.0f, 1.0f);
    c->sweep = clampf(swp * (1.0f / 127.0f), 0.0f, 1.0f);
    c->contour = clampf(con * (1.0f / 127.0f), 0.0f, 1.0f);
    c->semis = (pit - 64.0f) + 12.0f * (fm_floorf(v[PP_OCT] + 0.5f) - 2.0f) * (PART_IS_DRUM(p) ? 1.0f : 0.0f)
             + (float)eng_live.g_pitch * (12.0f / 64.0f);
    dec = clampf(dec, 0.0f, 127.0f);
    c->dec = tsec((int)dec, 0.01f, 9.5f) * (PART_IS_DRUM(p) || !MODEL_SUSTAINS(c->model) ? g_lmul : fm_minf(1.0f, g_lmul * 1.5f));
    if (c->model == M_HATS) c->dec *= 0.18f;
    c->att = v[PP_ATTACK] > 0.5f ? tsec((int)v[PP_ATTACK], 0.001f, 11.0f) : 0.0f;
    c->cut = clampf(cut, 0.0f, 127.0f);
    c->res = clampf(v[PP_RES] * (1.0f / 127.0f), 0.0f, 1.0f);
    c->env = clampf(v[PP_ENV] * (1.0f / 127.0f), 0.0f, 1.0f);
    c->filt = c->model == M_ACID ? 2 : (c->cut < 126.0f || c->env > 0.0f || c->res > 0.02f) ? 1 : 0;
    c->drive = clampf(drive * (1.0f / 127.0f), 0.0f, 1.0f);
    c->crush = clampf(crush * (1.0f / 127.0f), 0.0f, 1.0f);
    pan = clampf(v[PP_PAN] * (1.0f / 127.0f), 0.0f, 1.0f);
    lvl = clampf(v[PP_LEVEL], 0.0f, 127.0f) * (1.0f / 100.0f);
    c->gl = fm_sqrtf(1.0f - pan) * lvl;
    c->gr = fm_sqrtf(pan) * lvl;
    c->verb = clampf(verb * (1.0f / 127.0f), 0.0f, 1.0f);
    c->echo = clampf(echo * (1.0f / 127.0f), 0.0f, 1.0f);
    c->glide = v[PP_GLIDE] > 0.5f ? tsec((int)v[PP_GLIDE], 0.005f, 8.0f) : 0.0f;
    c->gate = fm_minf(1.0f, g_lmul * 1.3f + 0.05f) * fm_exp2f(m3 * 1.5f);
}

static void cook(float step_samples)
{
    int p, i;
    float length = clampf(((float)eng_song.sg[SG_LENGTH] + (float)eng_live.w_off[5]) * (1.0f / 127.0f), 0.0f, 1.0f);
    float k = step_samples > 1.0f ? 1.0f - fm_expf(-3.0f * (float)(NCHK * CH) / step_samples) : 1.0f;
    scene_x = pad_sg(12, SG_SCENE) * (1.0f / 127.0f);
    g_morph = clampf((pad_sg(13, SG_MORPH) + (float)eng_live.w_off[4]) * (1.0f / 127.0f), 0.0f, 1.0f);
    g_lmul = fm_exp2f((length - 1.0f) * 5.0f) * fm_exp2f((float)eng_live.g_dec * (1.0f / 64.0f) * 3.0f);
    for (i = 0; i < NSG; i++) eff_sg[i] = (float)eng_song.sg[i];
    if (scene_x > 0.0f)
        for (i = 0; i < NSCG; i++) { int j = SCENE_SG[i]; eff_sg[j] += ((float)eng_song.scg[i] - eff_sg[j]) * scene_x; }
    if (pad_set) for (i = 0; i < NPAD; i++) if (pad_set >> i & 1u) eff_sg[PAD_SG[i]] = (float)pad_v[i];   /* the pad on top */
    for (p = 0; p < NPART; p++) cook_part(p, k);
}

/* ================================================================ rendering the parts === */
static float bufd[2][2 * 256];           /* each core's dry mix, then its sends */
static float bufv[2][256], bufe[2][256];
static float bufk[256];                  /* the kick alone, for the rumble */
static uint32_t job_n;
static float mgain[NPART];               /* the mutes, faded */
static float lvl[NPART];

static void apply_events(int p, int chunk)
{
    int k;
    for (k = 0; k < nev[p]; k++) {
        const ev_t *e = &evq[p][k];
        if (e->chunk != chunk) continue;
        if (p == PT_PAD) {               /* the pad: the chord, a voice a note */
            int root = eng_song.chord[chord_i % NCHORD], kind = root >> CH_KIND_SH & 3, deg = (root & CH_DEG) + e->n, nn, j;
            static const int8_t TONES[4][4] = {{0, 2, 4, 7}, {0, 2, 4, 6}, {0, 3, 4, 7}, {0, 4, 7, 11}};
            int base = 48 + 12 * (eng_song.pp[PT_PAD][PP_OCT] - 2);
            nn = pad_lim < NPADV ? pad_lim : NPADV;
            for (j = 0; j < NPADV; j++) {
                voice_t *v = &vc[V_PAD + j];
                if (j < nn) {
                    int note = base + eng_scale_note(eng_song.sg[SG_KEY], eng_song.sg[SG_SCALE], deg + TONES[kind][j])
                               + (eng_live.pi == PI_OCTUP ? 12 : eng_live.pi == PI_OCTDN ? -12 : 0);
                    voice_on(v, &pc[p], note, e->vel, e->flags, e->gate);
                } else if (v->on) voice_off(v);
            }
        } else {
            voice_t *v = &vc[p == PT_FX ? V_FX : p];
            voice_on(v, &pc[p], e->note, e->vel, e->flags, e->gate);
        }
    }
}

static const float PART_TRIM[NPART] = {1.0f, 0.9f, 0.7f, 0.8f, 0.7f, 0.8f, 0.32f, 0.45f};   /* the mix as it starts */
static void render_part(int p, int core, uint32_t n)
{
    float o[256], sd[256];
    float *d = bufd[core], *vs = bufv[core], *es = bufe[core];
    const pc_t *c = &pc[p];
    uint32_t i, ck;
    int nv = p == PT_PAD ? NPADV : 1, j, any = 0;
    float target = (eng_live.mutes >> p & 1u) ? 0.0f : 1.0f, mg = mgain[p], pk = 0.0f;
    memset(o, 0, n * sizeof(float));
    memset(sd, 0, n * sizeof(float));
    for (ck = 0; ck < n / CH; ck++) {
        apply_events(p, (int)ck);
        for (j = 0; j < nv; j++) {
            voice_t *v = &vc[p == PT_PAD ? V_PAD + j : p == PT_FX ? V_FX : p];
            if (v->on) { voice_chunk(v, c, o + ck * CH, sd + ck * CH, (int)CH); any = 1; }
        }
    }
    if (!any && mg == target && pk == 0.0f) { lvl[p] = 0.0f; return; }
    for (i = 0; i < n; i++) {
        float x = o[i], s = sd[i], dk = p == PT_KICK ? 1.0f : duck[i], g;
        mg += (target - mg) * 0.004f;
        g = mg * dk * PART_TRIM[p];
        x *= g; s *= g;
        d[2 * i] += (x + s) * c->gl * 1.4142f;
        d[2 * i + 1] += (x - s) * c->gr * 1.4142f;
        vs[i] += x * c->verb;
        es[i] += x * c->echo;
        if (p == PT_KICK) bufk[i] = x;
        if (fm_fabsf(x) > pk) pk = fm_fabsf(x);
    }
    mgain[p] = mg;
    lvl[p] = pk;
}

static void parts_job(uint32_t core)
{
    uint32_t n = job_n;
    memset(bufd[core & 1], 0, 2 * n * sizeof(float));
    memset(bufv[core & 1], 0, n * sizeof(float));
    memset(bufe[core & 1], 0, n * sizeof(float));
    if (core & 1u) {                     /* the second core: the lead and the pad */
        render_part(PT_LEAD, 1, n);
        render_part(PT_PAD, 1, n);
    } else {
        int p;
        memset(bufk, 0, n * sizeof(float));
        for (p = 0; p < NPART; p++)
            if (p != PT_LEAD && p != PT_PAD) render_part(p, 0, n);
    }
}

/* ================================================================ the block === */
static int two_cores;
static float gain_now, out_pk[2], pump_now, dcx[2];
static uint32_t glitch_t;

void eng_init(void)
{
    int p;
    memset(&eng_live, 0, sizeof eng_live);
    eng_live.want_sect = 0xFF;
    eng_live.clock_in = 1;
    eng_live.voices_max = ENG_VOICES_START;
    for (p = 0; p < NPART; p++) { last_note[p] = -1; mgain[p] = 1.0f; }
    for (p = 0; p < NVO; p++) vc[p].seed = 0x2545f491u ^ (uint32_t)p * 0x9e3779b9u;
    if (plat_cpu2_set(1) == 0) two_cores = 1;
}

void eng_load(const song_t *s)
{
    uint32_t f = plat_lock();
    memcpy(&eng_song, s, sizeof eng_song);
    sect = eng_song.sect & 3;
    eng_live.want_sect = 0xFF;
    seq_reset();
    plat_unlock(f);
}

void eng_audition(int part, int vel) { aud_vel = (uint8_t)vel; aud_part = (uint8_t)part; }

/* PLAY mode: the keys' notes, from the main loop to the render (one writer each side) */
#define KQ 32
static struct { int8_t note; uint8_t vel; } kq[KQ];
static volatile uint32_t kq_w, kq_r;
static int8_t kb_held[8];               /* BASS and LEAD (one voice): the keys held, the newest last */
static int kb_n, kb_was = -1;
void eng_key(int note, int vel)
{
    uint32_t w = kq_w;
    if (w - kq_r >= KQ) return;
    kq[w % KQ].note = (int8_t)note; kq[w % KQ].vel = (uint8_t)vel;
    kq_w = w + 1u;
}
static void kb_mono_play(int p, int note, int vel)
{
    /* slide set: a new key while one is held glides there without a new start (a sustaining sound), as a mono
     * synth's fingered legato */
    voice_on(&vc[p], &pc[p], note, vel, (vel >= 110 ? 3 : 2) | SF_SLIDE, 0x7FFFFFFFu);
    hits[p]++; hitvel[p] = (uint8_t)vel; last_note[p] = (int8_t)note;
}
static void kb_block(void)
{
    int p = eng_live.kb_on && (eng_live.kb_part == PT_BASS || eng_live.kb_part == PT_LEAD || eng_live.kb_part == PT_PAD)
            ? eng_live.kb_part : -1, j;
    if (p != kb_was) {                   /* PLAY mode left, or another part: what was held lets go */
        if (kb_was == PT_PAD) { for (j = 0; j < NPADV; j++) voice_off(&vc[V_PAD + j]); }
        else if (kb_was >= 0) voice_off(&vc[kb_was]);
        kb_n = 0;
        kb_was = p;
    }
    while (kq_r != kq_w) {
        int note = kq[kq_r % KQ].note, vel = kq[kq_r % KQ].vel;
        kq_r++;
        if (p < 0) continue;
        if (p == PT_PAD) {               /* the pad: a voice a key, the oldest given up when all are busy */
            if (vel) {
                int lim = pad_lim < NPADV ? pad_lim : NPADV, best = 0;
                uint32_t age = 0;
                for (j = 0; j < lim; j++) {
                    voice_t *v = &vc[V_PAD + j];
                    if (!v->gate) { best = j; break; }
                    if (v->t >= age) { age = v->t; best = j; }
                }
                voice_on(&vc[V_PAD + best], &pc[p], note, vel, vel >= 110 ? 3 : 2, 0x7FFFFFFFu);
                hits[p]++; hitvel[p] = (uint8_t)vel; last_note[p] = (int8_t)note;
            } else {
                for (j = 0; j < NPADV; j++) if (vc[V_PAD + j].gate && vc[V_PAD + j].note == note) voice_off(&vc[V_PAD + j]);
            }
            continue;
        }
        for (j = 0; j < kb_n; j++) if (kb_held[j] == note) { kb_n--; for (; j < kb_n; j++) kb_held[j] = kb_held[j + 1]; break; }
        if (vel) {                        /* the newest key sounds */
            if (kb_n == 8) { for (j = 0; j < 7; j++) kb_held[j] = kb_held[j + 1]; kb_n = 7; }
            kb_held[kb_n++] = (int8_t)note;
            kb_mono_play(p, note, vel);
        } else if (kb_n) {               /* let go: back to the key still held, if any */
            if (vc[p].note == note) kb_mono_play(p, kb_held[kb_n - 1], (int)(vc[p].vel * 127.0f + 0.5f));
        } else if (vc[p].note == note) voice_off(&vc[p]);
    }
}

void eng_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
    float gain = (float)master_q12 * (1.0f / 4096.0f) * 8300000.0f * (float)eng_song.sg[SG_MASTER] * (1.0f / 100.0f);
    float *b0 = bufd[0], *b1 = bufd[1], bs;
    int on2;
    if (n > 256u) n = 256u;
    n &= ~(CH - 1u);
    if (!n) return;
    midi_read();
    cook(60.0f / ((float)eng_song.sg[SG_BPM] * 4.0f) * SR);
    pad_lim = eng_live.voices_max < 1 ? 1 : eng_live.voices_max > NPADV ? NPADV : eng_live.voices_max;
    seq_block(n);
    kb_block();
#ifdef ENG_AFTER_SEQ
    ENG_AFTER_SEQ(n);                    /* a host hook (the SMK-37's game), right after the steps are sent */
#endif
    if (aud_part < NPART) {              /* a part played once, from the screen */
        int p = aud_part;
        aud_part = 0xFF;
        emit(p, 0, PART_IS_DRUM(p) ? DRUM_BASE[eng_song.pp[p][PP_MODEL]] : step_note(p, 0), aud_vel, 2, (uint32_t)(SR * 0.4f), 0);
        hits[p]++; hitvel[p] = aud_vel;
    }
    /* the pump: down at each kick, back up over an 8th */
    bs = beat_samples();
    {
        float pump = fx_val(SG_PUMP), rel = fm_expf(-1.0f / (bs * 0.22f)), ck;
        uint32_t c;
        if (eng_live.pi == PI_TGATE) pump = fm_maxf(pump, 0.0f);
        for (c = 0; c < n / CH; c++) {
            if (kick_at[c] || (pump > 0.0f && !(eng_song.pp[PT_KICK][PP_LEVEL]) && 0)) pump_e = 1.0f;
            for (i = c * CH; i < (c + 1u) * CH; i++) {
                ck = pump_e * pump_e;
                duck[i] = 1.0f - pump * 0.92f * ck;
                pump_e *= rel;
            }
        }
        pump_now = 1.0f - duck[0];
    }
    /* GLITCH: now and then a short repeat on the 16th */
    if (playing && pad_sg(4, SG_GLITCH) > 0.0f && !eng_live.pi && glitch_left <= 0.0f) {
        glitch_t += n;
        if ((float)glitch_t >= bs * 0.25f) {
            glitch_t = 0;
            if (h01(xs(&rng)) < pad_sg(4, SG_GLITCH) * (1.0f / 127.0f) * 0.35f) { chop_rpt = 1; glitch_rpt = (uint8_t)(xs(&rng) & 1u); }
        }
    }
    job_n = n;
    on2 = two_cores && plat_cpu2_on() && plat_cpu2_run(parts_job, 1u);
    parts_job(0u);
    if (!on2) parts_job(1u);
    else if (plat_cpu2_wait() != 0) parts_job(1u);
    for (i = 0; i < n; i++) {
        b0[2 * i] += b1[2 * i]; b0[2 * i + 1] += b1[2 * i + 1];
        bufv[0][i] += bufv[1][i]; bufe[0][i] += bufe[1][i];
    }
    effects(b0, bufv[0], bufe[0], bufk, n);
    punch_buf(b0, n);
    for (i = 0; i < n; i++) {
        float l = b0[2 * i] * 0.8f, r = b0[2 * i + 1] * 0.8f;
        dcx[0] += (l - dcx[0]) * 0.0007f; dcx[1] += (r - dcx[1]) * 0.0007f;   /* no DC: a 5 Hz high-pass */
        l -= dcx[0]; r -= dcx[1];
        l = sat(l * 1.2f); r = sat(r * 1.2f);      /* the last soft limit */
        gain_now += (gain - gain_now) * 0.004f;
        lr[2 * i] = (int32_t)(l * gain_now);
        lr[2 * i + 1] = (int32_t)(r * gain_now);
        if (fm_fabsf(l) > out_pk[0]) out_pk[0] = fm_fabsf(l);
        if (fm_fabsf(r) > out_pk[1]) out_pk[1] = fm_fabsf(r);
    }
    blocks++;
}

void eng_panic(void)
{
    int i;
    for (i = 0; i < NVO; i++) { vc[i].on = 0; vc[i].gate = 0; vc[i].amp = 0.0f; }
    eng_live.play = 0;
}

void eng_shed(void)
{
    if (pad_lim > 2) eng_live.voices_max = (uint8_t)(pad_lim - 1);
}

int eng_voices(void)
{
    int i, c = 0;
    for (i = 0; i < NVO; i++) c += vc[i].on;
    return c;
}
/* the tempo heard: TEMPO times SPEED (speedcore plays at double SPEED: 260 to 300) */
float eng_bpm(void) { return bpm_now * (eng_song.sg[SG_SPEED] == 0 ? 0.5f : eng_song.sg[SG_SPEED] == 2 ? 2.0f : 1.0f); }
uint32_t eng_pad(void) { return pad_set; }   /* 0.3.5: what the phone's pad holds (bits, as PAD_SG) */
int eng_ext_clock(void) { return eng_live.clock_in && ext_seen && (blocks - ext_last) * 256u < 22050u; }

void eng_watch(eng_watch_t *w)
{
    int p;
    uint32_t f = plat_lock();
    for (p = 0; p < NPART; p++) {
        w->hits[p] = hits[p];
        w->vel[p] = hitvel[p];
        w->pos[p] = playing ? trk[p].pos[0] : -1;
        w->played[p] = playing ? played[p] : -1;
        w->note[p] = last_note[p];
        w->env[p] = lvl[p];
    }
    w->bar = bar_n;
    w->beat = q16 - 16.0f * (float)fl(q16 / 16.0f);
    w->beat *= 0.25f;
    w->sect = sect;
    w->chord_i = chord_i;
    w->chord = eng_song.chord[chord_i % NCHORD];
    w->pi = eng_live.pi;
    w->song_bar = song_bar;
    w->out[0] = out_pk[0]; w->out[1] = out_pk[1];
    out_pk[0] = out_pk[1] = 0.0f;
    w->pump = pump_now;
    memcpy(w->chop_fx, chop_fx, sizeof chop_fx);
    plat_unlock(f);
}
