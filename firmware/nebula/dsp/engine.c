/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * NEBULA's and PRISM's engine (compiled apart at -O2: fm1.toml o2). Float throughout (the chip has a single-precision
 * FPU; no doubles, no libc). The voices split over the two cores: even voices on the first, odd on the second.
 * The oscillators are band-limited with polyBLEP one sample late, so hard sync and FM stay clean. */
#include "plat.h"
#include "fastmath.h"
#include "engine.h"

#define SR 44100.0f
#define ISR (1.0f / 44100.0f)
#define CH 16u                         /* the control rate: envelopes, LFOs and modulation every 16 samples */
#define NV NVOICE
#if FLAV_PRISM
#define NO 3
#else
#define NO 2
#endif

#define PX_DEF(id, name, lo, hi, def, kind) def,
const int16_t eng_pdef[NPARAM] = {PARAMS(PX_DEF)};
int16_t eng_p[NPARAM];
uint8_t eng_seq[16];
static int16_t P[NPARAM];              /* the render's copy, a block at a time */

static inline float pf(int id) { return (float)P[id] * 0.01f; }   /* a percent as 0..1 (or -1..1) */
static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline int32_t fl(float x) { int32_t i = (int32_t)x; return (float)i > x ? i - 1 : i; }

static uint32_t hash32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}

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

/* ============================================================ the waveforms === */
/* a waveform's shape, set once a chunk: its value at a phase, and where it jumps */
typedef struct {
    int seg;                           /* NEBULA: the morph's segment; PRISM: the wave */
    float a, b, pw, dc;                /* the morph's weights (or PRISM's shape), the pulse width, a DC offset */
} wav_t;

typedef struct { float pre, post; } blp_t;
static inline void jump(blp_t *c, float J, float d)   /* a jump of J, d samples ago (0..1) */
{
    float e;
    d = d < 0.0f ? 0.0f : d > 1.0f ? 1.0f : d;
    e = 1.0f - d;
    c->pre += J * d * d * 0.5f;
    c->post -= J * e * e * 0.5f;
}

#if !FLAV_PRISM
/* NEBULA: one SHAPE knob sweeps sine, triangle, saw, pulse */
enum { SEG_SINTRI, SEG_TRISAW, SEG_SAWSQ };
static void wav_set(wav_t *w, float shape, float pw)
{
    float x = clampf(shape, 0.0f, 1.0f) * 3.0f;
    int s = (int)x;
    if (s > 2) s = 2;
    x -= (float)s;
    w->seg = s; w->a = 1.0f - x; w->b = x;
    w->pw = clampf(pw, 0.03f, 0.97f);
    w->dc = 0.0f;
}
static inline float wval(const wav_t *w, float p)
{
    float t = 4.0f * fm_fabsf(p - 0.5f) - 1.0f;   /* the triangle starts at the top, like the sine's quarter */
    switch (w->seg) {
    case SEG_SINTRI: return w->a * fm_sin_turns(p < 0.75f ? p + 0.25f : p - 0.75f) + w->b * t;
    case SEG_TRISAW: return w->a * t + w->b * (2.0f * p - 1.0f);
    default: return w->a * (2.0f * p - 1.0f) + w->b * (p < w->pw ? 1.0f : -1.0f);
    }
}
/* the jumps between phase a and b (b < 2), the stretch ending `tail` samples before the sample's end */
static inline void wedges(const wav_t *w, float a, float b, float inc, float tail, blp_t *c)
{
    float ws, wq, ri;
    if (w->seg == SEG_SINTRI) return;
    ws = w->seg == SEG_TRISAW ? w->b : w->a;
    wq = w->seg == SEG_SAWSQ ? w->b : 0.0f;
    ri = 1.0f / inc;
    if (b >= 1.0f) jump(c, 2.0f * wq - 2.0f * ws, tail + (b - 1.0f) * ri);
    if (wq > 0.0f) {
        float e = w->pw;
        if (a < e && e <= b) jump(c, -2.0f * wq, tail + (b - e) * ri);
        e += 1.0f;
        if (a < e && e <= b) jump(c, -2.0f * wq, tail + (b - e) * ri);
    }
}
#else
/* PRISM: four waves, each with a SHAPE */
enum { WV_SAW, WV_PULSE, WV_TRI, WV_SINE };
static void wav_set(wav_t *w, int wave, float shape)
{
    float s = clampf(shape, 0.0f, 1.0f);
    w->seg = wave; w->a = s; w->b = 1.0f / (1.0f + 0.5f * s); w->dc = 0.0f;
    switch (wave) {
    case WV_PULSE: w->pw = 0.5f - 0.45f * s; w->dc = 2.0f * w->pw - 1.0f; break;
    case WV_TRI: w->pw = 0.5f + 0.45f * s; break;
    case WV_SINE: w->pw = 1.0f + 3.0f * s; break;
    default: w->pw = 0.5f;
    }
}
static inline float wval(const wav_t *w, float p)
{
    switch (w->seg) {
    case WV_SAW: {                     /* a saw less a half-cycle-late saw: the SHAPE hollows it toward a square */
        float h = p + 0.5f;
        if (h >= 1.0f) h -= 1.0f;
        return (2.0f * p - 1.0f - w->a * (2.0f * h - 1.0f)) * w->b;
    }
    case WV_PULSE: return (p < w->pw ? 1.0f : -1.0f) - w->dc;
    case WV_TRI: return p < w->pw ? -1.0f + 2.0f * p / w->pw : 1.0f - 2.0f * (p - w->pw) / (1.0f - w->pw);
    default: {
        float s = fm_sin_turns(p);
        return w->pw > 1.001f ? fold(s * w->pw) : s;
    }
    }
}
static inline void wedges(const wav_t *w, float a, float b, float inc, float tail, blp_t *c)
{
    float ri = 1.0f / inc, e;
    switch (w->seg) {
    case WV_SAW:
        if (b >= 1.0f) jump(c, -2.0f * w->b, tail + (b - 1.0f) * ri);
        if (w->a > 0.0f) {
            e = 0.5f;
            if (a < e && e <= b) jump(c, 2.0f * w->a * w->b, tail + (b - e) * ri);
            e = 1.5f;
            if (a < e && e <= b) jump(c, 2.0f * w->a * w->b, tail + (b - e) * ri);
        }
        break;
    case WV_PULSE:
        if (b >= 1.0f) jump(c, 2.0f, tail + (b - 1.0f) * ri);
        e = w->pw;
        if (a < e && e <= b) jump(c, -2.0f, tail + (b - e) * ri);
        e += 1.0f;
        if (a < e && e <= b) jump(c, -2.0f, tail + (b - e) * ri);
        break;
    }
}
#endif

typedef struct { float ph, z; } osc_t;

/* one sample: the oscillator moves inc and gives its band-limited value, one sample late */
static inline float osc_tick(osc_t *o, const wav_t *w, float inc)
{
    float a = o->ph, b = a + inc, out;
    blp_t c = {0.0f, 0.0f};
    wedges(w, a, b, inc, 0.0f, &c);
    if (b >= 1.0f) b -= 1.0f;
    o->ph = b;
    out = o->z + c.pre;
    o->z = wval(w, b) + c.post;
    return out;
}
/* the same, with its master's cycle restarting d samples ago: hard sync restarts it; soft only past half way */
static inline float osc_tick_sync(osc_t *o, const wav_t *w, float inc, float d, int soft)
{
    float a = o->ph, mid = a + inc * (1.0f - d), nb, out;
    blp_t c = {0.0f, 0.0f};
    wedges(w, a, mid, inc, d, &c);
    if (mid >= 1.0f) mid -= 1.0f;
    if (!soft || mid > 0.5f) {
        jump(&c, wval(w, 0.0f) - wval(w, mid), d);
        nb = inc * d;
        wedges(w, 0.0f, nb, inc, 0.0f, &c);
    } else {
        nb = mid + inc * d;
        wedges(w, mid, nb, inc, 0.0f, &c);
        if (nb >= 1.0f) nb -= 1.0f;
    }
    o->ph = nb;
    out = o->z + c.pre;
    o->z = wval(w, nb) + c.post;
    return out;
}

/* ============================================================== the filters === */
typedef struct { float a1, a2, a3, k; } svfc_t;
static inline void svf_set(svfc_t *c, float g, float k)
{
    c->k = k;
    c->a1 = 1.0f / (1.0f + g * (g + k));
    c->a2 = g * c->a1;
    c->a3 = g * c->a2;
}
static inline void svf(float *s, float x, const svfc_t *c, float *lp, float *bp, float *hp)
{
    float v3 = x - s[1], v1 = c->a1 * s[0] + c->a2 * v3, v2 = s[1] + c->a2 * s[0] + c->a3 * v3;
    s[0] = 2.0f * v1 - s[0];
    s[1] = 2.0f * v2 - s[1];
    *lp = v2; *bp = v1; *hp = x - c->k * v1 - v2;
}

/* a filter, one of these kinds */
enum { FK_NONE, FK_SVF, FK_SVF2, FK_LADDER, FK_ONEPOLE, FK_COMB, FK_VOWEL, FK_PHASER, FK_LOFI };
#define COMBN 1024
typedef struct {
    float s[12];                       /* the states */
    float hold;
    float *buf;                        /* a comb's line (PRISM) */
    uint32_t w;
} fst_t;
typedef struct {
    int kind, tap, diode, prefold;
    float g, k, res, drive;            /* drive 0..1 */
    float w1[4], w2[4];                /* the SVF's outputs mixed: input, low, band, high (the second stage's too) */
    svfc_t c1, c2, cv[3];
    float vg[3];
    float fm;                          /* audio-rate cutoff modulation, 0..1 */
} fc_t;

static inline void wset(float *w, float x, float l, float b, float h) { w[0] = x; w[1] = l; w[2] = b; w[3] = h; }

static float cut_hz(float cut)         /* the cutoff 0..127 in Hz: 20 Hz .. 20 kHz */
{
    float fc = 20.0f * fm_exp2f(cut * (1.0f / 12.7f));
    return fc > 0.45f * SR ? 0.45f * SR : fc < 15.0f ? 15.0f : fc;
}
static inline float g_of(float fc) { return fm_tanf(FM_PI * fc * ISR); }

/* run a filter over n samples; fmsrc (or 0) moves its cutoff at audio rate */
static void filt_run(fst_t *f, const fc_t *c, float *X, int n, const float *fmsrc)
{
    int i;
    float dg = 1.0f + 15.0f * c->drive * c->drive, comp = 1.0f / (1.0f + 1.5f * c->drive);
    int drv = c->drive > 0.0f && c->kind != FK_LADDER;
    if (drv)
        for (i = 0; i < n; i++)
            X[i] = sat(X[i] * dg) * comp;
    if (c->prefold) {                  /* FOLD LP: the resonance knob folds the wave first */
        float fg = 1.0f + 6.0f * c->res;
        for (i = 0; i < n; i++)
            X[i] = fold(X[i] * fg) * (0.8f + 0.2f / fg);
    }
    switch (c->kind) {
    case FK_SVF:
        if (fmsrc && c->fm > 0.0f) {
            float g0 = c->g, fmk = c->fm * 3.0f;
            for (i = 0; i < n; i++) {
                float lp, bp, hp, g = g0 * (1.0f + fmk * fmsrc[i]);
                svfc_t cc;
                g = g < g0 * 0.03f ? g0 * 0.03f : g > 3.0f ? 3.0f : g;
                svf_set(&cc, g, c->k);
                svf(f->s, X[i], &cc, &lp, &bp, &hp);
                X[i] = c->w1[0] * X[i] + c->w1[1] * lp + c->w1[2] * bp + c->w1[3] * hp;
            }
        } else {
            for (i = 0; i < n; i++) {
                float lp, bp, hp;
                svf(f->s, X[i], &c->c1, &lp, &bp, &hp);
                X[i] = c->w1[0] * X[i] + c->w1[1] * lp + c->w1[2] * bp + c->w1[3] * hp;
            }
        }
        break;
    case FK_SVF2:
        for (i = 0; i < n; i++) {
            float lp, bp, hp, x = X[i], y;
            svf(f->s, x, &c->c1, &lp, &bp, &hp);
            y = c->w1[0] * x + c->w1[1] * lp + c->w1[2] * bp + c->w1[3] * hp;
            svf(f->s + 2, y, &c->c2, &lp, &bp, &hp);
            X[i] = c->w2[0] * y + c->w2[1] * lp + c->w2[2] * bp + c->w2[3] * hp;
        }
        break;
    case FK_LADDER: {                  /* the 4-pole ladder, zero-delay feedback, one soft clip at its input */
        float k = c->k, comp2 = 1.0f + 0.45f * k, dr = 1.0f + 3.0f * c->drive * c->drive;
        float g0 = c->g, G = g0 / (1.0f + g0), B = 1.0f / (1.0f + g0), G2 = G * G, G4 = G2 * G2;
        float inv = 1.0f / (1.0f + k * G4), *s = f->s;
        int fmon = fmsrc && c->fm > 0.0f, tap = c->tap;
        float fmk = c->fm * 3.0f, outg = c->diode ? 1.35f : 1.0f;
        for (i = 0; i < n; i++) {
            float x = X[i] * comp2 * dr, S, y4, u, v, y1, y2, y3, y;
            if (fmon) {
                float g = g0 * (1.0f + fmk * fmsrc[i]);
                g = g < g0 * 0.03f ? g0 * 0.03f : g > 3.0f ? 3.0f : g;
                G = g / (1.0f + g); B = 1.0f - G; G2 = G * G; G4 = G2 * G2;
                inv = 1.0f / (1.0f + k * G4);
            }
            S = B * (G2 * G * s[0] + G2 * s[1] + G * s[2] + s[3]);
            y4 = (G4 * x + S) * inv;
            if (c->diode) u = sat(x - k * (y4 - 0.3f * s[0]) + 0.08f * k * y4 * y4);
            else u = sat(x - k * y4);
            v = (u - s[0]) * G; y1 = v + s[0]; s[0] = y1 + v;
            v = (y1 - s[1]) * G; y2 = v + s[1]; s[1] = y2 + v;
            v = (y2 - s[2]) * G; y3 = v + s[2]; s[2] = y3 + v;
            v = (y3 - s[3]) * G; y4 = v + s[3]; s[3] = y4 + v;
            y = tap == 1 ? y1 : tap == 2 ? y2 : tap == 3 ? y3 : y4;
            X[i] = y * outg / dr;
        }
        f->s[0] = fm_flush(f->s[0]); f->s[1] = fm_flush(f->s[1]);
        f->s[2] = fm_flush(f->s[2]); f->s[3] = fm_flush(f->s[3]);
        break;
    }
    case FK_ONEPOLE: {                 /* 6 dB: the low (w1[1]) or the high (w1[3]) */
        float G = c->g / (1.0f + c->g);
        for (i = 0; i < n; i++) {
            float v = (X[i] - f->s[0]) * G, y = v + f->s[0];
            f->s[0] = y + v;
            X[i] = c->w1[1] > 0.0f ? y : X[i] - y;
        }
        break;
    }
    case FK_COMB: {                    /* a comb tuned to the cutoff: + peaks on the harmonics, - in between */
        float d = SR / (c->g), fb = c->res * 0.96f * (c->tap ? -1.0f : 1.0f), damp = 0.3f + 0.6f * (1.0f - c->drive);
        uint32_t w = f->w;
        int di;
        float fr;
        if (!f->buf) break;
        if (d > (float)(COMBN - 2)) d = (float)(COMBN - 2);
        if (d < 2.0f) d = 2.0f;
        di = (int)d; fr = d - (float)di;
        for (i = 0; i < n; i++) {
            float y = f->buf[(w - (uint32_t)di) & (COMBN - 1)] * (1.0f - fr) + f->buf[(w - (uint32_t)di - 1u) & (COMBN - 1)] * fr;
            f->s[0] += (y - f->s[0]) * damp;
            f->buf[w] = fm_flush(X[i] + fb * f->s[0]);
            X[i] = (X[i] + f->s[0] * (c->tap ? -1.0f : 1.0f)) * 0.6f;
            w = (w + 1u) & (COMBN - 1);
        }
        f->w = w;
        break;
    }
    case FK_VOWEL:                     /* three formants, the cutoff sweeping A E I O U */
        for (i = 0; i < n; i++) {
            float lp, bp, hp, y = 0.0f;
            svf(f->s, X[i], &c->cv[0], &lp, &bp, &hp); y += bp * c->vg[0];
            svf(f->s + 2, X[i], &c->cv[1], &lp, &bp, &hp); y += bp * c->vg[1];
            svf(f->s + 4, X[i], &c->cv[2], &lp, &bp, &hp); y += bp * c->vg[2];
            X[i] = y;
        }
        break;
    case FK_PHASER: {                  /* four all-passes at the cutoff, the resonance feeding back */
        float G = c->g / (1.0f + c->g), fb = c->res * 0.85f, *s = f->s;
        for (i = 0; i < n; i++) {
            float x = X[i] + fb * f->hold, y = x, v, lp;
            int j;
            for (j = 0; j < 4; j++) {
                v = (y - s[j]) * G; lp = v + s[j]; s[j] = lp + v;
                y = 2.0f * lp - y;
            }
            f->hold = fm_flush(y);
            X[i] = 0.5f * (X[i] + y);
        }
        break;
    }
    case FK_LOFI: {                    /* the sample rate down to the cutoff, the resonance taking bits away */
        float step = 2.0f * c->g * (1.0f / FM_PI), q = fm_exp2f(1.0f + (1.0f - c->res) * 11.0f), iq = 1.0f / q;
        if (step > 1.0f) step = 1.0f;
        for (i = 0; i < n; i++) {
            f->s[0] += step;
            if (f->s[0] >= 1.0f) { f->s[0] -= 1.0f; f->hold = (float)fl(X[i] * q + 0.5f) * iq; }
            X[i] = f->hold;
        }
        break;
    }
    }
    if (drv && c->kind != FK_NONE) {
        f->s[0] = fm_flush(f->s[0]); f->s[1] = fm_flush(f->s[1]);
    }
}

