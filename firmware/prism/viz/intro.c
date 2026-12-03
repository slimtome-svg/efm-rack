/* SPDX-License-Identifier: GPL-3.0-only
 * The opening picture, about 1.8 s, drawn in code (no stored image): PRISM sends one beam of
 * light through a prism into eight rays, one for each voice, each ray a wave; NEBULA pulls a
 * cloud of charged particles into an orbit around a glowing core. Any key, button or knob ends
 * it at once. It runs in the main loop like any other frame: the sound starts with the power and
 * a key played over the picture sounds at once.
 * #included by app.c after the palette, the fonts and text_w (one unity build with gfx.c). */
#pragma once

#define INTRO_MS 1800u
#define INTRO_FRAME_MS 40u                     /* 25 frames a second: the whole screen is four bands */

static uint16_t ix_mix(uint16_t a, uint16_t b, float t)   /* RGB565, a to b */
{
    int32_t ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    if (t <= 0.0f) return a;
    if (t >= 1.0f) return b;
    ar += (int32_t)((float)(br - ar) * t); ag += (int32_t)((float)(bg - ag) * t); ab += (int32_t)((float)(bb - ab) * t);
    return (uint16_t)(ar << 11 | ag << 5 | ab);
}
static float ix_ramp(uint32_t ms, uint32_t a, uint32_t b)  /* 0 before a, 1 after b, eased between */
{
    float t;
    if (ms <= a) return 0.0f;
    if (ms >= b) return 1.0f;
    t = (float)(ms - a) / (float)(b - a);
    return t * t * (3.0f - 2.0f * t);
}
static void ix_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)   /* a filled circle, row by row */
{
    int32_t dy, h;
    for (dy = -r; dy <= r; dy++) {
        for (h = r; h > 0 && h * h > r * r - dy * dy; h--)
            ;
        cv_rect(cx - h, cy + dy, 2 * h + 1, 1, c);
    }
}
static void ix_text_mid(int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(120 - text_w(f, s) / 2, y, f, s, c);
}

