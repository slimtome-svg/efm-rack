/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * viz: the moving pictures on an FM-1 synth's screen, shared by NEBULA, PRISM, WAVE EIGHT and PROTECTOR. Part of the app's unity
 * build (fm1-base's gfx.c in scope: cv_rect, cv_line, cv_text, the fonts): #include "viz/viz.c" in app.c.
 *
 * Plain numbers in, pixels out, into the band being drawn (cv_begin .. cv_blit); the colours are the app's (viz_pal).
 * Nothing here touches the audio: the app hands it what the engine already worked out (an envelope's level, an LFO's
 * phase, a filter's cutoff as it runs), so a picture costs the main loop's time, never the render's.
 *
 * The lag meter (viz_lag_*) times a control's turn to its picture being sent, and a frame's drawing: the app shows the
 * numbers (NEBULA and PRISM: hold SEL, the footer). */
#pragma once

typedef struct {
    uint16_t bg, ink, dim, faint;      /* the display: its light, the ink, the dim ink, the faint ink */
} viz_pal_t;
static viz_pal_t viz_pal;

static inline int32_t viz_clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float viz_clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* a dot: r 0 one pixel, 1 a 3 x 3 cross-cut square, 2 a 5 x 5 round one */
static void viz_dot(int32_t x, int32_t y, int r, uint16_t c)
{
    if (r <= 0) { cv_rect(x, y, 1, 1, c); return; }
    if (r == 1) { cv_rect(x - 1, y, 3, 1, c); cv_rect(x, y - 1, 1, 3, c); cv_rect(x - 1, y - 1, 3, 3, c); return; }
    cv_rect(x - 1, y - 2, 3, 5, c);
    cv_rect(x - 2, y - 1, 5, 3, c);
}

/* a ring around a dot, to lift it off a line of the same ink */
static void viz_mark(int32_t x, int32_t y, uint16_t c)
{
    viz_dot(x, y, 2, viz_pal.bg);
    cv_rect(x - 2, y - 3, 5, 1, c); cv_rect(x - 2, y + 3, 5, 1, c);
    cv_rect(x - 3, y - 2, 1, 5, c); cv_rect(x + 3, y - 2, 1, 5, c);
    viz_dot(x, y, 1, c);
}

/* a curve: f(ctx, t) for t 0..1 gives -1..1, drawn w px wide from x0 about the line ym, amp px each way. step: px a
 * point (2 is smooth and quick). thick: a second line under it, the display's lit edge */
static void viz_curve(int32_t x0, int32_t ym, int32_t w, int32_t amp, int32_t step, float (*f)(void *, float), void *ctx,
                      uint16_t c, int thick)
{
    int32_t i, n = w / step, px = 0, py = 0;
    for (i = 0; i <= n; i++) {
        float v = viz_clampf(f(ctx, (float)i / (float)n), -1.2f, 1.2f);
        int32_t x = x0 + i * step, y = ym - (int32_t)(v * (float)amp);
        if (i) {
            cv_line(px, py, x, y, c);
            if (thick) cv_line(px, py + 1, x, y + 1, c);
        }
        px = x; py = y;
    }
}

/* a peak 0..1 as a meter's fill: -48 dB to 0 dB, roughly the way the ear hears it */
static float viz_db01(float pk)
{
    float db;
    if (pk <= 0.004f) return 0.0f;
    db = 6.0206f * fm_log2f(pk);       /* 20 log10 */
    return viz_clampf((db + 48.0f) * (1.0f / 48.0f), 0.0f, 1.0f);
}

/* a meter that falls back slowly: the value now and the one kept (call once a frame) */
typedef struct { float v, hold; uint8_t hold_n; } viz_meter_t;
static float viz_meter_feed(viz_meter_t *m, float pk)
{
    float x = viz_db01(pk);
    m->v = x > m->v ? x : m->v - 0.04f;            /* about 1.2 s from the top to nothing at 30 frames a second */
    if (m->v < 0.0f) m->v = 0.0f;
    if (x >= m->hold) { m->hold = x; m->hold_n = 30; }
    else if (m->hold_n) m->hold_n--;
    else m->hold -= 0.02f;
    if (m->hold < 0.0f) m->hold = 0.0f;
    return m->v;
}

/* a vertical meter of segments, bottom up: x, the top, w x h; the last segment bright when it clips */
static void viz_vmeter(int32_t x, int32_t y, int32_t w, int32_t h, const viz_meter_t *m, int clip)
{
    int32_t n = h / 3, i, lit = (int32_t)(m->v * (float)n + 0.5f), hold = (int32_t)(m->hold * (float)n);
    for (i = 0; i < n; i++) {
        int32_t yy = y + h - 3 - i * 3;
        uint16_t c = i < lit ? viz_pal.ink : viz_pal.faint;
        if (i == n - 1 && clip) c = viz_pal.ink;
        if (i == hold && hold > 0 && i >= lit) c = viz_pal.dim;
        cv_rect(x, yy, w, 2, c);
    }
}

/* a history of a level, a value a frame, drawn as a strip of bars right to left (newest at the right) */
#define VIZ_HIST 106
typedef struct { uint8_t v[VIZ_HIST]; uint8_t at; } viz_hist_t;
static void viz_hist_push(viz_hist_t *h, float v01)
{
    h->at = (uint8_t)((h->at + 1u) % VIZ_HIST);
    h->v[h->at] = (uint8_t)(viz_clampf(v01, 0.0f, 1.0f) * 255.0f);
}
static void viz_hist_draw(const viz_hist_t *h, int32_t x0, int32_t yb, int32_t hh, uint16_t c)
{
    int32_t i;
    for (i = 0; i < VIZ_HIST; i++) {
        int32_t k = (h->at + VIZ_HIST - i) % VIZ_HIST, v = h->v[k] * hh / 255;
        int32_t x = x0 + (VIZ_HIST - 1 - i) * 2;
        if (v > 0) cv_rect(x, yb - v, 2, v, i == 0 ? viz_pal.ink : c);
        else cv_rect(x, yb - 1, 1, 1, viz_pal.faint);
    }
}

/* ------------------------------------------------------------- envelopes --- */
/* an envelope as the points of its corners: x, y of each, and the stage the line from the point before belongs to
 * (VIZ_E_*: the app's engine numbers its stages its own way and says which is which) */
enum { VIZ_E_NONE, VIZ_E_DLY, VIZ_E_ATK, VIZ_E_DEC, VIZ_E_SLP, VIZ_E_SUS, VIZ_E_REL };
typedef struct {
    int32_t x[8], y[8];
    uint8_t st[8];
    int n;
    int32_t ytop, ybot;                /* level 1 and level 0 */
} viz_env_t;

static void viz_env_line(const viz_env_t *e, uint16_t c)
{
    int i;
    for (i = 1; i < e->n; i++)
        cv_line(e->x[i - 1], e->y[i - 1], e->x[i], e->y[i], c);
}

/* where a voice is on the drawn envelope: its stage, its level 0..1, how far through the sustain (0..1, it holds) */
static int viz_env_where(const viz_env_t *e, int stage, float level, int32_t *ox, int32_t *oy)
{
    int i;
    float yl = (float)e->ybot - level * (float)(e->ybot - e->ytop);
    for (i = 1; i < e->n; i++) {
        if (e->st[i] != stage) continue;
        {
            float y0 = (float)e->y[i - 1], y1 = (float)e->y[i], f;
            if (stage == VIZ_E_SUS || stage == VIZ_E_DLY || y0 == y1) f = 0.5f;   /* held: the middle of its line */
            else f = viz_clampf((yl - y0) / (y1 - y0), 0.0f, 1.0f);
            *ox = e->x[i - 1] + (int32_t)(f * (float)(e->x[i] - e->x[i - 1]));
            *oy = stage == VIZ_E_SUS || stage == VIZ_E_DLY ? e->y[i] : (int32_t)yl;
            return 1;
        }
    }
    return 0;
}

/* --------------------------------------------------------------- filters --- */
/* a filter's response, roughly: its class, its slope, the cutoff 0..1 (live), the resonance 0..1; x0, w; ym its 0 dB.
 * ghost: drawn faint, dotted (the knob's setting under the moving curve) */
enum { VIZ_F_FLAT, VIZ_F_LP, VIZ_F_HP, VIZ_F_BP, VIZ_F_NOTCH, VIZ_F_PEAK, VIZ_F_COMB, VIZ_F_VOWEL, VIZ_F_PHASER };
static float viz_resp_at(int cls, float slope, float cut, float q, float x)
{
    float r = (x - cut) * 10.0f, pk = q * 2.5f * fm_expf(-r * r * 4.0f);
    switch (cls) {
    case VIZ_F_LP: return (r < 0.0f ? 0.0f : -r * slope) + pk;
    case VIZ_F_HP: return (r > 0.0f ? 0.0f : r * slope) + pk;
    case VIZ_F_BP: return -fm_fabsf(r) * 0.8f * slope + pk;
    case VIZ_F_NOTCH: return -2.5f * fm_expf(-r * r * 6.0f) * (1.0f - q * 0.7f);
    case VIZ_F_PEAK: return pk + 0.8f * fm_expf(-r * r * 4.0f);
    case VIZ_F_COMB: { float c = fm_cosf(x * 40.0f / (0.2f + cut)); return (slope > 0.0f ? c : -c) * (0.4f + 1.6f * q); }
    case VIZ_F_VOWEL: {
        float a = (x - cut * 0.5f - 0.1f) * 14.0f, b2 = (x - cut * 0.3f - 0.45f) * 14.0f;
        return 1.5f * fm_expf(-a * a) + fm_expf(-b2 * b2) - 1.5f + q;
    }
    case VIZ_F_PHASER: { float a = (x - cut) * 12.0f, b2 = (x - cut * 1.6f) * 12.0f;
        return -2.0f * q * (fm_expf(-a * a) + fm_expf(-b2 * b2)); }
    default: return 0.0f;
    }
}
static void viz_resp(int cls, float slope, float cut, float q, int32_t x0, int32_t w, int32_t ym, int ghost)
{
    int32_t i, n = w / 2, px = 0, py = 0;
    cut = viz_clampf(cut, 0.0f, 1.05f);
    for (i = 0; i <= n; i++) {
        float x = (float)i / (float)n, g = viz_resp_at(cls, slope, cut, q, x);
        int32_t X = x0 + i * 2, Y = viz_clampi(ym - (int32_t)(g * 10.0f), 3, 54);
        if (ghost) { if (!(i & 1)) cv_rect(X, Y, 1, 1, viz_pal.dim); }
        else if (i) { cv_line(px, py, X, Y, viz_pal.ink); cv_line(px, py + 1, X, Y + 1, viz_pal.dim); }
        px = X; py = Y;
    }
    if (!ghost) {                      /* where the cutoff is */
        int32_t xc = x0 + (int32_t)(viz_clampf(cut, 0.0f, 1.0f) * (float)w), y;
        for (y = 4; y < 54; y += 3) cv_rect(xc, y, 1, 1, viz_pal.dim);
    }
}

/* ------------------------------------------------------------- the effects --- */
/* a delay: the line's level newest first (n slices of its whole length), the tap where it reads (0..1 of that
 * length), the feedback 0..1. The echoes are the bars; the read point a dotted line, with a fading row of where the
 * repeats fall */
static void viz_echoes(const float *dl, int n, float tap, float fb, int32_t x0, int32_t w, int32_t yb, int32_t h)
{
    int i;
    int32_t bw = w / n;
    for (i = 0; i < n; i++) {
        float a = viz_db01(dl[i]);
        int32_t v = (int32_t)(a * (float)h), x = x0 + i * bw;
        if (v > 0) cv_rect(x, yb - v, bw - 1, v, viz_pal.ink);
        else cv_rect(x, yb - 1, bw - 1, 1, viz_pal.faint);
    }
    if (tap > 0.0f) {
        float g = 1.0f;
        int k;
        for (k = 1; k <= 8; k++) {     /* the repeats: each at tap x k, as loud as the feedback leaves it */
            int32_t x = x0 + (int32_t)(tap * (float)k * (float)w), y;
            if (x >= x0 + w) break;
            for (y = yb - h; y < yb; y += 3) cv_rect(x, y, 1, 1, k == 1 ? viz_pal.ink : viz_pal.dim);
            viz_dot(x, yb - h - 3, g > 0.3f ? 1 : 0, k == 1 ? viz_pal.ink : viz_pal.dim);
            g *= fb;
            if (g < 0.05f) break;
        }
    }
}

/* a reverb: rings out from the middle, as many and as far as its size, as bright as its level; t a frame count */
static void viz_rings(float size, float level, uint32_t t, int32_t cx, int32_t cy, int32_t rmax)
{
    int k;
    float a = viz_db01(level);
    for (k = 0; k < 5; k++) {
        float f = (float)((t * 2u + (uint32_t)k * 13u) % 64u) / 64.0f;   /* each ring travels out, then again */
        int32_t r = 4 + (int32_t)(f * (0.35f + 0.65f * size) * (float)rmax), i;
        uint16_t c = a * (1.0f - f) > 0.35f ? viz_pal.ink : a * (1.0f - f) > 0.08f ? viz_pal.dim : viz_pal.faint;
        for (i = 0; i < 48; i++) {     /* a ring of dots, wider than tall (the band is short) */
            float an = (float)i * (1.0f / 48.0f);
            int32_t x = cx + (int32_t)(fm_cosf(an * 6.2832f) * (float)r * 2.0f), y = cy + (int32_t)(fm_sinf(an * 6.2832f) * (float)r);
            if (y >= 2 && y < 56) cv_rect(x, y, 1, 1, c);
        }
    }
}

/* a chorus: copies of a wave, each pushed by the sweep (ph 0..1), depth 0..1; n copies */
typedef struct { float ph, depth; int k; } viz_rib_t;
static float viz_rib_f(void *c, float t)
{
    const viz_rib_t *r = (const viz_rib_t *)c;
    float off = r->depth * 0.12f * fm_sinf((r->ph + (float)r->k / 3.0f) * 6.2832f);
    return fm_sinf((t * 2.0f + off) * 6.2832f) * (0.8f - 0.12f * (float)r->k);
}
static void viz_ribbons(float ph, float depth, int n, int32_t x0, int32_t w, int32_t ym, int32_t amp)
{
    viz_rib_t r;
    int k;
    r.ph = ph; r.depth = depth;
    for (k = n - 1; k >= 0; k--) {
        r.k = k;
        viz_curve(x0, ym, w, amp, 2, viz_rib_f, &r, k ? viz_pal.dim : viz_pal.ink, k == 0);
    }
}

/* a transfer curve (a distortion's): f(ctx, x -1..1) -1..1, in a square of side s at x0, y0; the level now as a dot
 * riding it */
static void viz_transfer(float (*f)(void *, float), void *ctx, float level, int32_t x0, int32_t y0, int32_t s)
{
    int32_t i, px = 0, py = 0, h = s / 2;
    cv_rect(x0, y0 + h, s, 1, viz_pal.faint);
    cv_rect(x0 + h, y0, 1, s, viz_pal.faint);
    for (i = 0; i <= s; i += 2) {
        float x = (float)i / (float)s * 2.0f - 1.0f;
        int32_t X = x0 + i, Y = y0 + h - (int32_t)(viz_clampf(f(ctx, x), -1.0f, 1.0f) * (float)(h - 1));
        if (i) cv_line(px, py, X, Y, viz_pal.ink);
        px = X; py = Y;
    }
    {
        float x = viz_clampf(level, 0.0f, 1.0f);
        int32_t X = x0 + h + (int32_t)(x * (float)h), Y = y0 + h - (int32_t)(viz_clampf(f(ctx, x), -1.0f, 1.0f) * (float)(h - 1));
        viz_mark(X, Y, viz_pal.ink);
    }
}

/* ------------------------------------------------------------- the lag meter --- */
/* a control's turn (viz_lag_input, when the input is read) to its picture being sent (viz_lag_shown, after the band
 * that shows it is handed to the screen; the transfer itself takes the band's rows x 240 x 16 bits at the SPI rate
 * after that, about 5 ms for 60 rows); and a frame's drawing (viz_lag_frame around it) */
typedef struct {
    uint32_t t_in;                     /* plat_ticks24 when the turn was read; 0 none waiting */
    uint32_t lag_us, lag_max, draw_us, draw_max, frames;
} viz_lag_t;
static void viz_lag_input(viz_lag_t *l)
{
    if (!l->t_in) l->t_in = plat_ticks24() | 1u;
}
static void viz_lag_shown(viz_lag_t *l)
{
    if (l->t_in) {
        l->lag_us = (plat_ticks24() - l->t_in) / PLAT_TICKS_PER_US;
        if (l->lag_us > l->lag_max) l->lag_max = l->lag_us;
        l->t_in = 0;
    }
}
static void viz_lag_frame(viz_lag_t *l, uint32_t t0)
{
    l->draw_us = (plat_ticks24() - t0) / PLAT_TICKS_PER_US;
    if (l->draw_us > l->draw_max) l->draw_max = l->draw_us;
    l->frames++;
}