/* the filter's settings for a cutoff (0..127), a resonance (0..1) and a type */
#if !FLAV_PRISM
static void fc_two_pole(fc_t *c, int type, float cut, float res, float drive)
{
    float k;
    c->g = g_of(cut_hz(cut)); c->res = res; c->drive = drive; c->prefold = 0; c->diode = 0; c->tap = 0;
    k = 2.0f - 1.97f * res;
    c->k = k;
    c->kind = FK_SVF;
    switch (type) {
    case FT_LP: wset(c->w1, 0, 1, 0, 0); break;
    case FT_HP: wset(c->w1, 0, 0, 0, 1); break;
    case FT_BP: wset(c->w1, 0, 0, k, 0); break;
    case FT_NOTCH: wset(c->w1, 1, 0, -k, 0); break;
    case FT_LPBP: wset(c->w1, 0, 1, k, 0); break;
    case FT_HPBP: wset(c->w1, 0, 0, k, 1); break;
    case FT_PEAK: wset(c->w1, 0, 1, 0, -1); break;
    case FT_ALL: wset(c->w1, 1, 0, -2.0f * k, 0); break;
    default: c->kind = FK_NONE; break;
    }
    svf_set(&c->c1, c->g, k);
}
static void fc_ladder(fc_t *c, int poles, float cut, float res, float drive)
{
    c->kind = FK_LADDER; c->tap = poles; c->diode = 0; c->prefold = 0;
    c->g = g_of(cut_hz(cut)); c->res = res; c->drive = drive;
    c->k = 4.15f * res * (poles >= 4 ? 1.0f : poles == 3 ? 1.12f : 1.25f);
}
#else
static void fc_prism(fc_t *c, int type, float cut, float res, float drive)
{
    float fc = cut_hz(cut), k = 2.0f - 1.97f * res;
    c->g = g_of(fc); c->res = res; c->drive = drive; c->k = k;
    c->tap = 4; c->diode = 0; c->prefold = 0;
    switch (type) {
    case FT_LP6: c->kind = FK_ONEPOLE; wset(c->w1, 0, 1, 0, 0); return;
    case FT_HP6: c->kind = FK_ONEPOLE; wset(c->w1, 0, 0, 0, 1); return;
    case FT_LP12: c->kind = FK_SVF; wset(c->w1, 0, 1, 0, 0); break;
    case FT_HP12: c->kind = FK_SVF; wset(c->w1, 0, 0, 0, 1); break;
    case FT_BP12: c->kind = FK_SVF; wset(c->w1, 0, 0, k, 0); break;
    case FT_NOTCH: c->kind = FK_SVF; wset(c->w1, 1, 0, -k, 0); break;
    case FT_PEAK: c->kind = FK_SVF; wset(c->w1, 0, 1, 0, -1); break;
    case FT_LPBP: c->kind = FK_SVF; wset(c->w1, 0, 1, k, 0); break;
    case FT_FOLD: c->kind = FK_SVF; c->prefold = 1; k = 1.2f; c->k = k; wset(c->w1, 0, 1, 0, 0); break;
    case FT_LPSOFT: case FT_HP24: case FT_BP24: {
        float k1 = 1.414f, ks = type == FT_LPSOFT ? 2.0f - 1.2f * res : k;
        c->kind = FK_SVF2;
        if (type == FT_LPSOFT) { wset(c->w1, 0, 1, 0, 0); wset(c->w2, 0, 1, 0, 0); }
        else if (type == FT_HP24) { wset(c->w1, 0, 0, 0, 1); wset(c->w2, 0, 0, 0, 1); }
        else { k1 = k; wset(c->w1, 0, 0, k, 0); wset(c->w2, 0, 0, k, 0); }
        svf_set(&c->c1, c->g, k1);
        svf_set(&c->c2, c->g, ks);
        return;
    }
    case FT_LP18: c->kind = FK_LADDER; c->tap = 3; c->k = 4.6f * res; return;
    case FT_LP24: c->kind = FK_LADDER; c->tap = 4; c->k = 4.15f * res; return;
    case FT_DIODE: c->kind = FK_LADDER; c->tap = 4; c->diode = 1; c->k = 4.4f * res; return;
    case FT_COMBP: case FT_COMBN:
        c->kind = FK_COMB; c->tap = type == FT_COMBN;
        c->g = fc < 44.0f ? 44.0f : fc;  /* the comb keeps Hz, not g */
        return;
    case FT_VOWEL: {
        static const float FV[5][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240}};
        float x = clampf(cut, 0.0f, 127.0f) * (4.0f / 127.0f), q = 0.5f - 0.44f * res;
        int a = (int)x, j;
        if (a > 3) a = 3;
        x -= (float)a;
        for (j = 0; j < 3; j++) {
            float f = FV[a][j] + (FV[a + 1][j] - FV[a][j]) * x;
            svf_set(&c->cv[j], g_of(f), q);
            c->vg[j] = (j == 0 ? 1.0f : j == 1 ? 0.7f : 0.45f) * q * 2.2f;
        }
        c->kind = FK_VOWEL;
        return;
    }
    case FT_PHASER: c->kind = FK_PHASER; return;
    case FT_LOFI: c->kind = FK_LOFI; return;
    default: c->kind = FK_NONE; return;
    }
    svf_set(&c->c1, c->g, c->k);
}
#endif

/* ================================================================= cooked === */
/* the parameters turned into what the voices use, once a block (the first core, before the second starts) */
typedef struct {
    float atk, dec, sus, rel, dly, brk, slp, cexp, vel;
    int cneg, loop, hasbrk;
} envc_t;
typedef struct {
    float rate, fade, phase, smooth;
    int shape, mode, pol;
} lfoc_t;
static struct {
    envc_t env[3];
    lfoc_t lfo[3];
    int msrc[NMOD], mdst[NMOD], nmod;
    float mamt[NMOD];
    float semi[NO], level[NO], shape[NO];
    int trk[NO], wave[NO];
#if !FLAV_PRISM
    float pw[2], pwm, fm, sublvl, suboct, ring;
    int sync, subw;
    int route, poles;
    float f2cut, f2res, f2key, f2env, f2vel;
#else
    float fm, ring, ffm, pan[2];
    int sync2, sync3, f2type, route, link;
    float f2cut, f2res, f2drive, f2key, f2env, f2vel;
#endif
    int reset, ntype, f1type;
    float noiselvl, ntone;
    float fcut, fres, fdrive, fkey, fenv, fvel, f1fm, bal;
    int mode, porta, stack;
    float glide, bend, spread, drift, udet, uwidth, slop, punch, vsat, keyt, e3pitch;
    float modw, press, bendv, mac[4];
} ck;

static float bpm_now = 120.0f;
static int vlimit = NV, vmax_load = NV;
static const float DIVB[15] = {0, 32, 16, 8, 4, 2, 1.5f, 1, 2.0f / 3.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f};

static float tsec(int v) { return v <= 0 ? 0.0f : 0.0005f * fm_exp2f((float)v * (15.0f / 127.0f)); }

static void cook(void)
{
    int i, o;
    for (i = 0; i < 3; i++) {
        int b = E1_ATK + i * (E2_ATK - E1_ATK);
        envc_t *e = &ck.env[i];
        float c = (float)P[E1_CURVE + i] * 0.01f;
        e->atk = tsec(P[b]); e->dec = tsec(P[b + 1]); e->sus = (float)P[b + 2] * 0.01f; e->rel = tsec(P[b + 3]);
        e->dly = tsec(P[b + 4]);
        e->hasbrk = P[b + 5] >= 0;
        e->brk = e->hasbrk ? (float)P[b + 5] * 0.01f : e->sus;
        e->slp = tsec(P[b + 6]);
        e->loop = P[b + 7];
        e->cexp = 1.0f + 4.0f * fm_fabsf(c);
        e->cneg = c < 0.0f;
        e->vel = (float)P[E1_VEL + i] * 0.01f;
    }
    for (i = 0; i < 3; i++) {
        int b = L1_SHAPE + i * (L2_SHAPE - L1_SHAPE);
        lfoc_t *l = &ck.lfo[i];
        l->shape = P[b];
        l->rate = P[b + 2] > 0 ? bpm_now / 60.0f / DIVB[P[b + 2]] : 0.02f * fm_exp2f((float)P[b + 1] * (11.0f / 127.0f));
        l->mode = P[b + 3];
        l->fade = (float)P[b + 4] * 0.04f;
        l->phase = (float)P[b + 5] * 0.01f;
        l->smooth = P[b + 6] ? fm_expf(-1.0f / (0.0005f + (float)P[b + 6] * 0.0015f) * (CH * ISR)) : 0.0f;
        l->pol = P[b + 7];
    }
    ck.nmod = 0;
    for (i = 0; i < NMOD; i++) {
        int b = M1_SRC + 3 * i;
        if (P[b] && P[b + 1] && P[b + 2] && P[b] < NSRC && P[b + 1] < NDST) {
            ck.msrc[ck.nmod] = P[b];
            ck.mdst[ck.nmod] = P[b + 1];
            ck.mamt[ck.nmod] = (float)P[b + 2] * 0.01f;
            ck.nmod++;
        }
    }
#if !FLAV_PRISM
    for (o = 0; o < 2; o++) {
        int b = o ? O2_SHAPE : O1_SHAPE;
        ck.shape[o] = pf(b);
        ck.pw[o] = pf(b + 1);
        ck.semi[o] = (float)(P[b + 2] * 12 + P[b + 3]) + (float)P[b + 4] * 0.01f;
    }
    ck.trk[0] = 1; ck.trk[1] = P[O2_TRK];
    ck.level[0] = pf(MX_O1); ck.level[1] = pf(MX_O2);
    ck.sync = P[O1_SYNC]; ck.fm = pf(O1_FM); ck.pwm = pf(O_PWM);
    ck.sublvl = pf(MX_SUB); ck.suboct = (float)P[SUB_OCT] * 12.0f; ck.subw = P[SUB_WAVE];
    ck.ring = pf(MX_RING);
    ck.f1type = P[F1_TYPE]; ck.f1fm = pf(F1_FM);
    ck.f2cut = (float)P[F2_CUT]; ck.f2res = pf(F2_RES); ck.poles = P[F2_POLES]; ck.route = P[F2_ROUTE];
    ck.f2key = pf(F2_KEY); ck.f2env = pf(F2_ENV); ck.f2vel = pf(F2_VEL);
#else
    for (o = 0; o < 3; o++) {
        int b = o == 0 ? O1_WAVE : o == 1 ? O2_WAVE : O3_WAVE;
        ck.wave[o] = P[b];
        ck.shape[o] = pf(b + 1);
        ck.semi[o] = (float)(P[b + 2] * 12 + P[b + 3]) + (float)P[b + 4] * 0.01f;
        ck.level[o] = pf(b + 5);
    }
    ck.trk[0] = 1; ck.trk[1] = P[O2_TRK]; ck.trk[2] = P[O3_TRK];
    ck.fm = pf(O1_FM); ck.sync2 = P[O2_SYNC]; ck.sync3 = P[O3_SYNC]; ck.ring = pf(MX_RING);
    ck.f1type = P[F1_TYPE]; ck.f2type = P[F2_TYPE]; ck.f2cut = (float)P[F2_CUT]; ck.f2res = pf(F2_RES); ck.f2drive = pf(F2_DRIVE);
    ck.f2key = pf(F2_KEY); ck.f2env = pf(F2_ENV); ck.f2vel = pf(F2_VEL);
    ck.pan[0] = pf(F1_PAN); ck.pan[1] = pf(F2_PAN);
    ck.route = P[F_ROUTE]; ck.link = P[F_LINK]; ck.ffm = pf(F_FM);
    ck.f1fm = 0.0f;
#endif
    ck.reset = P[O_RESET];
    ck.noiselvl = pf(MX_NOISE); ck.ntype = P[NOISE_TYPE]; ck.ntone = pf(NOISE_TONE);
    ck.fcut = (float)P[F1_CUT]; ck.fres = pf(F1_RES); ck.fdrive = pf(F1_DRIVE); ck.fkey = pf(F1_KEY);
    ck.fenv = pf(F1_ENV); ck.fvel = pf(F1_VEL); ck.bal = pf(F_BAL);
    ck.mode = P[V_MODE]; ck.porta = P[V_PORTA];
    ck.stack = P[U_STACK] < 2 ? 2 : P[U_STACK] > NV ? NV : P[U_STACK];
    vlimit = P[V_VOICES] < 1 ? 1 : P[V_VOICES] > NV ? NV : P[V_VOICES];
    {
        float g = pf(V_GLIDE);
        ck.glide = g > 0.0f ? fm_expf(-(CH * ISR) / (g * g * 1.5f + 0.001f)) : 0.0f;
    }
    ck.bend = (float)P[V_BEND]; ck.spread = pf(V_SPREAD); ck.drift = pf(V_DRIFT) * 0.15f;
    ck.udet = pf(U_DET) * pf(U_DET) * 0.6f; ck.uwidth = pf(U_WIDTH);
    ck.slop = pf(V_SLOP); ck.punch = pf(V_PUNCH); ck.vsat = pf(V_SAT);
    ck.keyt = pf(E_KEYT); ck.e3pitch = pf(E3_PITCH) * 24.0f;
    for (i = 0; i < 4; i++)
        ck.mac[i] = pf(MAC1 + i);
}