#if FLAV_PRISM
/* ---- PRISM: a beam through a prism, eight rays out ---- */
#define IX_BG P_BG
static const uint16_t IX_RAY[8] = {
    RGB(255, 70, 60), RGB(255, 140, 40), RGB(255, 214, 60), RGB(120, 230, 90),
    RGB(60, 210, 200), RGB(64, 170, 245), RGB(110, 110, 255), RGB(190, 90, 250),
};
static void intro_scene(uint32_t ms)
{
    /* the prism: apex (100, 40), base (62, 128) .. (138, 128); the beam meets the left face at
     * (80, 86), leaves the right face at (116, 78) */
    float tri = ix_ramp(ms, 0, 350), beam = ix_ramp(ms, 150, 550), word = ix_ramp(ms, 1050, 1550);
    uint16_t edge = ix_mix(IX_BG, D_BG, tri), faint = ix_mix(IX_BG, D_FAINT, tri * 0.6f);
    int32_t i, k;
    cv_line(100, 40, 62, 128, edge); cv_line(100, 40, 138, 128, edge); cv_line(62, 128, 138, 128, edge);
    cv_line(101, 40, 63, 128, faint); cv_line(99, 40, 137, 128, faint);
    if (beam > 0.0f) {                         /* the white beam, then its path inside the glass */
        int32_t bx = (int32_t)(80.0f * beam), by = 98 - (int32_t)(12.0f * beam);
        cv_line(0, 98, bx, by, P_VAL); cv_line(0, 99, bx, by + 1, ix_mix(IX_BG, P_VAL, 0.5f));
        if (beam >= 1.0f) cv_line(80, 86, 116, 78, ix_mix(D_FAINT, P_VAL, ix_ramp(ms, 550, 700)));
    }
    for (k = 0; k < 8; k++) {                  /* the rays: red bends least, violet most; each a wave of its own pitch */
        uint32_t t0 = 560u + (uint32_t)k * 45u;
        float grow = ix_ramp(ms, t0, t0 + 520u), ang, ca, sa, len, ph = (float)ms * 0.004f;
        int32_t px = 116, py = 78;
        if (grow <= 0.0f) continue;
        ang = -0.42f + (float)k * 0.12f;
        ca = fm_cosf(ang); sa = fm_sinf(ang);
        len = 150.0f * grow;
        for (i = 4; i <= (int32_t)len; i += 3) {
            float d = (float)i, w = fm_sinf(d * (0.10f + 0.035f * (float)k) - ph * (1.0f + 0.2f * (float)k)) * 3.0f * (d / 150.0f + 0.2f);
            int32_t x = 116 + (int32_t)(d * ca - w * sa), y = 78 + (int32_t)(d * sa + w * ca);
            cv_line(px, py, x, y, IX_RAY[k]);
            px = x; py = y;
        }
    }
    if (word > 0.0f) {
        ix_text_mid(150, &FONT_L, "PRISM", ix_mix(IX_BG, P_VAL, word));
        ix_text_mid(194, &FONT_XS, "8 VOICES  3 OSCILLATORS  2 FILTERS", ix_mix(IX_BG, P_LBL, ix_ramp(ms, 1250, 1700)));
    }
}
#else
/* ---- NEBULA: a cloud pulled into orbit around a glowing core ---- */
#define IX_BG RGB(14, 30, 92)
#define IX_N 56
static void intro_scene(uint32_t ms)
{
    float pull = ix_ramp(ms, 0, 1150), core = ix_ramp(ms, 900, 1300), word = ix_ramp(ms, 1050, 1550);
    float spin = (float)ms * 0.0022f;
    uint32_t rs = 0x2545F491u;
    int32_t i;
    if (core > 0.0f) {                         /* the core lights, flares once, settles */
        float flare = core < 0.5f ? core * 2.0f : 1.0f - (core - 0.5f) * 0.9f;
        int32_t rr = (int32_t)(3.0f + 13.0f * flare);
        ix_disc(120, 92, rr + 9, ix_mix(IX_BG, D_FAINT, core * 0.7f));
        ix_disc(120, 92, rr + 4, ix_mix(IX_BG, D_DIM, core * 0.8f));
        ix_disc(120, 92, rr, ix_mix(IX_BG, D_INK, core));
    }
    for (i = 0; i < IX_N; i++) {               /* each particle from its own place (the same every boot), in to the ring */
        float r0, a0, sp, r, a, rp, ap, ring = 38.0f + (float)(i & 7);
        int32_t x, y, xp, yp;
        uint16_t c;
        rs = rs * 1664525u + 1013904223u; r0 = 70.0f + (float)(rs >> 24) * 0.5f;
        rs = rs * 1664525u + 1013904223u; a0 = (float)(rs >> 22) * (6.2832f / 1024.0f);
        rs = rs * 1664525u + 1013904223u; sp = 0.6f + (float)(rs >> 26) * 0.03f;
        r = r0 + (ring - r0) * pull;
        a = a0 + spin * sp * (1.0f + 1.5f * pull);
        rp = r0 + (ring - r0) * ix_ramp(ms > 60u ? ms - 60u : 0u, 0, 1150);
        ap = a0 + (spin - 0.13f) * sp * (1.0f + 1.5f * pull);
        x = 120 + (int32_t)(fm_cosf(a) * r * 1.25f); y = 92 + (int32_t)(fm_sinf(a) * r * 0.85f);
        xp = 120 + (int32_t)(fm_cosf(ap) * rp * 1.25f); yp = 92 + (int32_t)(fm_sinf(ap) * rp * 0.85f);
        c = (i % 7 == 0) ? P_LED : (i & 1) ? D_INK : D_DIM;   /* a few red sparks among the blue-white */
        cv_line(xp, yp, x, y, ix_mix(IX_BG, c, 0.45f));
        viz_dot(x, y, (i % 5 == 0) ? 2 : 1, c);
    }
    if (word > 0.0f) {
        ix_text_mid(150, &FONT_L, "NEBULA", ix_mix(IX_BG, D_INK, word));
        ix_text_mid(194, &FONT_XS, "8 VOICES  2 OSCILLATORS  2 FILTERS", ix_mix(IX_BG, P_LED, ix_ramp(ms, 1250, 1700)));
    }
}
#endif

/* one frame: the whole screen, four bands of 240 x 60, each drawn as if it were the full height */
static __attribute__((noinline)) void intro_draw(uint32_t ms)
{
    uint32_t b;
    for (b = 0; b < 4u; b++) {
        cv_begin(240, 60, IX_BG);
        cv_oy = -(int32_t)(b * 60u);
        cv_y0 = 0; cv_y1 = 60;
        intro_scene(ms);
        cv_oy = 0;
        cv_blit(0, b * 60u);
    }
}
