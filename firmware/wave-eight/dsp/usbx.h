/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * usbx.h: what an FM-1 synth can do with the computer's USB audio besides hearing it. Written for WAVE EIGHT 0.4 and
 * meant to be shared as it is with PRISM and NEBULA (the same file in each app's dsp/). Header-only: the includer
 * owns every state and buffer, so nothing here takes RAM that the app didn't ask for.
 *
 *   ux_follow   the input's loudness, 0..1-ish: a fast attack, a release the caller sets
 *   ux_pitch    the input's pitch: YIN (de Cheveigne and Kawahara, 2002) on the input at a quarter rate (11025 Hz),
 *               50 Hz .. 1.2 kHz, with a confidence; a median of three against octave slips
 *   ux_grab     a few seconds of the input: 8-bit mu-law at half rate (22050 Hz) in a buffer the caller gives;
 *               armed, it starts on the next sound over a threshold (or at once) and stops when full or told
 *   ux_period   one cycle's length at a point of the grab (for turning it into wavetable frames)
 *
 * The input these take is mono, -1..1 at the computer's full scale, after the app's own level, low cut and gate. */
#pragma once
#include <stdint.h>
#include "fastmath.h"

/* ---------------------------------------------------------------- mu-law --- */
/* G.711 mu-law: 8 bits, 14 bits of range. The decode table is the caller's (ux_ulaw_init fills it) */
static inline uint8_t ux_ulaw_enc(float x)
{
    int s = (int)(x * 32124.0f), sign = 0, e, m;
    if (s < 0) { s = -s; sign = 0x80; }
    if (s > 32635) s = 32635;
    s += 132;
    for (e = 7; e > 0 && !(s & (0x80 << e)); e--)
        ;
    m = (s >> (e + 3)) & 15;
    return (uint8_t)~(sign | (e << 4) | m);
}
static inline void ux_ulaw_init(float *tab)   /* 256 floats, -1..1 */
{
    int u;
    for (u = 0; u < 256; u++) {
        int b = ~u & 0xFF, e = (b >> 4) & 7, m = b & 15, s = (((m << 3) + 132) << e) - 132;
        tab[u] = (float)(b & 0x80 ? -s : s) * (1.0f / 32124.0f);
    }
}

/* --------------------------------------------------------------- follower --- */
typedef struct { float env; } ux_follow_t;
/* rel: the release per sample, 0..1 (1 - exp(-1 / (seconds * 44100))); returns the level after the block */
static inline float ux_follow(ux_follow_t *f, const float *x, uint32_t n, float rel)
{
    uint32_t i;
    float e = f->env;
    for (i = 0; i < n; i++) {
        float a = fm_fabsf(x[i]);
        if (a > e) e += (a - e) * 0.25f;
        else e += (a - e) * rel;
    }
    f->env = fm_flush(e);
    return e;
}

/* ------------------------------------------------------------------ pitch --- */
#define UX_PRATE 11025.0f              /* the tracker's rate: the input at a quarter */
#define UX_PR 512u                     /* its ring (a power of two) */
#define UX_PW 224                      /* YIN's window */
#define UX_TMIN 9                      /* 1225 Hz */
#define UX_TMAX 220                    /* 50 Hz */
typedef struct {
    float ring[UX_PR];
    uint32_t w;                        /* samples written (wraps the ring) */
    float lp1, lp2;                    /* the decimator's low-pass */
    int dec;
    float hz, conf;                    /* the last estimate (hz 0: none) */
    float med[3];
    int nmed;
    float d[UX_TMAX + 2];
} ux_pitch_t;

/* the input in: low-passed (two poles at about 2.4 kHz) and kept every fourth sample */
static inline void ux_pitch_feed(ux_pitch_t *p, const float *x, uint32_t n)
{
    uint32_t i;
    float a = p->lp1, b = p->lp2;
    for (i = 0; i < n; i++) {
        a += (x[i] - a) * 0.29f;
        b += (a - b) * 0.29f;
        if (++p->dec >= 4) {
            p->dec = 0;
            p->ring[p->w & (UX_PR - 1u)] = b;
            p->w++;
        }
    }
    p->lp1 = fm_flush(a);
    p->lp2 = fm_flush(b);
}

/* an estimate from the latest window: the pitch in Hz (0: no clear pitch), p->conf 0..1. About 50,000
 * multiply-adds: the caller runs it every few blocks (WAVE EIGHT: every third, 17 ms) */
static inline float ux_pitch_run(ux_pitch_t *p)
{
    float x[UX_PW + UX_TMAX], sum = 0.0f, best = 2.0f, t;
    uint32_t base = p->w - (uint32_t)(UX_PW + UX_TMAX);
    int i, tau, bt = -1;
    if (p->w < (uint32_t)(UX_PW + UX_TMAX)) return 0.0f;
    for (i = 0; i < UX_PW + UX_TMAX; i++)
        x[i] = p->ring[(base + (uint32_t)i) & (UX_PR - 1u)];
    {
        float e = 0.0f;                /* too quiet to say */
        for (i = 0; i < UX_PW; i++) e += x[i] * x[i];
        if (e < (float)UX_PW * 1e-7f) { p->conf = 0.0f; p->hz = 0.0f; return 0.0f; }
    }
    p->d[0] = 1.0f;
    for (tau = 1; tau <= UX_TMAX; tau++) {   /* the difference, then normalised by its running mean */
        float s = 0.0f;
        const float *y = x + tau;
        for (i = 0; i < UX_PW; i++) {
            float q = x[i] - y[i];
            s += q * q;
        }
        sum += s;
        p->d[tau] = sum > 0.0f ? s * (float)tau / sum : 1.0f;
    }
    for (tau = UX_TMIN; tau <= UX_TMAX; tau++) {   /* the first dip under the threshold, to its bottom */
        if (p->d[tau] < 0.15f) {
            while (tau < UX_TMAX && p->d[tau + 1] < p->d[tau]) tau++;
            bt = tau;
            break;
        }
        if (p->d[tau] < best) { best = p->d[tau]; bt = tau; }
    }
    if (bt < 0) return 0.0f;
    best = p->d[bt];
    t = (float)bt;
    if (bt > UX_TMIN && bt < UX_TMAX) {      /* the bottom between the samples */
        float a = p->d[bt - 1], b = p->d[bt], c = p->d[bt + 1], den = a - 2.0f * b + c;
        if (den > 1e-9f) t += 0.5f * (a - c) / den;
    }
    p->conf = best < 1.0f ? 1.0f - best : 0.0f;
    if (best > 0.35f) { p->hz = 0.0f; return 0.0f; }
    p->hz = UX_PRATE / t;
    p->med[p->nmed++ % 3] = p->hz;           /* the middle of the last three: one octave slip doesn't show */
    if (p->nmed >= 3) {
        float a = p->med[0], b = p->med[1], c = p->med[2];
        float m = a > b ? (b > c ? b : (a > c ? c : a)) : (a > c ? a : (b > c ? c : b));
        return m;
    }
    return p->hz;
}

/* ------------------------------------------------------------------- grab --- */
#define UX_GRATE 22050.0f              /* the grab's rate: the input at half */
enum { UX_IDLE, UX_ARMED, UX_REC };
typedef struct {
    uint8_t *buf;                      /* mu-law, cap bytes, the caller's */
    uint32_t cap, len, want;           /* its size; what is in it; how much a grab takes (<= cap) */
    float peak, half;                  /* the loudest sample of the grab; the half-rate pair's first */
    uint8_t state, odd;
    volatile uint32_t version;         /* +1 when a grab finishes (the tables made from it are out of date) */
} ux_grab_t;

static inline void ux_grab_arm(ux_grab_t *g, uint32_t want)
{
    g->want = want < g->cap ? want : g->cap;
    g->state = UX_ARMED;
}
static inline void ux_grab_stop(ux_grab_t *g)
{
    if (g->state == UX_REC && g->len > 0u) g->version++;
    g->state = UX_IDLE;
}
/* the block in: armed, it starts when lvl passes thr (thr <= 0: at once); recording, it stops when full */
static inline void ux_grab_feed(ux_grab_t *g, const float *x, uint32_t n, float lvl, float thr)
{
    uint32_t i;
    if (g->state == UX_ARMED && (thr <= 0.0f || lvl > thr)) {
        g->state = UX_REC;
        g->len = 0u;
        g->peak = 0.0f;
        g->odd = 0;
    }
    if (g->state != UX_REC) return;
    for (i = 0; i < n; i++) {
        if (!g->odd) { g->half = x[i]; g->odd = 1; continue; }
        g->odd = 0;
        {
            float s = (g->half + x[i]) * 0.5f, a = fm_fabsf(s);
            if (a > g->peak) g->peak = a;
            g->buf[g->len++] = ux_ulaw_enc(s);
        }
        if (g->len >= g->want) { g->state = UX_IDLE; g->version++; return; }
    }
}
/* the grab at pos (samples at UX_GRATE, 0 .. len-1), between samples; tab: the mu-law table */
static inline float ux_grab_at(const ux_grab_t *g, const float *tab, float pos)
{
    int32_t i = (int32_t)pos;
    float f = pos - (float)i, a, b;
    if (i < 0 || (uint32_t)i + 1u >= g->len) return 0.0f;
    a = tab[g->buf[i]];
    b = tab[g->buf[i + 1]];
    return a + (b - a) * f;
}

/* one cycle's length (in grab samples, 22 .. 441: 1 kHz .. 50 Hz) starting near at, 0 if no clear one. scratch:
 * 442 floats. About 200,000 multiply-adds */
static inline int ux_period(const ux_grab_t *g, const float *tab, uint32_t at, float *scratch)
{
    enum { W = 384, T0 = 22, T1 = 441 };
    float sum = 0.0f, best = 2.0f;
    int tau, i, bt = 0;
    if (at + (uint32_t)(W + T1) >= g->len) return 0;
    scratch[0] = 1.0f;
    for (tau = 1; tau <= T1; tau++) {
        float s = 0.0f;
        for (i = 0; i < W; i += 2) {   /* every other sample: plenty for a cycle's length */
            float q = tab[g->buf[at + (uint32_t)i]] - tab[g->buf[at + (uint32_t)(i + tau)]];
            s += q * q;
        }
        sum += s;
        scratch[tau] = sum > 0.0f ? s * (float)tau / sum : 1.0f;
    }
    for (tau = T0; tau <= T1; tau++) {
        if (scratch[tau] < 0.2f) {
            while (tau < T1 && scratch[tau + 1] < scratch[tau]) tau++;
            return tau;
        }
        if (scratch[tau] < best) { best = scratch[tau]; bt = tau; }
    }
    return best < 0.4f ? bt : 0;
}