/* ================================================================== voices === */
enum { ES_IDLE, ES_DLY, ES_ATK, ES_DEC, ES_SLP, ES_SUS, ES_REL };
typedef struct {
    uint8_t on, gate, kill;
    int8_t note;
    uint32_t age;
    float vel, press, rnd, pitch, target, ufrac;
    osc_t os[NO];
    float subph, prev[NO];
    uint8_t es[3];
    float et[3], ev[3], e0[3];
    float lph[3], lv[3], lsm[3], lsh[3], lt;
    uint8_t ldone[3];
    float drift, drift_to, drift_t, slp_p[NO], slp_c;
    fst_t f[2];
    float amp, pl, pr, punch;
    uint32_t rng;
    float pk0, pk1, pk2, nlp, nhold;
    int ncount;
    float dmod[NDST];
    float ksh[NO], kpw[NO];            /* the shape knobs, smoothed: a turn glides over a few chunks, no click */
    float cut[2];                      /* the filters' cutoffs as they ran last chunk (0..127 and past): the screen's */
    float sph;                         /* USB IN on SAMPLE: where this voice is in the recording, in its frames */
} voice_t;
static voice_t vc[NV];

/* ---------------------------------------------------- USB IN on SAMPLE --- */
/* A short recording of the input (app.c keeps it in the flash, so it is back after power-off): 16-bit at half rate (CLEAN, 22 kHz) or a quarter
 * (LO-FI, 11 kHz, twice as long, and gritty: the cheap way down). It starts when the input first passes the gate
 * after RECORD is turned on, and stops when the buffer is full or after 0.6 s of quiet. PRISM's comb filters
 * already hold 64 KB of the RAM pool, so its buffer is the smaller. */
#if FLAV_PRISM
#define SMP_N 32768u                   /* 64 KB: 1.5 s CLEAN, 3 s LO-FI */
#else
#define SMP_N 49152u                   /* 96 KB: 2.2 s CLEAN, 4.5 s LO-FI */
#endif
static int16_t smp[SMP_N] PLAT_POOL;
static struct {
    uint32_t len, w;                   /* the recording's length; the next frame written while recording */
    uint8_t state, q, done;            /* 0 empty or ready, 1 armed (waiting for sound), 2 recording; its quality */
    float acc;                         /* frames being averaged into one */
    uint32_t accn, quiet;
    uint32_t ver;                      /* a new recording, or more of one: the screen's picture again */
    int32_t pk;                        /* the loudest frame: a quiet take plays back as loud as a loud one */
} sm;
static inline float smp_gain(void) { return sm.pk > 3625 ? 29000.0f / (float)sm.pk : 8.0f; }   /* up to +18 dB */
static inline float smp_step(void) { return sm.q ? 0.25f : 0.5f; }   /* a frame per output sample at middle C */

/* ----------------------------------------------------- USB IN on PITCH --- */
/* The input's pitch, one note at a time (a voice, a bass, a whistle), 55 Hz .. 1 kHz. The render only keeps the
 * input low-passed and at a quarter rate (11 kHz) in a ring; the pitch itself is found in the main loop
 * (eng_follow, YIN: the lag where the signal best matches itself), so the sound never waits on it. */
#define PF_N 512u
static struct {
    float lp1, lp2, ring[PF_N];
    uint32_t w, sub;
    volatile uint8_t ok;
    volatile float note, level;        /* the pitch as a MIDI note (fractional); the input's level then */
} pfw;
static uint32_t age_now;
static float gl_ph[3];                 /* the free LFOs' shared phase */
static float out_pk[2];                /* the output's peak since the screen last looked (eng_watch clears it) */
#if FLAV_PRISM
static float combbuf[NV][2][COMBN] PLAT_POOL;
#endif

static inline float frand(uint32_t *s)  /* -1 .. 1 */
{
    uint32_t x = *s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return (float)(int32_t)x * (1.0f / 2147483648.0f);
}

static float curve(float x, const envc_t *e)
{
    if (x >= 1.0f) return 1.0f;
    if (x <= 0.0f) return 0.0f;
    if (e->cexp <= 1.001f) return x;
    return e->cneg ? fm_powf(x, e->cexp) : 1.0f - fm_powf(1.0f - x, e->cexp);
}

/* an envelope: delay, attack, decay to the break point, slope to the sustain, release; LOOP goes round while held */
static void env_step(voice_t *v, int i, float dt)
{
    const envc_t *e = &ck.env[i];
    float t;
    if (i == 0 && v->kill && v->es[0] != ES_IDLE && v->es[0] != ES_REL) {
        v->es[0] = ES_REL; v->et[0] = 0.0f; v->e0[0] = v->ev[0];
    }
    t = v->et[i] += dt;
    switch (v->es[i]) {
    case ES_DLY:
        if (t >= e->dly) { v->es[i] = ES_ATK; v->et[i] = 0.0f; }
        break;
    case ES_ATK:
        if (t >= e->atk) { v->ev[i] = 1.0f; v->es[i] = ES_DEC; v->et[i] = 0.0f; }
        else v->ev[i] = v->e0[i] + (1.0f - v->e0[i]) * curve(t / e->atk, e);
        break;
    case ES_DEC: {
        float to = e->loop == 2 ? 0.0f : e->brk;
        if (t >= e->dec) {
            v->ev[i] = to; v->et[i] = 0.0f;
            if (e->loop == 2) { v->es[i] = ES_ATK; v->e0[i] = 0.0f; }
            else v->es[i] = e->hasbrk ? ES_SLP : (e->loop ? ES_ATK : ES_SUS);
            if (v->es[i] == ES_ATK) v->e0[i] = v->ev[i];
        } else v->ev[i] = to + (1.0f - to) * (1.0f - curve(t / e->dec, e));
        break;
    }
    case ES_SLP:
        if (t >= e->slp) {
            v->ev[i] = e->sus; v->et[i] = 0.0f;
            if (e->loop) { v->es[i] = ES_ATK; v->e0[i] = e->sus; }
            else v->es[i] = ES_SUS;
        } else v->ev[i] = e->brk + (e->sus - e->brk) * (t / e->slp);
        break;
    case ES_SUS:
        v->ev[i] = e->sus;
        break;
    case ES_REL: {
        float r = (i == 0 && v->kill) ? 0.004f : e->rel;
        if (t >= r) { v->ev[i] = 0.0f; v->es[i] = ES_IDLE; }
        else v->ev[i] = v->e0[i] * (1.0f - curve(t / r, e));
        break;
    }
    default:
        v->ev[i] = 0.0f;
    }
}

static float lfo_shape(int s, float p, voice_t *v, int i, int wrapped)
{
    switch (s) {
    case 0: return fm_sin_turns(p);
    case 1: return 4.0f * fm_fabsf(p - 0.5f) - 1.0f;   /* starts at the top: +1, 0 at a quarter */
    case 2: return 2.0f * p - 1.0f;
    case 3: return 1.0f - 2.0f * p;
    case 4: return p < 0.5f ? 1.0f : -1.0f;
    case 5:                                            /* S&H: a new value each cycle */
        if (wrapped) v->lsh[i] = frand(&v->rng);
        return v->lsh[i];
    case 6:                                            /* SMOOTH: random, gliding from one to the next */
        if (wrapped) { v->lv[i] = v->lsh[i]; v->lsh[i] = frand(&v->rng); }
        { float k = p * p * (3.0f - 2.0f * p); return v->lv[i] + (v->lsh[i] - v->lv[i]) * k; }
    default: return p < 0.25f ? 1.0f : -1.0f;           /* PULSE */
    }
}

static void voice_start(voice_t *v, int note, int vel, float from)
{
    int i, o;
    int fresh = !v->on;
    v->note = (int8_t)note;
    v->vel = (float)vel / 127.0f;
    v->press = 0.0f;
    v->gate = 1;
    v->kill = 0;
    v->age = ++age_now;
    v->sph = (float)(sm.len * (uint32_t)P[IN_START] / 100u);   /* every note starts the recording from START */
    v->target = (float)note;
    v->pitch = from;
    if (fresh) {
        v->rng = hash32((uint32_t)(note * 7919 + (int)age_now * 104729)) | 1u;
        for (o = 0; o < NO; o++) {
            v->os[o].ph = ck.reset ? 0.0f : 0.5f + 0.5f * frand(&v->rng);
            v->os[o].z = 0.0f;
            v->prev[o] = 0.0f;
        }
        v->subph = 0.0f;
        for (o = 0; o < NO; o++) {
            v->ksh[o] = ck.shape[o];
#if !FLAV_PRISM
            v->kpw[o] = ck.pw[o];
#endif
        }
        for (i = 0; i < 2; i++) {
            int j;
            for (j = 0; j < 12; j++) v->f[i].s[j] = 0.0f;
            v->f[i].hold = 0.0f;
        }
        v->amp = 0.0f;
        for (i = 0; i < 3; i++)
            v->ev[i] = 0.0f;
        v->drift = 0.0f;
        v->pk0 = v->pk1 = v->pk2 = v->nlp = v->nhold = 0.0f;
        v->ncount = 0;
    } else if (ck.reset) {
        for (o = 0; o < NO; o++) v->os[o].ph = 0.0f;
    }
    v->punch = ck.punch;
    v->rnd = 0.5f + 0.5f * frand(&v->rng);
    for (i = 0; i < 3; i++) {
        v->e0[i] = v->ev[i];
        v->et[i] = 0.0f;
        v->es[i] = ES_DLY;
        if (ck.lfo[i].mode == 0) v->lph[i] = gl_ph[i];
        else if (ck.lfo[i].mode == 1 || fresh || v->ldone[i]) v->lph[i] = ck.lfo[i].phase;
        v->ldone[i] = 0;
        v->lsm[i] = 0.0f;
    }
    v->lt = 0.0f;
    v->on = 1;
}

static void voice_release(voice_t *v)
{
    int i;
    v->gate = 0;
    for (i = 0; i < 3; i++)
        if (v->es[i] != ES_IDLE && v->es[i] != ES_REL) {
            v->es[i] = ES_REL; v->et[i] = 0.0f; v->e0[i] = v->ev[i];
        }
}

/* ------------------------------------------------------------- one voice --- */
static float bufv[2][256 * 2];        /* each core's voices, mixed */

/* the computer's audio over USB (the app peeks it: eng_input), made ready once a block (in_prepare) */
static const float *in_ptr;            /* this block's input, L R pairs, -1..1 (0: none came) */
static float inb[256];                 /* the input, mono, at its level, cut and gated: FX, FILTER, the vocoder */
static float in_envc[256 / CH + 1];    /* its envelope at each chunk's start: the matrix's INPUT */
static int in_mode, in_have;           /* IN_*; 1: the input feeds the synth this block (FX, FILTER, VOCODER) */

static inline float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
static inline float inc_of(float semis)
{
    float inc = 440.0f * fm_exp2f((semis - 69.0f) * (1.0f / 12.0f)) * ISR;
    return inc > 0.45f ? 0.45f : inc < 1e-6f ? 1e-6f : inc;
}

/* noise into X (white, pink, digital, crackle; the tone a low-pass) */
static void noise_add(voice_t *v, float *X, int n, float lvl)
{
    float a = 0.02f + 0.98f * ck.ntone * ck.ntone;
    int hold = 1 + (int)((1.0f - ck.ntone) * 40.0f), i;
    lvl *= 0.6f;
    for (i = 0; i < n; i++) {
        float w = frand(&v->rng), s;
        switch (ck.ntype) {
        case 1:
            v->pk0 = 0.99765f * v->pk0 + w * 0.0990460f;
            v->pk1 = 0.96300f * v->pk1 + w * 0.2965164f;
            v->pk2 = 0.57000f * v->pk2 + w * 1.0526913f;
            s = (v->pk0 + v->pk1 + v->pk2 + w * 0.1848f) * 0.25f;
            break;
        case 2:
            if (--v->ncount <= 0) { v->ncount = hold; v->nhold = w > 0.0f ? 0.8f : -0.8f; }
            s = v->nhold;
            break;
        case 3:
            s = fm_fabsf(w) > 0.995f - 0.05f * ck.ntone ? w * 3.0f : 0.0f;
            break;
        default:
            s = w;
        }
        if (ck.ntype != 2) { v->nlp += (s - v->nlp) * a; s = v->nlp; }
        X[i] += s * lvl;
    }
}

/* the modulation sources and the matrix, the envelopes and LFOs moved on (their speeds from last chunk's matrix) */
static void mod_step(voice_t *v, float dt, float *src, float inenv)
{
    float *d = v->dmod, sp = 1.0f;
    int i, m;
    if (d[D_ENVSPD] != 0.0f) sp = fm_exp2f(clampf(d[D_ENVSPD], -1.0f, 1.0f) * 3.0f);
    if (ck.keyt > 0.0f) sp *= fm_exp2f(ck.keyt * ((float)v->note - 60.0f) * (1.0f / 24.0f));
    for (i = 0; i < 3; i++)
        env_step(v, i, dt * sp);
    v->lt += dt;
    for (i = 0; i < 3; i++) {
        const lfoc_t *lc = &ck.lfo[i];
        float r = lc->rate * (d[D_L1RATE + i] != 0.0f ? fm_exp2f(clampf(d[D_L1RATE + i], -1.0f, 1.0f) * 4.0f) : 1.0f), val;
        int wrapped = 0;
        if (!v->ldone[i]) {
            v->lph[i] += r * dt;
            if (v->lph[i] >= 1.0f) {
                if (lc->mode == 2) { v->lph[i] = 0.9999f; v->ldone[i] = 1; }
                else { v->lph[i] -= (float)fl(v->lph[i]); wrapped = 1; }
            }
        }
        val = lfo_shape(lc->shape, v->lph[i], v, i, wrapped);
        if (lc->pol) val = 0.5f + 0.5f * val;
        if (lc->fade > 0.0f && v->lt < lc->fade) val *= v->lt / lc->fade;
        v->lsm[i] = val + (v->lsm[i] - val) * lc->smooth;
        src[S_LFO1 + i] = v->lsm[i];
    }
    for (i = 0; i < NDST; i++)
        d[i] = 0.0f;
    src[S_OFF] = 0.0f;
    for (i = 0; i < 3; i++)
        src[S_ENV1 + i] = v->ev[i] * (1.0f - ck.env[i].vel * (1.0f - v->vel));
    src[S_VEL] = v->vel;
    src[S_NOTE] = ((float)v->note - 60.0f) * (1.0f / 60.0f);
    src[S_MODW] = ck.modw;
    src[S_PRESS] = v->press > ck.press ? v->press : ck.press;
    src[S_RAND] = v->rnd;
    src[S_BEND] = ck.bendv;
    for (i = 0; i < 4; i++)
        src[S_MAC1 + i] = ck.mac[i];
    src[S_IN] = inenv;
    for (m = 0; m < ck.nmod; m++)
        d[ck.mdst[m]] += src[ck.msrc[m]] * ck.mamt[m];
}

#define OUTG 1.6f                      /* the filters run at half level (headroom), made up after */

/* USB IN on RING: the oscillators (not the noise) multiplied by the input, RING of the way */
static void in_ring(float *X, int n, uint32_t c0)
{
    float m = pf(IN_RAMT), k = 1.0f - m;
    int i;
    for (i = 0; i < n; i++)
        X[i] *= k + m * clampf(inb[c0 + (uint32_t)i] * 2.0f, -1.5f, 1.5f);
}
/* USB IN on SAMPLE: the recording at the voice's pitch (middle C as recorded), once or looped from START */
static void in_sample(voice_t *v, float *X, int n, float semis)
{
    float step = fm_exp2f((semis - 60.0f) * (1.0f / 12.0f)) * smp_step(), p = v->sph, end = (float)sm.len;
    float st = (float)(sm.len * (uint32_t)P[IN_START] / 100u), g = smp_gain() * (1.0f / 32768.0f);
    int i, loop = P[IN_LOOP] != 0;
    if (sm.state == 2 || sm.len < 2u) return;
    if (step > 8.0f) step = 8.0f;
    for (i = 0; i < n; i++) {
        uint32_t j;
        float f;
        if (p >= end - 1.0f) {
            if (!loop || end - 1.0f - st < 4.0f) { p = end; break; }
            p = st + (p - (end - 1.0f));
        }
        j = (uint32_t)p; f = p - (float)j;
        X[i] += ((float)smp[j] + (float)(smp[j + 1] - smp[j]) * f) * g;
        p += step;
    }
    v->sph = p;
}

