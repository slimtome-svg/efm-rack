/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * intro.h: the timing of a start-up animation, for WAVE EIGHT 0.4 and meant to be shared as it is with PRISM and
 * NEBULA. The app draws each frame; this only keeps time, so the animation never holds anything up: the engine is
 * already running when it starts (app_init came first), the main loop still builds tables and reads the panel, and
 * a frame is drawn only when one is due.
 *
 *   intro_start(&in, now, 1800, 33)   at the first app_ui_init: 1.8 s, a frame every 33 ms or so
 *   ms = intro_frame(&in, now)        in app_frame: >= 0 draw the frame for that time; INTRO_WAIT nothing due yet;
 *                                     INTRO_DONE over (the first call after the end returns INTRO_END once: draw the
 *                                     app's own screen then)
 *   intro_skip(&in)                   any key, button or knob: it ends at the next frame
 *   intro_ease(x), intro_mix(a, b, t) a smooth 0..1, and an RGB565 colour between a and b
 */
#pragma once
#include <stdint.h>

enum { INTRO_DONE = -1, INTRO_WAIT = -2, INTRO_END = -3 };

typedef struct {
    uint32_t t0, last;
    uint16_t len, step;
    uint8_t on;
} intro_t;

static inline void intro_start(intro_t *in, uint32_t now, uint16_t len_ms, uint16_t frame_ms)
{
    in->t0 = now;
    in->last = now - frame_ms;
    in->len = len_ms;
    in->step = frame_ms;
    in->on = 1;
}

static inline int intro_running(const intro_t *in) { return in->on == 1; }

static inline void intro_skip(intro_t *in)
{
    if (in->on == 1) in->len = 0;      /* (the next intro_frame ends it) */
}

static inline int32_t intro_frame(intro_t *in, uint32_t now)
{
    uint32_t t;
    if (in->on != 1) return INTRO_DONE;
    t = now - in->t0;
    if (t >= in->len) {
        in->on = 2;
        return INTRO_END;
    }
    if (now - in->last < in->step) return INTRO_WAIT;
    in->last = now;
    return (int32_t)t;
}

/* 0..1 in, 0..1 out, eased at both ends (smoothstep); below 0 is 0, above 1 is 1 */
static inline float intro_ease(float x)
{
    if (x <= 0.0f) return 0.0f;
    if (x >= 1.0f) return 1.0f;
    return x * x * (3.0f - 2.0f * x);
}

/* RGB565 a .. b at t (0..1) */
static inline uint16_t intro_mix(uint16_t a, uint16_t b, float t)
{
    int32_t k = (int32_t)(t <= 0.0f ? 0.0f : t >= 1.0f ? 256.0f : t * 256.0f);
    int32_t r = (a >> 11) + ((((b >> 11) - (a >> 11)) * k) >> 8);
    int32_t g = ((a >> 5) & 63) + (((((b >> 5) & 63) - ((a >> 5) & 63)) * k) >> 8);
    int32_t bl = (a & 31) + ((((b & 31) - (a & 31)) * k) >> 8);
    return (uint16_t)((r << 11) | (g << 5) | bl);
}