static void voice_chunk(voice_t *v, float *out, int n, int vi, uint32_t c0)
{
    float src[NSRC], dt = (float)n * ISR, *d = v->dmod, semis, keyless, YL[CH], YR[CH], A[CH], B[CH], M[CH];
    float amp, pan, pl, pr, slop = ck.slop;
    int i;
    mod_step(v, dt, src, in_envc[c0 / CH]);
    /* pitch: glide, bend, drift, unison */
    if (ck.glide > 0.0f) v->pitch = v->target + (v->pitch - v->target) * ck.glide;
    else v->pitch = v->target;
    if (ck.drift > 0.0f) {
        v->drift_t -= dt;
        if (v->drift_t <= 0.0f) { v->drift_to = frand(&v->rng); v->drift_t = 0.3f + 0.4f * (0.5f + 0.5f * frand(&v->rng)); }
        v->drift += (v->drift_to - v->drift) * dt * 3.0f;
    }
    keyless = ck.bendv * ck.bend + v->drift * ck.drift + d[D_PITCH] * 48.0f + v->ufrac * ck.udet
              + ck.e3pitch * src[S_ENV3];
    if (in_mode == IN_PITCH && !P[IN_SNAP] && pfw.ok)   /* PITCH with SNAP off: the exact pitch, a semitone either way */
        keyless += clampf(pfw.note + 12.0f * (float)P[IN_POCT] - (float)v->note, -1.0f, 1.0f);
    semis = v->pitch + keyless;
    keyless += 60.0f;                  /* an oscillator with KEY TRK off sits on middle C */
#if !FLAV_PRISM
    {
        wav_t w1, w2;
        float lf = src[S_LFO1] * ck.pwm * 0.45f;
        float s1 = semis + ck.semi[0] + d[D_O1_PITCH] * 48.0f + v->slp_p[0] * slop;
        float s2 = (ck.trk[1] ? semis : keyless) + ck.semi[1] + d[D_O2_PITCH] * 48.0f + v->slp_p[1] * slop;
        float inc1 = inc_of(s1), inc2 = inc_of(s2);
        float l1 = clampf(ck.level[0] + d[D_O1_LEVEL], 0.0f, 1.0f), l2 = clampf(ck.level[1] + d[D_O2_LEVEL], 0.0f, 1.0f);
        float ring = clampf(ck.ring + d[D_RING], 0.0f, 1.0f), fmk = clampf(ck.fm + d[D_FM], 0.0f, 1.0f) * 3.0f;
        int sync = ck.sync, soft = sync == 2;
        float xf = in_have && in_mode == IN_RING ? pf(IN_FMAMT) * 3.0f : 0.0f;   /* USB IN on RING: its FM of oscillator 1 */
        const float *xi = inb + c0;
        for (i = 0; i < 2; i++) {
            v->ksh[i] += (ck.shape[i] - v->ksh[i]) * 0.25f;
            v->kpw[i] += (ck.pw[i] - v->kpw[i]) * 0.25f;
        }
        wav_set(&w1, v->ksh[0] + d[D_O1_SHAPE], v->kpw[0] + d[D_O1_PW] * 0.5f + lf);
        wav_set(&w2, v->ksh[1] + d[D_O2_SHAPE], v->kpw[1] + d[D_O2_PW] * 0.5f + lf);
        for (i = 0; i < n; i++) {
            float pa = v->os[1].ph, o1, o2, i1 = inc1;
            o2 = osc_tick(&v->os[1], &w2, inc2);
            if (fmk > 0.0f || xf > 0.0f) {
                i1 = inc1 * (1.0f + fmk * v->prev[1] + xf * xi[i]);
                i1 = i1 < 1e-6f ? 1e-6f : i1 > 0.45f ? 0.45f : i1;
            }
            if (sync && v->os[1].ph < pa) o1 = osc_tick_sync(&v->os[0], &w1, i1, v->os[1].ph / inc2, soft);
            else o1 = osc_tick(&v->os[0], &w1, i1);
            v->prev[1] = o2;
            A[i] = l1 * o1 + l2 * o2 + ring * o1 * o2;
            M[i] = o2;
        }
        {   /* the sub, an octave or two under oscillator 1 */
            float lvl = clampf(ck.sublvl + d[D_SUB], 0.0f, 1.0f);
            if (lvl > 0.0f) {
                float inc = inc1 * (ck.suboct > 12.0f ? 0.25f : 0.5f), ph = v->subph;
                lvl *= 0.8f;
                for (i = 0; i < n; i++) {
                    float s;
                    ph += inc; if (ph >= 1.0f) ph -= 1.0f;
                    switch (ck.subw) {
                    case 0: s = fm_sin_turns(ph); break;
                    case 1: s = 4.0f * fm_fabsf(ph - 0.5f) - 1.0f; break;
                    case 2: s = 2.0f * ph - 1.0f - blep(ph, inc); break;
                    default: {
                        float h = ph + 0.5f; if (h >= 1.0f) h -= 1.0f;
                        s = (ph < 0.5f ? 1.0f : -1.0f) + blep(ph, inc) - blep(h, inc);
                    }
                    }
                    A[i] += s * lvl;
                }
                v->subph = ph;
            }
        }
        if (in_have && in_mode == IN_RING) in_ring(A, n, c0);
        if (in_mode == IN_SAMPLE) in_sample(v, A, n, semis);
        {
            float lvl = clampf(ck.noiselvl + d[D_NOISE], 0.0f, 1.0f);
            if (lvl > 0.0f) noise_add(v, A, n, lvl);
        }
        if (in_have && in_mode == IN_FILTER)   /* USB IN on FILTER: the computer's audio, a third source */
            for (i = 0; i < n; i++)
                A[i] += inb[c0 + (uint32_t)i];
        for (i = 0; i < n; i++)
            A[i] *= 0.5f;
        /* the filters: the 2-pole multimode, the 4-pole low-pass, in series or side by side */
        {
            fc_t c1, c2;
            float nk = ((float)v->note - 60.0f) * (12.7f / 12.0f), sl = v->slp_c * slop;
            float cut1 = ck.fcut + ck.fkey * nk + ck.fenv * src[S_ENV2] * 127.0f + ck.fvel * v->vel * 60.0f
                         + (d[D_F1_CUT] + d[D_CUT]) * 127.0f + sl;
            float cut2 = ck.f2cut + ck.f2key * nk + ck.f2env * src[S_ENV2] * 127.0f + ck.f2vel * v->vel * 60.0f
                         + (d[D_F2_CUT] + d[D_CUT]) * 127.0f + sl;
            float drive = clampf(ck.fdrive + d[D_DRIVE], 0.0f, 1.0f), bal = clampf(ck.bal + d[D_BAL], 0.0f, 1.0f);
            v->cut[0] = cut1; v->cut[1] = cut2;   /* (for the screen: two stores) */
            fc_two_pole(&c1, ck.f1type, cut1, clampf(ck.fres + d[D_F1_RES], 0.0f, 1.0f), drive);
            c1.fm = ck.f1fm;
            fc_ladder(&c2, ck.poles, cut2, clampf(ck.f2res + d[D_F2_RES], 0.0f, 1.0f), drive * 0.6f);
            if (ck.route == 0) {           /* SERIES: the 2-pole into the 4-pole */
                filt_run(&v->f[0], &c1, A, n, M);
                for (i = 0; i < n; i++) B[i] = A[i];
                filt_run(&v->f[1], &c2, B, n, 0);
            } else {                       /* PARALLEL */
                for (i = 0; i < n; i++) B[i] = A[i];
                if (bal < 1.0f) filt_run(&v->f[0], &c1, A, n, M);
                if (bal > 0.0f) filt_run(&v->f[1], &c2, B, n, 0);
            }
            for (i = 0; i < n; i++)
                YL[i] = YR[i] = (A[i] + (B[i] - A[i]) * bal) * OUTG;
        }
    }
#else
    {
        wav_t w[3];
        float inc[3], l[3], ring = clampf(ck.ring + d[D_RING], 0.0f, 1.0f), fmk = clampf(ck.fm + d[D_FM], 0.0f, 1.0f) * 3.0f;
        int o, split = ck.route == 2, need2, need3;
        for (o = 0; o < 3; o++) {
            float s = (ck.trk[o] ? semis : keyless) + ck.semi[o] + d[D_O1_PITCH + 3 * o] * 48.0f + v->slp_p[o] * slop;
            v->ksh[o] += (ck.shape[o] - v->ksh[o]) * 0.25f;
            wav_set(&w[o], ck.wave[o], v->ksh[o] + d[D_O1_SHAPE + 3 * o]);
            inc[o] = inc_of(s);
            l[o] = clampf(ck.level[o] + d[D_O1_LEVEL + 3 * o], 0.0f, 1.0f);
        }
        float xf = in_have && in_mode == IN_RING ? pf(IN_FMAMT) * 3.0f : 0.0f;   /* USB IN on RING: its FM of oscillator 1 */
        const float *xi = inb + c0;
        need2 = l[1] > 0.0f || ring > 0.0f;
        need3 = l[2] > 0.0f || fmk > 0.0f || ck.ffm > 0.0f;
        for (i = 0; i < n; i++) {
            float pa = v->os[0].ph, o1, o2 = 0.0f, o3 = 0.0f, i1 = inc[0], dd = 0.0f, a;
            int wr;
            if (fmk > 0.0f || xf > 0.0f) {
                i1 = inc[0] * (1.0f + fmk * v->prev[2] + xf * xi[i]);
                i1 = i1 < 1e-6f ? 1e-6f : i1 > 0.45f ? 0.45f : i1;
            }
            o1 = osc_tick(&v->os[0], &w[0], i1);
            wr = v->os[0].ph < pa;
            if (wr) dd = v->os[0].ph / i1;
            if (need2) o2 = (wr && ck.sync2) ? osc_tick_sync(&v->os[1], &w[1], inc[1], dd, 0) : osc_tick(&v->os[1], &w[1], inc[1]);
            if (need3) o3 = (wr && ck.sync3) ? osc_tick_sync(&v->os[2], &w[2], inc[2], dd, 0) : osc_tick(&v->os[2], &w[2], inc[2]);
            v->prev[2] = o3;
            a = l[0] * o1 + l[1] * o2 + ring * o1 * o2;
            if (split) { A[i] = a; B[i] = l[2] * o3; }
            else A[i] = a + l[2] * o3;
            M[i] = o3;
        }
        if (in_have && in_mode == IN_RING) { in_ring(A, n, c0); if (split) in_ring(B, n, c0); }
        if (in_mode == IN_SAMPLE) in_sample(v, A, n, semis);
        {
            float lvl = clampf(ck.noiselvl + d[D_NOISE], 0.0f, 1.0f);
            if (lvl > 0.0f) noise_add(v, split ? B : A, n, lvl);
        }
        if (in_have && in_mode == IN_FILTER) {  /* USB IN on FILTER: the computer's audio, with the noise */
            float *X = split ? B : A;
            for (i = 0; i < n; i++)
                X[i] += inb[c0 + (uint32_t)i];
        }
        for (i = 0; i < n; i++) {
            A[i] *= 0.5f;
            if (split) B[i] *= 0.5f;
        }
        /* the two filters: in series, side by side, or split (oscillators 1 and 2 to the first, 3 and the noise to
           the second); each its own pan */
        {
            fc_t c1, c2;
            float nk = ((float)v->note - 60.0f) * (12.7f / 12.0f), sl = v->slp_c * slop;
            float cut1 = ck.fcut + ck.fkey * nk + ck.fenv * src[S_ENV2] * 127.0f + ck.fvel * v->vel * 60.0f + sl;
            float cut2 = ck.link ? cut1 + ck.f2cut - 64.0f
                                 : ck.f2cut + ck.f2key * nk + ck.f2env * src[S_ENV2] * 127.0f + ck.f2vel * v->vel * 60.0f + sl;
            float drv = d[D_DRIVE], bal = clampf(ck.bal + d[D_BAL], 0.0f, 1.0f), g1, g2, p1, p2, l1, r1, l2, r2;
            cut1 += (d[D_F1_CUT] + d[D_CUT]) * 127.0f;
            cut2 += (d[D_F2_CUT] + d[D_CUT]) * 127.0f;
            v->cut[0] = cut1; v->cut[1] = cut2;   /* (for the screen: two stores) */
            fc_prism(&c1, ck.f1type, cut1, clampf(ck.fres + d[D_F1_RES], 0.0f, 1.0f), clampf(ck.fdrive + drv, 0.0f, 1.0f));
            fc_prism(&c2, ck.f2type, cut2, clampf(ck.f2res + d[D_F2_RES], 0.0f, 1.0f), clampf(ck.f2drive + drv, 0.0f, 1.0f));
            c1.fm = c2.fm = ck.ffm;
            if (ck.route == 0) {
                g1 = 1.0f - bal; g2 = bal;
                filt_run(&v->f[0], &c1, A, n, M);
                for (i = 0; i < n; i++) B[i] = A[i];
                if (g2 > 0.0f) filt_run(&v->f[1], &c2, B, n, M);
            } else {
                g1 = bal < 0.5f ? 1.0f : 2.0f - 2.0f * bal;
                g2 = bal > 0.5f ? 1.0f : 2.0f * bal;
                if (!split)
                    for (i = 0; i < n; i++) B[i] = A[i];
                if (g1 > 0.0f) filt_run(&v->f[0], &c1, A, n, M);
                if (g2 > 0.0f) filt_run(&v->f[1], &c2, B, n, M);
            }
            p1 = ck.pan[0]; p2 = ck.pan[1];
            if (ck.route == 0)                 /* in series the second filter carries the first's sound: both pans move it */
                p2 = clampf(p1 + p2, -1.0f, 1.0f);
            l1 = g1 * (p1 > 0.0f ? 1.0f - p1 : 1.0f) * OUTG; r1 = g1 * (p1 < 0.0f ? 1.0f + p1 : 1.0f) * OUTG;
            l2 = g2 * (p2 > 0.0f ? 1.0f - p2 : 1.0f) * OUTG; r2 = g2 * (p2 < 0.0f ? 1.0f + p2 : 1.0f) * OUTG;
            if (g1 <= 0.0f) l1 = r1 = 0.0f;
            if (g2 <= 0.0f) l2 = r2 = 0.0f;
            for (i = 0; i < n; i++) {
                YL[i] = A[i] * l1 + B[i] * l2;
                YR[i] = A[i] * r1 + B[i] * r2;
            }
        }
    }
#endif
    /* the voice's own drive, the amplifier with its punch, the pan */
    if (ck.vsat > 0.0f) {
        float g = 1.0f + 5.0f * ck.vsat * ck.vsat, c = 1.0f / (1.0f + 1.2f * ck.vsat);
        for (i = 0; i < n; i++) {
            YL[i] = sat(YL[i] * g) * c;
            YR[i] = sat(YR[i] * g) * c;
        }
    }
    amp = v->ev[0] * (1.0f - ck.env[0].vel * (1.0f - v->vel)) * clampf(1.0f + d[D_AMP], 0.0f, 2.0f) * 0.5f;
    if (v->punch > 0.001f) {
        amp *= 1.0f + 1.5f * v->punch;
        v->punch *= fm_expf(-dt * 60.0f);
    }
    pan = clampf(d[D_PAN] + v->ufrac * ck.uwidth + ck.spread * ((vi & 1) ? 1.0f : -1.0f) * (0.4f + 0.2f * (float)(vi >> 1)),
                 -1.0f, 1.0f);
    pl = pan > 0.0f ? 1.0f - pan : 1.0f;
    pr = pan < 0.0f ? 1.0f + pan : 1.0f;
    {
        float a0 = v->amp, da = (amp - a0) / (float)n, l0 = v->pl, dl = (pl - l0) / (float)n, r0 = v->pr, dr = (pr - r0) / (float)n;
        for (i = 0; i < n; i++) {
            a0 += da; l0 += dl; r0 += dr;
            out[2 * i] += YL[i] * a0 * l0;
            out[2 * i + 1] += YR[i] * a0 * r0;
        }
    }
    v->amp = amp; v->pl = pl; v->pr = pr;
    if (v->es[0] == ES_IDLE)
        v->on = 0;
}

static uint32_t job_n;
#if FLAV_PRISM
static int vnb;
static void voc_analyze(uint32_t n);
#endif
static void voices_job(uint32_t core)
{
    float *out = bufv[core & 1];
    uint32_t i, c;
    int vi;
    for (i = 0; i < 2u * job_n; i++)
        out[i] = 0.0f;
    for (vi = 0; vi < NV; vi++) {
        voice_t *v = &vc[vi];
        int own = vi & 1;
#if FLAV_PRISM
        if (vi == NV - 2 && in_mode == IN_VOCODER)
            own = 1;                   /* the vocoder's synthesis is the first core's: the second takes a voice more */
#endif
        if (own != (int)(core & 1u) || !v->on) continue;
        for (c = 0; c < job_n; c += CH) {
            uint32_t len = job_n - c < CH ? job_n - c : CH;
            voice_chunk(v, out + 2 * c, (int)len, vi, c);
            if (!v->on) break;
        }
    }
#if FLAV_PRISM
    if ((core & 1u) && in_mode == IN_VOCODER && vnb)
        voc_analyze(job_n);            /* the vocoder's voice, beside the odd voices */
#endif
}

/* ============================================================ the notes === */
static float last_pitch = 60.0f;
static int8_t mstack[16];               /* mono: the keys held, last on top */
static int nstack;
static uint8_t sus_on, sus_note[128];

static int voice_pick(int note)
{
    int i, best = -1, lim = vlimit < vmax_load ? vlimit : vmax_load, cnt[2] = {0, 0};
    if (lim < 1) lim = 1;
    for (i = 0; i < NV; i++)
        if (vc[i].on && vc[i].note == note && !vc[i].kill) return i;   /* the same note: that voice again */
    for (i = 0; i < lim; i++)
        if (vc[i].on) cnt[i & 1]++;
    for (i = 0; i < lim; i++)          /* a free voice, on the core with less to do */
        if (!vc[i].on && (best < 0 || cnt[i & 1] < cnt[best & 1])) best = i;
    if (best >= 0) return best;
    for (i = 0; i < lim; i++)          /* the oldest released, else the oldest */
        if (!vc[i].gate && (best < 0 || vc[i].age < vc[best].age)) best = i;
    if (best >= 0) return best;
    for (i = 0; i < lim; i++)
        if (best < 0 || vc[i].age < vc[best].age) best = i;
    return best;
}

static int group_n(void)               /* the voices a mono note plays: one, or the unison stack */
{
    int n = ck.mode == VM_UNISON ? ck.stack : 1, lim = vlimit < vmax_load ? vlimit : vmax_load;
    if (n > lim) n = lim;
    return n < 1 ? 1 : n;
}

static void play_on(int note, int vel)
{
    if (ck.mode == VM_POLY) {
        int vi = voice_pick(note);
        float from = (ck.glide > 0.0f && ck.porta == 0) ? last_pitch : (float)note;
        vc[vi].ufrac = 0.0f;
        voice_start(&vc[vi], note, vel, vc[vi].on && ck.glide > 0.0f ? vc[vi].pitch : from);
        if (ck.glide > 0.0f && ck.porta == 1) vc[vi].pitch = (float)note;
    } else {
        int i, g = group_n(), legato = nstack > 0 && vc[0].on && vc[0].gate;
        for (i = 0; i < nstack; i++)
            if (mstack[i] == note) {
                for (; i < nstack - 1; i++) mstack[i] = mstack[i + 1];
                nstack--;
                break;
            }
        if (nstack < 16) mstack[nstack++] = (int8_t)note;
        for (i = 0; i < g; i++) {
            voice_t *v = &vc[i];
            v->ufrac = g > 1 ? 2.0f * (float)i / (float)(g - 1) - 1.0f : 0.0f;
            if (i & 1) v->ufrac = -v->ufrac;
            if (legato && ck.mode == VM_LEGATO && v->on) {
                v->note = (int8_t)note;
                v->target = (float)note;
                if (ck.glide <= 0.0f) v->pitch = (float)note;
            } else {
                float from = v->on ? v->pitch : last_pitch;
                if (ck.glide <= 0.0f || (ck.porta == 1 && !legato)) from = (float)note;
                voice_start(v, note, vel, from);
            }
        }
        for (i = g; i < NV; i++)
            if (vc[i].on) vc[i].kill = 1;
    }
    last_pitch = (float)note;
}

static void play_off(int note)
{
    int i, g;
    if (ck.mode == VM_POLY) {
        for (i = 0; i < NV; i++)
            if (vc[i].on && vc[i].gate && vc[i].note == note) voice_release(&vc[i]);
        return;
    }
    for (i = 0; i < nstack; i++)
        if (mstack[i] == note) {
            for (; i < nstack - 1; i++) mstack[i] = mstack[i + 1];
            nstack--;
            break;
        }
    if (vc[0].note != note) return;
    g = group_n();
    for (i = 0; i < g; i++) {
        voice_t *v = &vc[i];
        if (!v->on) continue;
        if (nstack > 0) {              /* back to the note still held */
            v->note = mstack[nstack - 1];
            v->target = (float)mstack[nstack - 1];
            if (ck.glide <= 0.0f) v->pitch = v->target;
        } else {
            voice_release(v);
        }
    }
}

/* ------------------------------------------------- the clock, arp, sequencer --- */
#define WRAP 192.0f
static float beats;                    /* the clock, in quarter notes (wraps at 192) */
static volatile uint8_t seq_run, seq_req, arp_clear_req;
static volatile int8_t seq_pos = -1;
static int seq_trans;
typedef struct {
    float next, grid, off_at;
    uint32_t idx;
    int sounding;
} stream_t;
static stream_t sqs, ar;
static uint32_t ext_last, ext_ticks_pend, ext_seen, tick_count, ext_beat_block;
static float ext_bpm = 120.0f;
static uint32_t blocks;
static volatile uint32_t midi_n;

/* the arpeggiator's notes: as pressed */
static int8_t arn[16], arv[16];
static int narp, arp_phys, arp_rnd_last = -1;

static int arp_on_now(void) { return P[AR_MODE] > 0; }

static void arp_add(int note, int vel)
{
    int i;
    if (P[AR_LATCH] && arp_phys == 0) narp = 0;   /* latched: a new chord replaces the old */
    arp_phys++;
    for (i = 0; i < narp; i++)
        if (arn[i] == note) return;
    if (narp < 16) {
        arn[narp] = (int8_t)note; arv[narp] = (int8_t)vel; narp++;
    }
    if (narp == 1 && !seq_run) {       /* the first note: the arp starts now */
        ar.grid = beats; ar.next = beats; ar.idx = 0;
    }
}
static void arp_del(int note)
{
    int i;
    if (arp_phys > 0) arp_phys--;
    if (P[AR_LATCH]) return;
    for (i = 0; i < narp; i++)
        if (arn[i] == note) {
            for (; i < narp - 1; i++) { arn[i] = arn[i + 1]; arv[i] = arv[i + 1]; }
            narp--;
            return;
        }
}

/* how each held key was played (0 not held, 1 a voice, 2 the arp), so its key-up goes the same way even when a
 * sound with another mode was loaded while it was held (0.3.1: the note left hanging) */
static uint8_t key_way[128];

/* a key's voices let go, whatever mode is on now: a voice still gated on this note that the mono stack
 * has not moved on, and not the arp's or the sequencer's own note */
static void key_release(int note)
{
    int i;
    if (ck.mode == VM_POLY)            /* a mono sound's key list kept no key a poly sound has let go */
        for (i = 0; i < nstack; i++)
            if (mstack[i] == note) {
                for (; i < nstack - 1; i++) mstack[i] = mstack[i + 1];
                nstack--;
                break;
            }
    play_off(note);
    if (note == sqs.sounding || note == ar.sounding) return;
    for (i = 0; i < NV; i++)
        if (vc[i].on && vc[i].gate && vc[i].note == note) voice_release(&vc[i]);
}

static void in_on(int note, int vel)
{
    if (note < 0 || note > 127) return;
    if (P[SQ_KEYS] && seq_run) { seq_trans = note - 60; return; }
    if (arp_on_now()) { key_way[note] = 2; arp_add(note, vel); return; }
    key_way[note] = 1;
    sus_note[note] = 0;
    play_on(note, vel);
}
static void in_off(int note)
{
    int way;
    if (note < 0 || note > 127) return;
    way = key_way[note];
    key_way[note] = 0;
    if (P[SQ_KEYS] && seq_run && way == 0) return;
    if (way == 2 || (way == 0 && arp_on_now())) {   /* played into the arp */
        if (arp_on_now()) arp_del(note);
        return;
    }
    if (sus_on) { sus_note[note] = 1; return; }
    key_release(note);
}

static float step_time(stream_t *s, float len, int swing)
{
    return s->grid + ((s->idx & 1u) ? (float)swing * 0.01f * len * 0.5f : 0.0f);
}

static void arp_step(void)
{
    int order[64], n = 0, i, o, oct = P[AR_OCT], rep = P[AR_REP] < 1 ? 1 : P[AR_REP], mode = P[AR_MODE];
    int8_t srt[16];
    if (narp == 0) return;
    for (i = 0; i < narp; i++) srt[i] = arn[i];
    if (mode != 5)                      /* ORDER keeps the order played; the rest go up */
        for (i = 1; i < narp; i++) {
            int8_t t = srt[i];
            int j = i - 1;
            while (j >= 0 && srt[j] > t) { srt[j + 1] = srt[j]; j--; }
            srt[j + 1] = t;
        }
    for (o = 0; o < oct; o++)
        for (i = 0; i < narp && n < 64; i++) order[n++] = srt[i] + 12 * o;
    if (mode == 6) {                    /* CHORD: all of them */
        for (i = 0; i < narp; i++) play_on(arn[i], arv[i]);
        ar.sounding = 1000;
        return;
    }
    {
        uint32_t k = ar.idx / (uint32_t)rep, len = (uint32_t)n;
        int pick;
        if (mode == 2) pick = order[n - 1 - (int)(k % len)];
        else if (mode == 3) {
            uint32_t per = len > 1 ? 2u * len - 2u : 1u, p = k % per;
            pick = order[p < len ? p : per - p];
        } else if (mode == 4) {
            if (ar.idx % (uint32_t)rep == 0 || arp_rnd_last < 0) arp_rnd_last = (int)(hash32(k * 2654435761u + blocks) % len);
            pick = order[arp_rnd_last];
        } else pick = order[k % len];
        play_on(pick, arv[0] > 0 ? arv[0] : 100);
        ar.sounding = pick;
    }
}
static void arp_end(void)
{
    int i;
    if (ar.sounding == 1000) { for (i = 0; i < narp; i++) play_off(arn[i]); }
    else if (ar.sounding >= 0) play_off(ar.sounding);
    ar.sounding = -1;
}

static void seq_end(void)
{
    if (sqs.sounding >= 0) play_off(sqs.sounding);
    sqs.sounding = -1;
}

static void clock_run(uint32_t n)
{
    float db;
    int ext = P[SQ_CLOCK] == 0 && ext_seen && (blocks - ext_last) * 256u < 22050u;
    if (ext) {
        db = (float)ext_ticks_pend * (1.0f / 24.0f);
        bpm_now = ext_bpm;
    } else {
        bpm_now = (float)P[SQ_BPM];
        db = (float)n * bpm_now * (1.0f / 60.0f) * ISR;
    }
    ext_ticks_pend = 0;
    beats += db;
    if (beats >= WRAP) {
        beats -= WRAP;
        sqs.next -= WRAP; sqs.grid -= WRAP; sqs.off_at -= WRAP;
        ar.next -= WRAP; ar.grid -= WRAP; ar.off_at -= WRAP;
    }
    /* the sequencer */
    if (seq_req != seq_run) {
        seq_run = seq_req;
        seq_end();
        if (seq_run) { sqs.grid = beats; sqs.next = beats; sqs.idx = 0; seq_trans = 0; ar.grid = beats; ar.next = beats; ar.idx = 0; }
        else seq_pos = -1;
    }
    if (seq_run) {
        float len = DIVB[P[SQ_RATE] < 1 ? 1 : P[SQ_RATE]];
        int L = P[SQ_LEN] < 1 ? 1 : P[SQ_LEN];
        if (sqs.sounding >= 0 && beats >= sqs.off_at) seq_end();
        while (beats >= sqs.next) {
            int st = (int)(sqs.idx % (uint32_t)L), note = eng_seq[st];
            seq_end();
            seq_pos = (int8_t)st;
            if (note) {
                note += P[SQ_TRANS] + seq_trans;
                if (note >= 0 && note < 128) { play_on(note, 100); sqs.sounding = note; }
            }
            sqs.off_at = sqs.next + len * (float)P[SQ_GATE] * 0.01f;
            sqs.idx++;
            sqs.grid += len;
            sqs.next = step_time(&sqs, len, P[SQ_SWING]);
        }
    }
    /* the arpeggiator */
    if (arp_clear_req) { arp_clear_req = 0; narp = 0; arp_phys = 0; arp_end(); }
    if (arp_on_now()) {
        float len = DIVB[P[AR_RATE] < 1 ? 1 : P[AR_RATE]];
        if (ar.sounding != -1 && beats >= ar.off_at) arp_end();
        if (narp == 0) { ar.grid = beats; ar.next = beats; ar.idx = 0; }
        while (narp > 0 && beats >= ar.next) {
            arp_end();
            arp_step();
            ar.off_at = ar.next + len * (float)P[AR_GATE] * 0.01f;
            ar.idx++;
            ar.grid += len;
            ar.next = step_time(&ar, len, P[AR_SWING]);
        }
    } else if (narp || ar.sounding != -1) {
        arp_end();
        narp = 0; arp_phys = 0;
    }
}

/* ------------------------------------------------------------- MIDI and keys --- */
#define QN 64
static volatile uint8_t qh, qt;
static int16_t qnote[QN], qval[QN];    /* a key: note, velocity (0 up); pressure: note | 0x100, value */

void eng_key(int note, int vel)
{
    uint8_t h = qh;
    if ((uint8_t)((h + 1) & (QN - 1)) == qt) return;
    qnote[h] = (int16_t)note; qval[h] = (int16_t)vel;
    qh = (uint8_t)((h + 1) & (QN - 1));
}
void eng_press(int note, int p) { eng_key(note | 0x100, p); }

static void press_note(int note, float p)
{
    int i;
    for (i = 0; i < NV; i++)
        if (vc[i].on && vc[i].gate && vc[i].note == note) vc[i].press = p;
}

static float modw, chpress, bendv;
static void midi_read(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        if (st != 0xF8u && st != 0xFEu) midi_n++;
        switch (st & 0xF0u) {
        case 0x90u: if (d2) in_on((int)d1, (int)d2); else in_off((int)d1); break;
        case 0x80u: in_off((int)d1); break;
        case 0xA0u: press_note((int)d1, (float)d2 / 127.0f); break;
        case 0xD0u: chpress = (float)d1 / 127.0f; break;
        case 0xE0u: bendv = ((float)(d1 | d2 << 7) - 8192.0f) / 8192.0f; break;
        case 0xB0u:
            if (d1 == 1u) modw = (float)d2 / 127.0f;
            else if (d1 == 64u) {
                sus_on = d2 >= 64u;
                if (!sus_on) {
                    int i;
                    for (i = 0; i < 128; i++)
                        if (sus_note[i]) { sus_note[i] = 0; key_release(i); }
                }
            } else if (d1 >= 20u && d1 <= 23u) eng_p[MAC1 + (d1 - 20u)] = (int16_t)((d2 * 100u + 63u) / 127u);
            else if (d1 == 74u) eng_p[MAIN_CUT] = (int16_t)d2;
            else if (d1 == 71u) eng_p[MAIN_RES] = (int16_t)((d2 * 100u + 63u) / 127u);
            else if (d1 == 123u || d1 == 120u) eng_panic();
            break;
        case 0xF0u:
            if (st == 0xF8u) {
                if (ext_seen && (tick_count % 24u) == 0u) {   /* a beat of ticks: the tempo from how long it took */
                    uint32_t gap = blocks - ext_beat_block;
                    if (gap > 2u && gap < 400u) {
                        float b = 60.0f / ((float)gap * 256.0f * ISR);
                        ext_bpm = ext_bpm > 0.0f ? ext_bpm + (b - ext_bpm) * 0.5f : b;
                    }
                    ext_beat_block = blocks;
                }
                ext_last = blocks; ext_seen = 1; ext_ticks_pend++; tick_count++;
            } else if (st == 0xFAu) { beats = 0.0f; tick_count = 0; seq_req = 1; seq_run = 0; }
            else if (st == 0xFBu) seq_req = 1;
            else if (st == 0xFCu) seq_req = 0;
            break;
        }
    }
}

static void keys_read(void)
{
    while (qt != qh) {
        uint8_t t = qt;
        int note = qnote[t], val = qval[t];
        qt = (uint8_t)((t + 1) & (QN - 1));
        if (note & 0x100) press_note(note & 0x7F, (float)val / 127.0f);
        else if (val) in_on(note, val);
        else in_off(note);
    }
}

/* ============================================================= the effects === */
#define CHN 2048
#define DLN 16384                      /* the delay, at half rate: 0.74 s */
#define PREN 2048
static float chl[CHN] PLAT_POOL, chr_[CHN] PLAT_POOL;
static int16_t dll[DLN] PLAT_POOL, dlr[DLN] PLAT_POOL;
static const uint16_t RVL[4] = {1117, 1277, 1423, 1597};
static float rv0[1117] PLAT_POOL, rv1[1277] PLAT_POOL, rv2[1423] PLAT_POOL, rv3[1597] PLAT_POOL;
static float rva[347] PLAT_POOL, rvb[113] PLAT_POOL;
static int16_t pre[PREN] PLAT_POOL;
static struct {
    uint32_t chw, dlw, rvw[4], apa, apb, prw;
    float chph, chph2, dlt, dyl, dyr, dpl, dpr, dinacc_l, dinacc_r, dtl, dtr, dhl, dhr, duck;
    float rlp[4], rhp, rhx;
    float dhxl, dhyl, dhxr, dhyr, dsl, dsr, dhold_l, dhold_r, dcnt, dcx[2], dcy[2];
    float lol, lor, hil, hir, comp, chhp_l, chhp_r, chx_l, chx_r, rmix;
    int half;
    float vol;
} fx;

static inline float hp1(float x, float *xs, float *ys, float a)   /* a one-pole high-pass */
{
    float y = a * (*ys + x - *xs);
    *xs = x; *ys = y;
    return y;
}

static void effects(float *b, uint32_t n)
{
    uint32_t i;
    /* distortion */
    int dt = P[DS_TYPE];
    float dd = pf(DS_DRIVE), dg = 1.0f + 30.0f * dd * dd, dm = pf(DS_MIX), dtone = 0.05f + 0.95f * pf(DS_TONE) * pf(DS_TONE);
    float bias = pf(DS_BIAS) * 0.5f, dout = pf(DS_OUT) * 1.4f;
    /* chorus */
    int chm = P[CH_MODE];
    float cm = pf(CH_MIX), crate = 0.05f * fm_exp2f(pf(CH_RATE) * 7.0f) * ISR, cdep = pf(CH_DEPTH) * 0.006f * SR;
    float cbase = (0.003f + pf(CH_TIME) * 0.025f) * SR, cfb = pf(CH_FB) * 0.8f, csp = pf(CH_SPREAD) * 0.5f;
    if (chm == 2) {                    /* FLANGER: a short line, more feedback */
        cbase = (0.0004f + pf(CH_TIME) * 0.005f) * SR; cdep = pf(CH_DEPTH) * 0.0035f * SR; cfb = pf(CH_FB) * 0.92f;
        crate *= 0.25f;
    } else if (chm == 1) {             /* ENSEMBLE: three taps, a slow and a quick wobble */
        cbase = (0.006f + pf(CH_TIME) * 0.012f) * SR; cdep = pf(CH_DEPTH) * 0.003f * SR;
    }
    float clow = 1.0f - pf(CH_LOW) * pf(CH_LOW) * 0.3f;
    /* delay */
    float dmix = pf(DL_MIX), dfb = pf(DL_FB) * 0.95f, dton = 0.05f + 0.9f * pf(DL_TONE) * pf(DL_TONE), dping = pf(DL_PING);
    float dlow = 1.0f - pf(DL_LOW) * pf(DL_LOW) * 0.3f, dduck = pf(DL_DUCK);
    float dsec = P[DL_SYNC] > 0 ? 60.0f / bpm_now * DIVB[P[DL_SYNC]] : 0.01f * fm_exp2f(pf(DL_TIME) * 6.2f);
    float dtgt = clampf(dsec * SR * 0.5f, 4.0f, (float)(DLN - 4));
    /* reverb */
    float rmix = pf(RV_MIX), rg = 0.70f + 0.29f * pf(RV_SIZE), rdamp = 0.05f + 0.9f * (1.0f - pf(RV_DAMP)) * (1.0f - pf(RV_DAMP));
    float rw = pf(RV_WIDTH), rlow = 1.0f - pf(RV_LOW) * pf(RV_LOW) * 0.3f;
    uint32_t rpre = (uint32_t)(pf(RV_PRE) * 0.045f * SR) + 1u;
    /* master */
    float lo = pf(MS_LOW), hi = pf(MS_HIGH), wid = (float)P[MS_WIDTH] * 0.01f, cmp = pf(MS_COMP);
    float glo = fm_exp2f(lo * 2.0f) - 1.0f, ghi = fm_exp2f(hi * 2.0f) - 1.0f;
    float vol2 = P[V_VOLUME] <= 0 ? 0.0f : 0.512f * fm_exp2f((float)(P[V_VOLUME] - 80) * 0.0996578f);   /* 80 = 0 dB, 100 = +12 dB */
    int doch = cm > 0.0f, dodl = dmix > 0.0f, dorv = rmix > 0.0f;
    if (rpre >= PREN) rpre = PREN - 1u;
    for (i = 0; i < n; i++) {
        float l = b[2 * i], r = b[2 * i + 1];
        if (dt) {                      /* SOFT, HARD, FOLD, BITS, RATE */
            float xl = l * dg + bias, xr = r * dg + bias, yl, yr;
            switch (dt) {
            case 1: yl = sat(xl); yr = sat(xr); break;
            case 2: yl = clampf(xl, -1.0f, 1.0f); yr = clampf(xr, -1.0f, 1.0f); break;
            case 3: {
                float t = (xl + 1.0f) * 0.25f; t -= (float)fl(t); yl = 4.0f * fm_fabsf(t - 0.5f) - 1.0f;
                t = (xr + 1.0f) * 0.25f; t -= (float)fl(t); yr = 4.0f * fm_fabsf(t - 0.5f) - 1.0f;
                break;
            }
            case 4: {
                float q = fm_exp2f(1.0f + (1.0f - dd) * 11.0f);
                yl = (float)fl(clampf(l + bias, -1.5f, 1.5f) * q + 0.5f) / q;
                yr = (float)fl(clampf(r + bias, -1.5f, 1.5f) * q + 0.5f) / q;
                break;
            }
            default:
                fx.dcnt += 1.0f;
                if (fx.dcnt >= 1.0f + dd * 40.0f) { fx.dcnt = 0.0f; fx.dhold_l = l; fx.dhold_r = r; }
                yl = fx.dhold_l; yr = fx.dhold_r;
            }
            yl = hp1(yl, &fx.dcx[0], &fx.dcy[0], 0.9993f);
            yr = hp1(yr, &fx.dcx[1], &fx.dcy[1], 0.9993f);
            fx.dsl += (yl - fx.dsl) * dtone; fx.dsr += (yr - fx.dsr) * dtone;
            l += (fx.dsl * dout - l) * dm;
            r += (fx.dsr * dout - r) * dm;
        }
        if (doch) {                    /* chorus: two modulated taps */
            float pl, pr, yl, yr, fr;
            int il, ir;
            uint32_t w = fx.chw;
            fx.chph += crate;
            if (fx.chph >= 1.0f) fx.chph -= 1.0f;
            pl = cbase + cdep * (0.5f + 0.5f * fm_sin_turns(fx.chph));
            pr = fx.chph + csp; if (pr >= 1.0f) pr -= 1.0f;
            pr = cbase + cdep * (0.5f + 0.5f * fm_sin_turns(pr));
            il = (int)pl; fr = pl - (float)il;
            yl = chl[(w - (uint32_t)il) & (CHN - 1)] * (1.0f - fr) + chl[(w - (uint32_t)il - 1u) & (CHN - 1)] * fr;
            ir = (int)pr; fr = pr - (float)ir;
            yr = chr_[(w - (uint32_t)ir) & (CHN - 1)] * (1.0f - fr) + chr_[(w - (uint32_t)ir - 1u) & (CHN - 1)] * fr;
            if (chm == 1) {            /* the ensemble's other taps: a third and two thirds round, and a fast shimmer */
                float q, p2, p3, sh = 0.12f * cdep * fm_sin_turns(fx.chph2);
                int j;
                p2 = fx.chph + 0.3333f; if (p2 >= 1.0f) p2 -= 1.0f;
                p3 = fx.chph + 0.6667f; if (p3 >= 1.0f) p3 -= 1.0f;
                q = cbase + cdep * (0.5f + 0.5f * fm_sin_turns(p2)) + sh; j = (int)q; fr = q - (float)j;
                yl = (yl + chr_[(w - (uint32_t)j) & (CHN - 1)] * (1.0f - fr) + chr_[(w - (uint32_t)j - 1u) & (CHN - 1)] * fr) * 0.6f;
                q = cbase + cdep * (0.5f + 0.5f * fm_sin_turns(p3)) - sh; j = (int)q; fr = q - (float)j;
                yr = (yr + chl[(w - (uint32_t)j) & (CHN - 1)] * (1.0f - fr) + chl[(w - (uint32_t)j - 1u) & (CHN - 1)] * fr) * 0.6f;
                fx.chph2 += crate * 9.0f; if (fx.chph2 >= 1.0f) fx.chph2 -= 1.0f;
            }
            chl[w] = l + yl * cfb; chr_[w] = r + yr * cfb;
            fx.chw = (w + 1u) & (CHN - 1);
            yl = hp1(yl, &fx.chx_l, &fx.chhp_l, clow);
            yr = hp1(yr, &fx.chx_r, &fx.chhp_r, clow);
            l += (yl - l) * cm * 0.7f;
            r += (yr - r) * cm * 0.7f;
        }
        if (dodl || fx.dyl != 0.0f) {  /* delay: a ping-pong line at half rate */
            float in = (l + r) * 0.5f, yl, yr;
            fx.duck += (fm_fabsf(in) - fx.duck) * 0.002f;
            fx.dinacc_l += in;
            if (fx.half ^= 1) {
                float pos, fr, ol, or_;
                uint32_t ip, w = fx.dlw;
                fx.dlt += (dtgt - fx.dlt) * 0.0005f;
                pos = fx.dlt; ip = (uint32_t)pos; fr = pos - (float)ip;
                ol = ((float)dll[(w - ip) & (DLN - 1)] * (1.0f - fr) + (float)dll[(w - ip - 1u) & (DLN - 1)] * fr) * (1.0f / 16384.0f);
                or_ = ((float)dlr[(w - ip) & (DLN - 1)] * (1.0f - fr) + (float)dlr[(w - ip - 1u) & (DLN - 1)] * fr) * (1.0f / 16384.0f);
                fx.dtl += (ol - fx.dtl) * dton; fx.dtr += (or_ - fx.dtr) * dton;
                ol = fx.dtl; or_ = fx.dtr;
                {
                    float ii = fx.dinacc_l * 0.5f;
                    float wl = ii + dfb * ((1.0f - dping) * ol + dping * or_);
                    float wr = (1.0f - dping) * ii + dfb * ((1.0f - dping) * or_ + dping * ol);
                    wl = clampf(wl, -1.99f, 1.99f); wr = clampf(wr, -1.99f, 1.99f);
                    dll[w] = (int16_t)(wl * 16384.0f); dlr[w] = (int16_t)(wr * 16384.0f);
                }
                fx.dlw = (w + 1u) & (DLN - 1);
                fx.dinacc_l = 0.0f;
                fx.dpl = fx.dyl; fx.dpr = fx.dyr;
                fx.dyl = hp1(ol, &fx.dhxl, &fx.dhyl, dlow);
                fx.dyr = hp1(or_, &fx.dhxr, &fx.dhyr, dlow);
                if (!dodl && fm_fabsf(fx.dyl) < 1e-5f && fm_fabsf(fx.dyr) < 1e-5f) fx.dyl = fx.dyr = 0.0f;
                yl = (fx.dpl + fx.dyl) * 0.5f; yr = (fx.dpr + fx.dyr) * 0.5f;
            } else {
                yl = fx.dyl; yr = fx.dyr;
            }
            {
                float dk = 1.0f - dduck * clampf(fx.duck * 6.0f, 0.0f, 1.0f);
                l += yl * dmix * dk; r += yr * dmix * dk;
            }
        }
        if (dorv || fx.rmix > 0.0f) {  /* reverb: a predelay, two allpasses, four lines through a Hadamard mix */
            float in = (l + r) * 0.5f, x, a, y0, y1, y2, y3, h0, h1, h2, h3;
            uint32_t pw = fx.prw;
            pre[pw] = (int16_t)(clampf(in, -1.99f, 1.99f) * 16384.0f);
            x = (float)pre[(pw - rpre) & (PREN - 1)] * (1.0f / 16384.0f);
            fx.prw = (pw + 1u) & (PREN - 1);
            x = hp1(x, &fx.rhx, &fx.rhp, rlow);
            a = rva[fx.apa]; rva[fx.apa] = x + a * 0.6f; x = a - x * 0.6f; if (++fx.apa >= 347u) fx.apa = 0;
            a = rvb[fx.apb]; rvb[fx.apb] = x + a * 0.6f; x = a - x * 0.6f; if (++fx.apb >= 113u) fx.apb = 0;
            y0 = rv0[fx.rvw[0]]; y1 = rv1[fx.rvw[1]]; y2 = rv2[fx.rvw[2]]; y3 = rv3[fx.rvw[3]];
            fx.rlp[0] += (y0 - fx.rlp[0]) * rdamp; fx.rlp[1] += (y1 - fx.rlp[1]) * rdamp;
            fx.rlp[2] += (y2 - fx.rlp[2]) * rdamp; fx.rlp[3] += (y3 - fx.rlp[3]) * rdamp;
            h0 = fx.rlp[0] + fx.rlp[1]; h1 = fx.rlp[0] - fx.rlp[1]; h2 = fx.rlp[2] + fx.rlp[3]; h3 = fx.rlp[2] - fx.rlp[3];
            rv0[fx.rvw[0]] = fm_flush((h0 + h2) * 0.5f * rg + x);
            rv1[fx.rvw[1]] = fm_flush((h1 + h3) * 0.5f * rg);
            rv2[fx.rvw[2]] = fm_flush((h0 - h2) * 0.5f * rg + x);
            rv3[fx.rvw[3]] = fm_flush((h1 - h3) * 0.5f * rg);
            if (++fx.rvw[0] >= RVL[0]) fx.rvw[0] = 0;
            if (++fx.rvw[1] >= RVL[1]) fx.rvw[1] = 0;
            if (++fx.rvw[2] >= RVL[2]) fx.rvw[2] = 0;
            if (++fx.rvw[3] >= RVL[3]) fx.rvw[3] = 0;
            {
                float ol = y0 + y2 * 0.7f, or_ = y1 + y3 * 0.7f, m = (ol + or_) * 0.5f, sd = (ol - or_) * 0.5f * rw;
                fx.rmix += (rmix - fx.rmix) * 0.001f;
                l += (m + sd) * fx.rmix * 0.6f;
                r += (m - sd) * fx.rmix * 0.6f;
            }
        }
        /* master: the shelves, the width, a compressor, the volume, a soft clip */
        if (glo != 0.0f || ghi != 0.0f) {
            fx.lol += (l - fx.lol) * 0.028f; fx.lor += (r - fx.lor) * 0.028f;
            fx.hil += (l - fx.hil) * 0.35f; fx.hir += (r - fx.hir) * 0.35f;
            l += fx.lol * glo + (l - fx.hil) * ghi;
            r += fx.lor * glo + (r - fx.hir) * ghi;
        }
        if (wid != 1.0f) {
            float m = (l + r) * 0.5f, sd = (l - r) * 0.5f * wid;
            l = m + sd; r = m - sd;
        }
        if (cmp > 0.0f) {
            float pk = fm_maxf(fm_fabsf(l), fm_fabsf(r)), th = 1.0f - 0.85f * cmp, gain;
            fx.comp += (pk - fx.comp) * (pk > fx.comp ? 0.01f : 0.0002f);
            gain = fx.comp > th ? (th + (fx.comp - th) * 0.25f) / fx.comp : 1.0f;
            gain *= 1.0f + cmp * 1.5f;
            l *= gain; r *= gain;
        }
        fx.vol += (vol2 - fx.vol) * 0.002f;
        b[2 * i] = sat(l * fx.vol * 1.125f);
        b[2 * i + 1] = sat(r * fx.vol * 1.125f);
    }
}

/* ============================================================ the USB input === */
static struct {
    float l1, l2, h1, h2, lx1, lx2;    /* the low cut's and high cut's one-poles */
    float gdet, gate, env;             /* the gate's detector and gain; the envelope (the matrix's INPUT) */
} ins;

void eng_input(const float *lr, uint32_t n) { (void)n; in_ptr = lr; }

/* PITCH: the block's input into the follower's ring (n 0: none came) */
static void in_pitch(uint32_t n, uint32_t blk)
{
    const float a = 0.15f;                     /* two one-poles at about 1.1 kHz: no fold-over at 11 kHz */
    uint32_t i;
    (void)blk;
    for (i = 0; i < n; i++) {
        pfw.lp1 += (inb[i] - pfw.lp1) * a;
        pfw.lp2 += (pfw.lp1 - pfw.lp2) * a;
        if (++pfw.sub >= 4u) { pfw.sub = 0; pfw.ring[pfw.w++ & (PF_N - 1u)] = pfw.lp2; }
    }
    pfw.lp1 = fm_flush(pfw.lp1); pfw.lp2 = fm_flush(pfw.lp2);
    pfw.level = ins.env;
}

/* SAMPLE: RECORD turned on arms it; the input passing the gate (or -40 dB) starts it */
static void in_record(uint32_t n, float thr)
{
    uint32_t i, per = sm.q ? 4u : 2u;
    if (!P[IN_REC]) {                          /* RECORD turned off: a recording stops where it is, an arming ends */
        if (sm.state == 2) { sm.len = sm.w; sm.ver++; }
        sm.state = 0;
        sm.done = 0;
        return;
    }
    if (sm.done) return;                       /* finished: waits for the app to turn RECORD off */
    if (sm.state == 0) { sm.state = 1; sm.q = (uint8_t)(P[IN_QUAL] != 0); sm.quiet = 0; }
    if (thr < 0.01f) thr = 0.01f;
    for (i = 0; i < n; i++) {
        float s = inb[i];
        if (sm.state == 1) {
            if (fm_fabsf(s) < thr) continue;
            sm.state = 2; sm.w = 0; sm.acc = 0.0f; sm.accn = 0; sm.quiet = 0; sm.len = 0; sm.pk = 0;
        }
        sm.acc += s;
        if (++sm.accn < per) continue;
        s = sm.acc / (float)per;
        sm.acc = 0.0f; sm.accn = 0;
        smp[sm.w] = (int16_t)(clampf(s, -1.0f, 1.0f) * 32767.0f);
        {   int32_t a = smp[sm.w] < 0 ? -smp[sm.w] : smp[sm.w]; if (a > sm.pk) sm.pk = a; }
        sm.w++;
        sm.quiet = fm_fabsf(s) < thr * 0.5f ? sm.quiet + per : 0u;
        if (sm.w >= SMP_N || (sm.quiet > 26460u && sm.w > 4410u / per * 2u)) {   /* full, or 0.6 s of quiet */
            if (sm.quiet > 4410u) sm.w -= (sm.quiet - 4410u) / per;              /* the quiet tail off, 0.1 s kept */
            sm.len = sm.w;
            sm.state = 0;
            sm.done = 1;
            sm.ver++;
            return;
        }
    }
    if (sm.state == 2 && n) sm.ver++;
}

/* the input, ready for the block: mono, its level, the low and high cuts, the gate; the envelope a chunk at a time.
 * No input (or USB IN OFF): silence, the envelope falling. */
static void in_prepare(uint32_t n)
{
    const float *x = in_ptr;
    uint32_t i, c;
    float g = fm_exp2f((float)(P[IN_LEVEL] - 50) * 0.08f);     /* -24 .. +24 dB, 50 as sent */
    float al = 0.0f, ah = 0.0f, thr = 0.0f;
    float rel = fm_exp2f(-(float)P[IN_FOLLOW] * 0.0664f);      /* the envelope's fall: 1 s .. 10 ms */
    float ea = 1.0f - fm_expf(-(float)CH * ISR / 0.003f), er = 1.0f - fm_expf(-(float)CH * ISR / rel);
    in_ptr = 0;
    in_mode = P[IN_MODE];
    if (in_mode < 0 || in_mode >= IN_NMODE) in_mode = IN_OFF;
    in_have = x != 0 && in_mode >= IN_FX;
    if (!x || in_mode == IN_OFF) {
        for (i = 0; i < n; i++)
            inb[i] = 0.0f;
    } else {
        if (P[IN_LOW] > 0) al = fm_expf(-FM_TWO_PI * 20.0f * fm_exp2f((float)P[IN_LOW] * 0.07f) * ISR);
        if (P[IN_HIGH] > 0) ah = fm_expf(-FM_TWO_PI * 20000.0f * fm_exp2f(-(float)P[IN_HIGH] * 0.05f) * ISR);
        if (P[IN_GATE] > 0) thr = fm_db2lin(-66.0f + (float)P[IN_GATE] * 0.5f);
        for (i = 0; i < n; i++) {
            float s = (x[2 * i] + x[2 * i + 1]) * 0.5f * g;
            if (al > 0.0f) {                   /* low cut: two one-pole high-passes, 12 dB an octave */
                float y = al * (ins.l1 + s - ins.lx1);
                ins.lx1 = s; ins.l1 = y;
                s = al * (ins.l2 + y - ins.lx2);
                ins.lx2 = y; ins.l2 = s;
            }
            if (ah > 0.0f) {                   /* high cut: two one-pole low-passes */
                ins.h1 = s + (ins.h1 - s) * ah;
                ins.h2 = ins.h1 + (ins.h2 - ins.h1) * ah;
                s = ins.h2;
            }
            if (thr > 0.0f) {                  /* the gate: opens in 1 ms, closes over 80 ms */
                float a = fm_fabsf(s);
                ins.gdet = a > ins.gdet ? a : ins.gdet * 0.9995f;
                ins.gate += ((ins.gdet > thr ? 1.0f : 0.0f) - ins.gate) * (ins.gdet > thr ? 0.02f : 0.0003f);
                s *= ins.gate;
            }
            inb[i] = s;
        }
        ins.l1 = fm_flush(ins.l1); ins.l2 = fm_flush(ins.l2); ins.h1 = fm_flush(ins.h1); ins.h2 = fm_flush(ins.h2);
    }
    if (in_mode == IN_PITCH) in_pitch(x ? n : 0u, n);
    else pfw.ok = 0;
    if (in_mode == IN_SAMPLE) in_record(x ? n : 0u, thr);
    else if (sm.state) {                       /* the mode turned away: a recording keeps what it has */
        if (sm.state == 2) { sm.len = sm.w; sm.ver++; }
        sm.state = 0;
        sm.done = 1;
    }
    for (c = 0; c < n; c += CH) {              /* the envelope: a chunk's peak, rising in 3 ms, falling by FOLLOW */
        uint32_t e = c + CH < n ? c + CH : n;
        float pk = 0.0f, t;
        in_envc[c / CH] = ins.env;
        for (i = c; i < e; i++)
            pk = fm_maxf(pk, fm_fabsf(inb[i]));
        t = clampf(pk * 2.5f, 0.0f, 1.0f);
        ins.env += (t - ins.env) * (t > ins.env ? ea : er);
    }
    in_envc[(n + CH - 1) / CH] = ins.env;
}

#if FLAV_PRISM
/* ---------------------------------------------------------- the vocoder --- */
/* The voice (the USB input) is split into bands, 8, 12 or 16, from 120 Hz to 7.5 kHz; each band's level follows the
 * voice; the synth (all the voices, before the effects) is split into the same bands and each is played at its band's
 * level. The analysis runs on the second core, with the odd voices; the synthesis on the first, after them. */
#define VB 16
typedef struct { float b0, a1, a2; } bpc_t;    /* a band-pass, 0 dB at its centre (b1 0, b2 -b0) */
static bpc_t vbp[VB];
static float vsa[VB][4], vss[VB][4];   /* the voice's and the synth's filters: two band-passes in series each */
static float venv[VB][256 / CH + 1];   /* each band's level at each chunk's end ([0]: the last block's) */
static float vlast[VB];
static float vsib[256], vsibs[4];      /* the voice's hiss (the sibilants, above ~5 kHz) */
/* vnb (above): the bands set up (0: none yet) */
static float vcar;                     /* the synth's level: the carrier's noise follows it */
static uint32_t vrng = 0x9E3779B9u;

static void voc_setup(int nb)
{
    float lo = 120.0f, r = fm_exp2f(fm_log2f(7500.0f / lo) / (float)(nb - 1));
    float q = fm_sqrtf(r) / (r - 1.0f) * 1.1f;     /* (two in series: neighbours meet near -6 dB) */
    int k, j;
    for (k = 0; k < nb; k++) {
        float w = FM_TWO_PI * lo * fm_exp2f(fm_log2f(r) * (float)k) * ISR, al = fm_sinf(w) / (2.0f * q), a0 = 1.0f + al;
        vbp[k].b0 = al / a0;
        vbp[k].a1 = -2.0f * fm_cosf(w) / a0;
        vbp[k].a2 = (1.0f - al) / a0;
        for (j = 0; j < 4; j++)
            vsa[k][j] = vss[k][j] = 0.0f;
        vlast[k] = 0.0f;
    }
    vnb = nb;
}

/* the second core: the voice's bands' levels, a chunk at a time */
static void voc_analyze(uint32_t n)
{
    float ar = 1.0f - fm_expf(-(float)CH * ISR / (0.005f * fm_exp2f((float)P[VC_RESP] * 0.0532f)));   /* 5 .. 200 ms */
    float aa = 1.0f - fm_expf(-(float)CH * ISR / 0.0015f);
    int k;
    uint32_t c, i, j;
    for (k = 0; k < vnb; k++) {
        const float b0 = vbp[k].b0, a1 = vbp[k].a1, a2 = vbp[k].a2;
        float s1 = vsa[k][0], s2 = vsa[k][1], s3 = vsa[k][2], s4 = vsa[k][3], e = vlast[k];
        venv[k][0] = e;
        for (c = 0, j = 1; c < n; c += CH, j++) {
            uint32_t end = c + CH < n ? c + CH : n;
            float acc = 0.0f;
            for (i = c; i < end; i++) {
                float x = inb[i], y = b0 * x + s1, z;
                s1 = s2 - a1 * y; s2 = -b0 * x - a2 * y;
                z = b0 * y + s3;
                s3 = s4 - a1 * z; s4 = -b0 * y - a2 * z;
                acc += fm_fabsf(z);
            }
            acc *= 1.5708f / (float)(end - c);        /* the mean of |a sine| to its peak */
            e += (acc - e) * (acc > e ? aa : ar);
            venv[k][j] = e;
        }
        vsa[k][0] = fm_flush(s1); vsa[k][1] = fm_flush(s2); vsa[k][2] = fm_flush(s3); vsa[k][3] = fm_flush(s4);
        vlast[k] = fm_flush(e);
    }
    {   /* the sibilants: the voice above ~5 kHz (two one-pole high-passes) */
        const float a = 0.48f;                 /* exp(-2 pi 5000 / 44100) */
        float x1 = vsibs[0], y1 = vsibs[1], x2 = vsibs[2], y2 = vsibs[3];
        for (i = 0; i < n; i++) {
            float x = inb[i], y = a * (y1 + x - x1);
            x1 = x; y1 = y;
            x = a * (y2 + y - x2);
            x2 = y; y2 = x;
            vsib[i] = x;
        }
        vsibs[0] = x1; vsibs[1] = fm_flush(y1); vsibs[2] = x2; vsibs[3] = fm_flush(y2);
    }
}

/* the first core: the synth (b, both cores' voices) through the bands at the voice's levels; VOC MIX of it, the rest the
 * synth as it was; the sibilants on top */
#define VOC_GAIN 10.5f
static void voc_synth(float *b, uint32_t n)
{
    float car[256], vl[256], vr[256];
    float mix = pf(VC_MIX), sib = pf(VC_SIBIL), nz = pf(VC_NOISE), emph = pf(VC_EMPH) * 3.0f, wid = pf(VC_WIDTH);
    int k, nb = vnb, sh = P[VC_SHIFT];
    uint32_t i, c, j;
    if (nb < 2) return;
    sh = sh * nb / 16 + (sh > 0 && sh * nb % 16 ? 1 : 0) - (sh < 0 && (-sh) * nb % 16 ? 1 : 0);   /* in bands of this count */
    for (i = 0; i < n; i++) {
        float m = (b[2 * i] + b[2 * i + 1]) * 0.5f, a = fm_fabsf(m);
        vcar = a > vcar ? vcar + (a - vcar) * 0.01f : vcar * 0.9997f;   /* the synth's level: the noise follows it */
        vrng = vrng * 1664525u + 1013904223u;
        car[i] = m + nz * vcar * 1.5f * ((float)(int32_t)vrng * (1.0f / 2147483648.0f));
        vl[i] = vr[i] = 0.0f;
    }
    for (k = 0; k < nb; k++) {
        int src = k - sh;
        const float b0 = vbp[k].b0, a1 = vbp[k].a1, a2 = vbp[k].a2;
        float s1 = vss[k][0], s2 = vss[k][1], s3 = vss[k][2], s4 = vss[k][3];
        float g = VOC_GAIN * (1.0f + emph * (float)k / (float)(nb - 1)), gl = g, gr = g;
        if (k & 1) gl *= 1.0f - wid; else gr *= 1.0f - wid;     /* WIDTH: the odd bands right, the even left */
        for (c = 0, j = 0; c < n; c += CH, j++) {
            uint32_t end = c + CH < n ? c + CH : n;
            float e0 = 0.0f, de = 0.0f;
            if (src >= 0 && src < nb) {
                e0 = venv[src][j];
                de = (venv[src][j + 1] - e0) / (float)(end - c);
            }
            for (i = c; i < end; i++) {
                float x = car[i], y = b0 * x + s1, z;
                s1 = s2 - a1 * y; s2 = -b0 * x - a2 * y;
                z = b0 * y + s3;
                s3 = s4 - a1 * z; s4 = -b0 * y - a2 * z;
                e0 += de;
                z *= e0;
                vl[i] += z * gl;
                vr[i] += z * gr;
            }
        }
        vss[k][0] = fm_flush(s1); vss[k][1] = fm_flush(s2); vss[k][2] = fm_flush(s3); vss[k][3] = fm_flush(s4);
    }
    sib *= 1.6f;
    for (i = 0; i < n; i++) {
        float d = 1.0f - mix, s = vsib[i] * sib;
        b[2 * i] = b[2 * i] * d + vl[i] * mix + s;
        b[2 * i + 1] = b[2 * i + 1] * d + vr[i] * mix + s;
    }
}
#endif

/* ============================================================== the render === */
static int two_cores;
static float gain_now;

void eng_init(void)
{
    int i;
    for (i = 0; i < NPARAM; i++)
        eng_p[i] = eng_pdef[i];
    for (i = 0; i < NPARAM; i++)
        P[i] = eng_p[i];
    for (i = 0; i < NV; i++) {
        int o;
        vc[i].note = -1;
        for (o = 0; o < NO; o++)         /* each voice a little off, as analog voices are (SLOP sets how much) */
            vc[i].slp_p[o] = ((float)(hash32((uint32_t)(i * 31 + o * 7 + 11)) >> 8) * (1.0f / 8388608.0f) - 1.0f) * 0.15f;
        vc[i].slp_c = ((float)(hash32((uint32_t)(i * 131 + 5)) >> 8) * (1.0f / 8388608.0f) - 1.0f) * 4.0f;
#if FLAV_PRISM
        vc[i].f[0].buf = combbuf[i][0];
        vc[i].f[1].buf = combbuf[i][1];
#endif
    }
    sqs.sounding = ar.sounding = -1;
    memset(&sm, 0, sizeof sm);         /* no take until app.c puts the kept one back */
    fx.dlt = 1000.0f;
    cook();
    if (plat_cpu2_set(1) == 0)
        two_cores = 1;
}

void eng_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
    float gain = (float)master_q12 * (1.0f / 4096.0f) * 8300000.0f, *b0 = bufv[0], *b1 = bufv[1];
    int on2;
    if (n > 256u) n = 256u;
    for (i = 0; i < NPARAM; i++)
        P[i] = eng_p[i];
    ck.modw = modw; ck.press = chpress; ck.bendv = bendv;
    cook();
    midi_read();
    keys_read();
    clock_run(n);
    for (i = 0; i < 3; i++) {          /* the free LFOs' phase */
        gl_ph[i] += ck.lfo[i].rate * (float)n * ISR;
        gl_ph[i] -= (float)fl(gl_ph[i]);
    }
    in_prepare(n);
#if FLAV_PRISM
    if (in_mode == IN_VOCODER) {
        int nb = P[VC_BANDS] <= 0 ? 8 : P[VC_BANDS] == 1 ? 12 : 16;
        if (nb != vnb) voc_setup(nb);
    }
#endif
    job_n = n;
    on2 = two_cores && plat_cpu2_on() && plat_cpu2_run(voices_job, 1u);
    voices_job(0u);
    if (!on2) voices_job(1u);
    else if (plat_cpu2_wait() != 0) voices_job(1u);
    for (i = 0; i < 2u * n; i++)
        b0[i] += b1[i];
#if FLAV_PRISM
    if (in_mode == IN_VOCODER && vnb)
        voc_synth(b0, n);
#endif
    if (in_have && in_mode == IN_FX) { /* USB IN on FX: the computer's audio into the effects, at IN PAN */
        float pn = pf(IN_PAN), l = pn > 0.0f ? 1.0f - pn : 1.0f, r = pn < 0.0f ? 1.0f + pn : 1.0f;
        for (i = 0; i < n; i++) {
            b0[2 * i] += inb[i] * l;
            b0[2 * i + 1] += inb[i] * r;
        }
    }
    effects(b0, n);
    for (i = 0; i < n; i++) {
        gain_now += (gain - gain_now) * 0.004f;
        lr[2 * i] = (int32_t)(b0[2 * i] * gain_now);
        lr[2 * i + 1] = (int32_t)(b0[2 * i + 1] * gain_now);
    }
    {   /* the output's peak for the screen's meters: every 8th frame is plenty for a meter (32 looks a block) */
        float pl = out_pk[0], pr = out_pk[1];
        for (i = 0; i < n; i += 8u) {
            float a = fm_fabsf(b0[2 * i]), b = fm_fabsf(b0[2 * i + 1]);
            if (a > pl) pl = a;
            if (b > pr) pr = b;
        }
        out_pk[0] = pl; out_pk[1] = pr;
    }
    blocks++;
}

void eng_panic(void)
{
    int i;
    for (i = 0; i < NV; i++) {
        vc[i].on = 0; vc[i].gate = 0; vc[i].amp = 0.0f;
        vc[i].es[0] = vc[i].es[1] = vc[i].es[2] = ES_IDLE;
        vc[i].ev[0] = vc[i].ev[1] = vc[i].ev[2] = 0.0f;
    }
    nstack = 0; narp = 0; arp_phys = 0;
    for (i = 0; i < 128; i++) key_way[i] = 0;
    sqs.sounding = ar.sounding = -1;
    for (i = 0; i < 128; i++) sus_note[i] = 0;
    sus_on = 0;
}

void eng_seq_play(int on) { seq_req = (uint8_t)(on != 0); }
int eng_seq_playing(void) { return seq_run; }
int eng_seq_pos(void) { return seq_run ? seq_pos : -1; }
int eng_arp_on(void) { return eng_p[AR_MODE] > 0; }
void eng_arp_clear(void) { arp_clear_req = 1; }
int eng_arp_held(void) { return arp_on_now() && narp > 0; }
int eng_voices(void)
{
    int i, c = 0;
    for (i = 0; i < NV; i++) c += vc[i].on;
    return c;
}
void eng_limit(int n) { vmax_load = n < 1 ? 1 : n > NV ? NV : n; }
void eng_shed(void)
{
    int i, best = -1;
    for (i = 0; i < NV; i++)
        if (vc[i].on && !vc[i].kill && (best < 0 || (!vc[i].gate && vc[best].gate) ||
                                       (vc[i].gate == vc[best].gate && vc[i].age < vc[best].age)))
            best = i;
    if (best >= 0) vc[best].kill = 1;
}
float eng_bpm(void) { return bpm_now; }
float eng_div_beats(int div) { return DIVB[div < 0 ? 0 : div % 15]; }
int eng_ext_clock(void) { return P[SQ_CLOCK] == 0 && ext_seen && (blocks - ext_last) * 256u < 22050u; }
uint32_t eng_midi_count(void) { return midi_n; }
float eng_wave(int o, float sh, float pw, float p)
{
    wav_t w;
#if !FLAV_PRISM
    (void)o;
    wav_set(&w, clampf(sh, 0.0f, 1.0f), clampf(pw, 0.0f, 1.0f));
#else
    (void)pw;
    wav_set(&w, eng_p[o == 0 ? O1_WAVE : o == 1 ? O2_WAVE : O3_WAVE], clampf(sh, 0.0f, 1.0f));
#endif
    p -= (float)fl(p);
    return wval(&w, p);
}

/* the screen's look at the voices and effects (main loop). Reads only: what the render stored, a few samples of the
 * delay and reverb lines. Torn reads while the render writes are harmless to a picture. */
int eng_follow(float *note, float *level)
{
    enum { WN = 256, TMIN = 10, TMAX = 201 };
    static float x[WN + TMAX], d[TMAX + 1];
    uint32_t w = pfw.w, i;
    int t, best = -1;
    float sum = 0.0f;
    *level = pfw.level;
    if (eng_p[IN_MODE] != IN_PITCH || pfw.level < 0.02f) { pfw.ok = 0; *note = pfw.note; return 0; }
    for (i = 0; i < WN + TMAX; i++)            /* the newest 41 ms, copied before the render writes over it */
        x[i] = pfw.ring[(w - (WN + TMAX) + i) & (PF_N - 1u)];
    d[0] = 1.0f;
    for (t = 1; t <= TMAX; t++) {              /* the difference at each lag, normalised by its running mean */
        float a = 0.0f;
        int j;
        for (j = 0; j < WN; j++) { float e = x[j] - x[j + t]; a += e * e; }
        sum += a;
        d[t] = sum > 0.0f ? a * (float)t / sum : 1.0f;
    }
    for (t = TMIN; t < TMAX; t++)              /* the first dip under 0.15, followed to its bottom */
        if (d[t] < 0.15f) {
            while (t + 1 < TMAX && d[t + 1] < d[t]) t++;
            best = t;
            break;
        }
    if (best < 0) { pfw.ok = 0; *note = pfw.note; return 0; }
    {
        float a = d[best - 1], b = d[best], c = d[best + 1], den = a - 2.0f * b + c;
        float lag = (float)best + (den > 0.0f ? 0.5f * (a - c) / den : 0.0f);
        pfw.note = 69.0f + 12.0f * fm_log2f(SR * 0.25f / lag * (1.0f / 440.0f));
    }
    pfw.ok = 1;
    *note = pfw.note;
    return 1;
}
int eng_sample_done(void) { return sm.done; }
/* the take as it stands, for keeping it in the flash (main loop); busy: armed or recording */
int16_t *eng_sample_buf(uint32_t *cap, uint32_t *len, uint8_t *q, int32_t *pk, uint32_t *ver, int *busy)
{
    *cap = SMP_N; *len = sm.len; *q = sm.q; *pk = sm.pk; *ver = sm.ver; *busy = sm.state != 0;
    return smp;
}
/* a take put back from the flash at power-on (the frames already in eng_sample_buf's buffer) */
void eng_sample_set(uint32_t len, uint8_t q, int32_t pk)
{
    if (len > SMP_N) len = SMP_N;
    sm.state = 0; sm.done = 0; sm.len = sm.w = len; sm.q = q ? 1u : 0u; sm.pk = pk; sm.ver++;
}
void eng_sample_peaks(uint8_t *pk, int n, uint32_t upto)
{
    int k;
    float g = smp_gain();
    if (upto > SMP_N) upto = SMP_N;
    for (k = 0; k < n; k++) {
        uint32_t a = upto * (uint32_t)k / (uint32_t)n, b = upto * (uint32_t)(k + 1) / (uint32_t)n, j;
        int m = 0;
        for (j = a; j < b; j += 4u) { int x = smp[j] < 0 ? -smp[j] : smp[j]; if (x > m) m = x; }
        m = (int)((float)m * g) >> 7;
        pk[k] = (uint8_t)(m > 255 ? 255 : m);
    }
}

void eng_watch(eng_watch_t *w)
{
    int i, best = -1, bestg = -1;
    uint32_t ab = 0, abg = 0;
    w->nv = 0;
    for (i = 0; i < NV; i++) {
        const voice_t *v = &vc[i];
        eng_wv_t *o = &w->v[i];
        int k;
        o->on = v->on; o->gate = v->gate; o->note = v->note; o->age = v->age;
        for (k = 0; k < 3; k++) {
            o->stage[k] = v->es[k]; o->env[k] = v->ev[k]; o->lfo[k] = v->lsm[k]; o->lph[k] = v->lph[k];
        }
        o->cut[0] = v->cut[0]; o->cut[1] = v->cut[1];
        o->det = v->ufrac * ck.udet;
        o->pan = v->pl + v->pr > 0.0f ? (v->pr - v->pl) / (v->pr + v->pl) : 0.0f;
        o->vel = v->vel;
        o->spos = sm.len ? v->sph / (float)sm.len : 1.0f;
        if (!v->on) continue;
        w->nv++;
        if (best < 0 || v->age - ab < 0x80000000u) { best = i; ab = v->age; }
        if (v->gate && (bestg < 0 || v->age - abg < 0x80000000u)) { bestg = i; abg = v->age; }
    }
    w->focus = bestg >= 0 ? bestg : best;
    w->smp_state = sm.state; w->smp_q = sm.q; w->smp_len = sm.len; w->smp_w = sm.w; w->smp_cap = SMP_N;
    w->smp_ver = sm.ver;
    w->fol_ok = pfw.ok; w->fol_note = pfw.note; w->fol_level = pfw.level;
    for (i = 0; i < NDST; i++) w->d[i] = 0.0f;
    for (i = 0; i < NSRC; i++) w->src[i] = 0.0f;
    if (w->focus >= 0) {
        const voice_t *v = &vc[w->focus];
        for (i = 0; i < NDST; i++) w->d[i] = v->dmod[i];
        for (i = 0; i < 3; i++) {
            w->src[S_ENV1 + i] = v->ev[i] * (1.0f - ck.env[i].vel * (1.0f - v->vel));
            w->src[S_LFO1 + i] = v->lsm[i];
        }
        w->src[S_VEL] = v->vel;
        w->src[S_NOTE] = ((float)v->note - 60.0f) * (1.0f / 60.0f);
        w->src[S_PRESS] = v->press > ck.press ? v->press : ck.press;
        w->src[S_RAND] = v->rnd;
    }
    w->src[S_MODW] = ck.modw;
    w->src[S_BEND] = ck.bendv;
    for (i = 0; i < 4; i++) w->src[S_MAC1 + i] = ck.mac[i];
    w->src[S_IN] = ins.env;
    w->out[0] = out_pk[0]; w->out[1] = out_pk[1];
    out_pk[0] = out_pk[1] = 0.0f;
    w->in = ins.env;
    for (i = 0; i < 3; i++) w->glph[i] = gl_ph[i];
    w->chph = fx.chph;
    w->dl_sec = fx.dlt * (2.0f * ISR);
    {   /* the delay line, newest first: 32 slices of 512 samples (half rate), 16 looks each */
        uint32_t wp = fx.dlw, s, k;
        for (s = 0; s < 32u; s++) {
            int32_t m = 0;
            for (k = 0; k < 16u; k++) {
                uint32_t at = (wp - 1u - s * (DLN / 32u) - k * (DLN / 512u)) & (DLN - 1);
                int32_t a = dll[at] < 0 ? -dll[at] : dll[at], b = dlr[at] < 0 ? -dlr[at] : dlr[at];
                if (a > m) m = a;
                if (b > m) m = b;
            }
            w->dl[s] = (float)m * (1.0f / 16384.0f);
        }
    }
    {
        float a = 0.0f;
        for (i = 0; i < 8; i++) a += fm_fabsf(rv0[(fx.rvw[0] + (uint32_t)i * 131u) % 1117u]) + fm_fabsf(rv3[(fx.rvw[3] + (uint32_t)i * 197u) % 1597u]);
        w->rv = a * (1.0f / 16.0f);
    }
    w->arp_note = ar.sounding == 1000 ? -1 : ar.sounding;
    w->narp = narp;
    for (i = 0; i < 16; i++) w->arp[i] = i < narp ? arn[i] : -1;
}

float eng_shape(int o, float p)
{
    wav_t w;
#if !FLAV_PRISM
    int b = o ? O2_SHAPE : O1_SHAPE;
    wav_set(&w, (float)eng_p[b] * 0.01f, (float)eng_p[b + 1] * 0.01f);
#else
    int b = o == 0 ? O1_WAVE : o == 1 ? O2_WAVE : O3_WAVE;
    wav_set(&w, eng_p[b], (float)eng_p[b + 1] * 0.01f);
#endif
    p -= (float)fl(p);
    return wval(&w, p);
}
