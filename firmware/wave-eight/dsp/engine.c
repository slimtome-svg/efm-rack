/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * WAVE EIGHT's engine (compiled apart at -O2: fm1.toml o2). Float throughout (the chip has a single-precision FPU;
 * no doubles, no libc). The voices split over the two cores: even voices on the first, odd on the second. */
#include "plat.h"
#include "fastmath.h"
#include "engine.h"
#include "usbx.h"

#define SR 44100.0f
#define ISR (1.0f / 44100.0f)
#define CH 16u                         /* the control rate: envelopes, LFOs and modulation every 16 samples */
#define NV 8
#define NFR 32                         /* frames per wavetable */
#define NLV 8                          /* band-limited levels per frame: 128, 64 .. 1 harmonics */
#define FS 1224                        /* one frame's levels, each with a guard sample */
static const uint16_t LV_LEN[NLV] = {512, 256, 128, 64, 64, 64, 64, 64};
static const uint16_t LV_OFF[NLV] = {0, 513, 770, 899, 964, 1029, 1094, 1159};

#define PX_DEF(id, name, lo, hi, def, kind) def,
const int16_t eng_pdef[NPARAM] = {PARAMS(PX_DEF)};
int16_t eng_p[NPARAM];
uint8_t eng_seq[16];
static int16_t P[NPARAM];              /* the render's copy, a block at a time */

static inline float pf(int id) { return (float)P[id] * 0.01f; }   /* a percent as 0..1 (or -1..1) */
static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline int32_t fl(float x) { int32_t i = (int32_t)x; return (float)i > x ? i - 1 : i; }

/* ============================================================== wavetables === */
static int16_t wt[2][NFR * FS] PLAT_POOL;
static float fre[512] PLAT_POOL, fim[512] PLAT_POOL, spr[129] PLAT_POOL, spi[129] PLAT_POOL;
static volatile int8_t built[2] = {-1, -1};
static volatile uint8_t ready[2];

/* 0.4: the grab, a few seconds of the computer's audio (mu-law at half rate: usbx.h). Its size is what the pool has
 * room for: the Mac build measures the pool and sets GRAB_BYTES (build.zsh); 64 KB, about 3 s, otherwise */
#ifndef GRAB_BYTES
#define GRAB_BYTES 65536u
#endif
static uint8_t grab_mem[GRAB_BYTES] PLAT_POOL;
static ux_grab_t grb = {grab_mem, GRAB_BYTES, 0u, GRAB_BYTES, 0.0f, 0.0f, UX_IDLE, 0, 0u};
static float ulaw[256];                /* mu-law to -1..1 */
static uint32_t built_ver[2];          /* the grab a GRAB WAVE table was made from */
static volatile uint32_t grab_pub;     /* +1 when a grab is finished and trimmed (what the tables follow) */
static float grab_gain = 1.0f;         /* the grab played at its loudest as loud as a table */

static void fft(float *re, float *im, int n, int inv)
{
    int i, j, len, bit;
    for (i = 1, j = 0; i < n; i++) {
        for (bit = n >> 1; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            float t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
    }
    for (len = 2; len <= n; len <<= 1) {
        float ang = (inv ? 2.0f : -2.0f) * FM_PI / (float)len;
        float wr = fm_cosf(ang), wi = fm_sinf(ang);
        for (i = 0; i < n; i += len) {
            float cr = 1.0f, ci = 0.0f;
            for (j = 0; j < len / 2; j++) {
                int a = i + j, b = i + j + len / 2;
                float vr = re[b] * cr - im[b] * ci, vi = re[b] * ci + im[b] * cr, t;
                re[b] = re[a] - vr; im[b] = im[a] - vi;
                re[a] += vr; im[a] += vi;
                t = cr * wr - ci * wi;
                ci = cr * wi + ci * wr;
                cr = t;
            }
        }
    }
}

static uint32_t hash32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
static float hashf(uint32_t x) { return (float)(hash32(x) >> 8) * (1.0f / 16777216.0f); }   /* 0..1 */

static inline float s1(float p) { return fm_sin_turns(p - (float)fl(p)); }
static inline float saw(float p) { p -= (float)fl(p); return 2.0f * p - 1.0f; }
static inline float tri(float p) { p -= (float)fl(p); return 4.0f * fm_fabsf(p - 0.5f) - 1.0f; }
static inline float sq(float p, float w) { p -= (float)fl(p); return p < w ? 1.0f : -1.0f; }

/* the time-domain tables: one sample of frame x (0..1) at phase p (0..1) */
static float shape(int t, float x, float p)
{
    switch (t) {
    case 0: {                                  /* BASIC: sine, triangle, saw, square */
        float k = x * 3.0f, a, b;
        int i = (int)k;
        if (i > 2) i = 2;
        k -= (float)i;
        a = i == 0 ? s1(p) : i == 1 ? tri(p) : saw(p);
        b = i == 0 ? tri(p) : i == 1 ? saw(p) : sq(p, 0.5f);
        return a + (b - a) * k;
    }
    case 1: return sq(p, 0.5f - 0.47f * x);    /* PWM */
    case 2: return saw(p * (1.0f + 7.0f * x)); /* SYNC */
    case 5: return s1(p + 0.16f * 6.0f * x * s1(2.0f * p));   /* FM */
    case 6: { float g = 1.0f + 6.0f * x; return s1(0.25f * g * s1(p)); }   /* FOLD */
    case 8: {                                  /* DIGITAL */
        float q = 1.0f + (1.0f - x) * (1.0f - x) * 15.0f, v = s1(p) * q;
        return (float)fl(v + 0.5f) / q;
    }
    case 12: {                                 /* CHIP: 12.5 %, 25 %, 50 %, a stepped triangle */
        float k = x * 3.0f, a, b;
        int i = (int)k;
        if (i > 2) i = 2;
        k -= (float)i;
        a = i == 0 ? sq(p, 0.125f) : i == 1 ? sq(p, 0.25f) : sq(p, 0.5f);
        b = i == 0 ? sq(p, 0.25f) : i == 1 ? sq(p, 0.5f) : (float)fl(tri(p) * 7.5f + 0.5f) / 7.5f;
        return a + (b - a) * k;
    }
    case 13: return s1(p + 0.7f * x * s1(3.0f * p)) * (1.0f - 0.35f * x) + 0.35f * x * saw(2.0f * p);   /* GROWL */
    case 14: {                                 /* PHASE: a windowed, resonant saw */
        float r = 1.0f + 15.0f * x * x;
        return s1(p * r) * (1.0f - p);
    }
    }
    return 0.0f;
}

/* the additive tables: harmonic h's amplitude in frame x */
static float harm(int t, float x, int h)
{
    float fh = (float)h;
    switch (t) {
    case 3: {                                  /* VOWEL: two formants moving A E I O U (on a 110 Hz voice) */
        static const float F1[5] = {800, 400, 300, 450, 325}, F2[5] = {1150, 2000, 2300, 800, 700};
        float k = x * 4.0f, f1, f2, a, b;
        int i = (int)k;
        if (i > 3) i = 3;
        k -= (float)i;
        f1 = (F1[i] + (F1[i + 1] - F1[i]) * k) / 110.0f;
        f2 = (F2[i] + (F2[i + 1] - F2[i]) * k) / 110.0f;
        a = (fh - f1) / 1.6f;
        b = (fh - f2) / 2.4f;
        return 0.15f / fh + fm_expf(-a * a) + 0.6f * fm_expf(-b * b);
    }
    case 4: {                                  /* HARMONIC: harmonics added one by one */
        float n = 1.0f + x * 31.0f;
        if (fh <= n) return 1.0f / fm_sqrtf(fh);
        if (fh < n + 1.0f) return (n + 1.0f - fh) / fm_sqrtf(fh);
        return 0.0f;
    }
    case 7: {                                  /* GLASS: sparse partials, brightening */
        static const uint8_t S[12] = {1, 3, 4, 7, 9, 12, 15, 19, 24, 30, 37, 45};
        int i;
        for (i = 0; i < 12; i++)
            if (S[i] == h) return fm_expf(-(float)i * (1.3f - x) * 0.8f);
        return 0.0f;
    }
    case 9: {                                  /* SPECTRAL: four seeded spectra, one into the next */
        float k = x * 3.0f, a, b;
        int i = (int)k;
        if (i > 2) i = 2;
        k -= (float)i;
        a = hashf((uint32_t)(h * 977 + i * 31337 + 7));
        b = hashf((uint32_t)(h * 977 + (i + 1) * 31337 + 7));
        a = a * a * a; b = b * b * b;
        return (a + (b - a) * k) / fm_powf(fh, 0.6f);
    }
    case 10: {                                 /* SQUARE: odd harmonics through a closing low-pass */
        float c = 1.5f + x * x * 60.0f, r = fh / c;
        return (h & 1) ? 1.0f / fh / (1.0f + r * r * r * r) : 0.0f;
    }
    case 11: {                                 /* RESO: a saw with a resonant peak sweeping up */
        float m = 2.0f + x * 40.0f, d = (fh - m) / 1.5f;
        return 1.0f / fh + 1.5f * fm_expf(-d * d);
    }
    case 15: {                                 /* ORGAN: four registrations */
        static const uint8_t H[9] = {1, 2, 3, 4, 6, 8, 10, 12, 16};
        static const uint8_t R[4][9] = {{8, 8, 6, 0, 0, 0, 0, 0, 0}, {8, 8, 8, 4, 2, 0, 0, 0, 0},
                                        {6, 8, 4, 8, 4, 6, 2, 2, 4}, {8, 8, 8, 8, 8, 8, 8, 8, 8}};
        float k = x * 3.0f;
        int i = (int)k, j;
        if (i > 2) i = 2;
        k -= (float)i;
        for (j = 0; j < 9; j++)
            if (H[j] == h) return ((float)R[i][j] + ((float)R[i + 1][j] - (float)R[i][j]) * k) / 8.0f;
        return 0.0f;
    }
    }
    return 0.0f;
}

static int additive(int t) { return t == 3 || t == 4 || t == 7 || t == 9 || t == 10 || t == 11 || t == 15; }

/* GRAB WAVE's frame f: one cycle of the grab, from its start (frame 0) to its end (frame 31), stretched over 512
 * samples. Where a stretch has no clear cycle (a noise, a chord), 512 of its samples as they are */
static void grab_frame(int f)
{
    uint32_t len = grb.len, at, i;
    int T, n;
    if (len < 2048u) {                 /* nothing grabbed yet: a sine, so the table still plays */
        for (n = 0; n < 512; n++) { fre[n] = s1((float)n / 512.0f); fim[n] = 0.0f; }
        return;
    }
    at = (uint32_t)((float)(len - 1100u) * (float)f / (float)(NFR - 1));
    {                                  /* a quiet stretch (a gap between notes): the next sound after it */
        uint32_t tries, j;
        for (tries = 0; tries * 256u < len; tries++) {
            float pk = 0.0f;
            for (j = at; j < at + 900u; j += 3u) {
                float a = fm_fabsf(ulaw[grb.buf[j]]);
                if (a > pk) pk = a;
            }
            if (pk >= grb.peak * 0.15f) break;
            at += 256u;
            if (at >= len - 1100u) at = 0u;
        }
    }
    T = ux_period(&grb, ulaw, at, fim);
    if (T > 0) {
        for (i = at; i < at + (uint32_t)T; i++)   /* start where it crosses zero going up, so the frames line up */
            if (ulaw[grb.buf[i]] <= 0.0f && ulaw[grb.buf[i + 1]] > 0.0f) { at = i; break; }
        for (n = 0; n < 512; n++) {
            fre[n] = ux_grab_at(&grb, ulaw, (float)at + (float)T * (float)n * (1.0f / 512.0f));
            fim[n] = 0.0f;
        }
    } else {
        for (n = 0; n < 512; n++) {
            fre[n] = ux_grab_at(&grb, ulaw, (float)(at + (uint32_t)n));
            fim[n] = 0.0f;
        }
    }
    fft(fre, fim, 512, 0);
    fre[0] = fim[0] = 0.0f;
}

static void build_table(int16_t *dst, int t)
{
    int f, n, h, l;
    for (f = 0; f < NFR; f++) {
        float x = (float)f / (float)(NFR - 1), peak = 0.0f, sc;
        int16_t *fr = dst + f * FS;
        if (additive(t)) {
            for (h = 1; h <= 128; h++) {
                spr[h] = 0.0f;
                spi[h] = -256.0f * harm(t, x, h);
            }
        } else if (t == T_GRAB) {
            grab_frame(f);
        } else {
            for (n = 0; n < 512; n++) {
                fre[n] = shape(t, x, (float)n / 512.0f);
                fim[n] = 0.0f;
            }
            fft(fre, fim, 512, 0);
        }
        if (!additive(t))
            for (h = 1; h <= 128; h++) {
                spr[h] = fre[h];
                spi[h] = fim[h];
            }
        for (l = 0; l < NLV; l++) {
            int N = LV_LEN[l], H = 128 >> l;
            for (n = 0; n < N; n++)
                fre[n] = fim[n] = 0.0f;
            for (h = 1; h <= H; h++) {
                fre[h] = spr[h]; fim[h] = spi[h];
                fre[N - h] = spr[h]; fim[N - h] = -spi[h];
            }
            fft(fre, fim, N, 1);
            if (l == 0) {
                for (n = 0; n < N; n++)
                    if (fm_fabsf(fre[n]) > peak) peak = fm_fabsf(fre[n]);
                sc = peak > 1e-6f ? 31000.0f / peak : 0.0f;
            }
            for (n = 0; n < N; n++) {
                float v = fre[n] * sc;
                fr[LV_OFF[l] + n] = (int16_t)(v > 32767.0f ? 32767.0f : v < -32767.0f ? -32767.0f : v);
            }
            fr[LV_OFF[l] + N] = fr[LV_OFF[l]];
        }
    }
}

int eng_tables_update(void)
{
    int o;
    for (o = 0; o < 2; o++) {
        int want = eng_p[o ? B_TABLE : A_TABLE];
        uint32_t ver = grab_pub;
        if (want < 0 || want >= NTABLE)
            want = 0;
        if (built[o] == want && (want != T_GRAB || built_ver[o] == ver))
            continue;
        if (want == T_SAMPLE) {                /* SAMPLE plays the grab itself: no table */
            built[o] = (int8_t)want;
            ready[o] = 1;
            continue;
        }
        ready[o] = 0;                          /* the render leaves this oscillator out while it builds */
        built_ver[o] = ver;
        if (built[!o] == want && ready[!o] && (want != T_GRAB || built_ver[!o] == ver)) {
            int i;
            for (i = 0; i < NFR * FS; i++)
                wt[o][i] = wt[!o][i];
        } else {
            build_table(wt[o], want);
        }
        built[o] = (int8_t)want;
        ready[o] = 1;
        return 1;
    }
    return 0;
}
int eng_tables_ready(void) { return ready[0] && ready[1]; }
const int16_t *eng_frame(int osc, int frame)
{
    if (!ready[osc & 1] || built[osc & 1] == T_SAMPLE)   /* SAMPLE has no frames */
        return 0;
    if (frame < 0) frame = 0;
    if (frame >= NFR) frame = NFR - 1;
    return wt[osc & 1] + frame * FS + LV_OFF[3];
}

/* ================================================================= cooked === */
/* the parameters turned into what the voices use, once a block (the first core, before the second starts) */
typedef struct {
    float atk, dec, sus, rel, dly, hold, cexp, cneg, vel;
} envc_t;
typedef struct {
    float rate, fade, phase, smooth;
    int shape, mode, pol;
} lfoc_t;
static struct {
    envc_t env[3];
    lfoc_t lfo[3];
    int msrc[8], mdst[8], nmod;
    float mamt[8];
    float semi[2], pos[2], wamt[2], level[2], det[2], blend[2], width[2], pan[2];
    int warp[2], uni[2], filt[2], on[2];
    int subw, subfilt, noisefilt, ntype;
    float suboct, sublvl, noiselvl, ntone;
    int ftype;
    float fcut, fres, fdrive, fkey, fenv, fvel, fmix;
    int mode, porta;
    float glide, bend, spread, drift;
    float modw, press, bendv, mac[4];
    float inenv;                       /* the USB input's level (the INPUT source, 0..1) */
    int fl_on;                         /* 0.4 USB FOLLOW: any of its routes on */
    float fl_cut, fl_vol, fl_pos, fl_warp, fl_drive;
    float ing;                         /* 1 / the input's level: USB FM and RING the same depth loud or quiet */
} ck;

static float bpm_now = 120.0f;
#define OSC_BUDGET 32
static int vlimit = 8, vmax_load = 8;
static const float DIVB[15] = {0, 32, 16, 8, 4, 2, 1.5f, 1, 2.0f / 3.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f};

static float tsec(int v) { return v <= 0 ? 0.0f : 0.0005f * fm_exp2f((float)v * (15.0f / 127.0f)); }

static void cook(void)
{
    int i, o;
    ck.fl_cut = pf(FL_CUT); ck.fl_vol = pf(FL_VOL); ck.fl_pos = pf(FL_POS); ck.fl_warp = pf(FL_WARP);
    ck.fl_drive = pf(FL_DRIVE);
    ck.fl_on = P[FL_CUT] || P[FL_POS] || P[FL_WARP] || P[FL_DRIVE];
    for (i = 0; i < 3; i++) {
        int b = E1_ATK + i * (E2_ATK - E1_ATK);
        envc_t *e = &ck.env[i];
        float c = (float)P[b + 6] * 0.01f;
        e->atk = tsec(P[b]); e->dec = tsec(P[b + 1]); e->sus = (float)P[b + 2] * 0.01f; e->rel = tsec(P[b + 3]);
        e->dly = tsec(P[b + 4]); e->hold = tsec(P[b + 5]);
        e->cexp = 1.0f + 4.0f * fm_fabsf(c);
        e->cneg = c < 0.0f;
        e->vel = (float)P[b + 7] * 0.01f;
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
    for (i = 0; i < 8; i++) {
        int b = M1_SRC + 3 * i;
        if (P[b] && P[b + 1] && P[b + 2]) {
            ck.msrc[ck.nmod] = P[b];
            ck.mdst[ck.nmod] = P[b + 1];
            ck.mamt[ck.nmod] = (float)P[b + 2] * 0.01f;
            ck.nmod++;
        }
    }
    for (o = 0; o < 2; o++) {
        int b = o ? B_TABLE : A_TABLE;
        ck.semi[o] = (float)(P[b + 4] * 12 + P[b + 5]) + (float)P[b + 6] * 0.01f;
        ck.pos[o] = (float)P[b + 1] * 0.01f;
        ck.warp[o] = P[b + 2];
        ck.wamt[o] = (float)P[b + 3] * 0.01f;
        ck.level[o] = (float)P[b + 7] * 0.01f;
        ck.uni[o] = P[b + 8] < 1 ? 1 : P[b + 8] > 4 ? 4 : P[b + 8];
        ck.det[o] = (float)P[b + 9] * 0.01f;
        ck.blend[o] = (float)P[b + 10] * 0.01f;
        ck.width[o] = (float)P[b + 11] * 0.01f;
        ck.pan[o] = (float)P[b + 12] * 0.01f;
        ck.filt[o] = P[b + 15];
        ck.on[o] = ready[o];
    }
    ck.subw = P[SUB_WAVE]; ck.suboct = (float)P[SUB_OCT] * 12.0f; ck.sublvl = pf(SUB_LEVEL);
    ck.noiselvl = pf(NOISE_LEVEL); ck.ntype = P[NOISE_TYPE]; ck.ntone = pf(NOISE_TONE);
    ck.subfilt = P[SUB_FILT]; ck.noisefilt = P[NOISE_FILT];
    ck.ftype = P[F_TYPE];
    ck.fcut = (float)P[F_CUT]; ck.fres = pf(F_RES); ck.fdrive = pf(F_DRIVE); ck.fkey = pf(F_KEY);
    ck.fenv = pf(F_ENV); ck.fvel = pf(F_VEL); ck.fmix = pf(F_MIX);
    ck.mode = P[V_MODE]; ck.porta = P[V_PORTA];
    vlimit = P[V_VOICES];
    {   /* a budget of 32 oscillator copies: heavy unison plays fewer notes at once, never crackles */
        int units = (P[A_LEVEL] ? P[A_UNI] : 0) + (P[B_LEVEL] ? P[B_UNI] : 0), cap;
        if (units < 1) units = 1;
        cap = OSC_BUDGET / units;
        if (cap < 2) cap = 2;
        if (vlimit > cap) vlimit = cap;
    }
    {
        float g = pf(V_GLIDE);
        ck.glide = g > 0.0f ? fm_expf(-(CH * ISR) / (g * g * 1.5f + 0.001f)) : 0.0f;
    }
    ck.bend = (float)P[V_BEND]; ck.spread = pf(V_SPREAD); ck.drift = pf(V_DRIFT) * 0.15f;
    for (i = 0; i < 4; i++)
        ck.mac[i] = pf(MAC1 + i);
}

/* ================================================================== voices === */
enum { ES_IDLE, ES_DLY, ES_ATK, ES_HOLD, ES_DEC, ES_SUS, ES_REL };
typedef struct {
    uint8_t on, gate, kill;
    int8_t note;
    uint32_t age;
    float vel, press, rnd, pitch, target;
    float ph[2][4], subph, last[2];
    float uhp[2][2][2];                /* the side copies' high-pass: osc, channel, pole */
    uint8_t es[3];
    float et[3], ev[3], e0[3];
    float lph[3], lv[3], lsm[3], lsh[3], lt;
    uint8_t ldone[3];
    float drift, drift_to, drift_t;
    float f1[2][2], f2[2][2];          /* the filter: [channel][stage] its two states */
    float amp, pl, pr;
    uint32_t rng;
    float pk0, pk1, pk2, nlp, nhold;
    int ncount;
    float dmod[NDST];
    float cutl;                        /* 0.5: the cutoff it plays at now (the screen draws it) */
} voice_t;
static voice_t vc[NV];
static uint32_t age_now;
static float gl_ph[3];                 /* the free LFOs' shared phase */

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
        if (t >= e->atk) { v->ev[i] = 1.0f; v->es[i] = ES_HOLD; v->et[i] = 0.0f; }
        else v->ev[i] = v->e0[i] + (1.0f - v->e0[i]) * curve(t / e->atk, e);
        break;
    case ES_HOLD:
        v->ev[i] = 1.0f;
        if (t >= e->hold) { v->es[i] = ES_DEC; v->et[i] = 0.0f; }
        break;
    case ES_DEC:
        if (t >= e->dec) { v->ev[i] = e->sus; v->es[i] = ES_SUS; }
        else v->ev[i] = e->sus + (1.0f - e->sus) * (1.0f - curve(t / e->dec, e));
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
    int i, o, u;
    int fresh = !v->on;
    v->note = (int8_t)note;
    v->vel = (float)vel / 127.0f;
    v->press = 0.0f;
    v->gate = 1;
    v->kill = 0;
    v->age = ++age_now;
    v->target = (float)note;
    v->pitch = from;
    if (fresh) {
        v->rng = hash32((uint32_t)(note * 7919 + (int)age_now * 104729)) | 1u;
        for (o = 0; o < 2; o++) {
            int b = o ? B_TABLE : A_TABLE;
            float ph0 = (float)P[b + 13] * 0.01f, rnd = (float)P[b + 14] * 0.01f;
            for (u = 0; u < 4; u++) {
                float r = 0.5f + 0.5f * frand(&v->rng);
                float p = ph0 + rnd * r;
                v->ph[o][u] = p - (float)fl(p);
            }
            v->last[o] = 0.0f;
            v->uhp[o][0][0] = v->uhp[o][0][1] = v->uhp[o][1][0] = v->uhp[o][1][1] = 0.0f;
        }
        v->subph = 0.0f;
        for (i = 0; i < 2; i++) {
            v->f1[i][0] = v->f1[i][1] = v->f2[i][0] = v->f2[i][1] = 0.0f;
        }
        v->amp = 0.0f;
        for (i = 0; i < 3; i++)
            v->ev[i] = 0.0f;
        v->drift = 0.0f;
        v->pk0 = v->pk1 = v->pk2 = v->nlp = v->nhold = 0.0f;
        v->ncount = 0;
    }
    v->rnd = 0.5f + 0.5f * frand(&v->rng);
    for (o = 0; o < 2; o++)            /* 0.4 SAMPLE: each note from POS (REVERSE: from END), retriggered too */
        if (built[o] == T_SAMPLE) {
            float endp = (float)(grb.len > 2u ? grb.len - 2u : 0u) * (float)P[SM_END] * 0.01f;
            float st = (float)P[o ? B_POS : A_POS] * 0.01f * endp;
            for (u = 0; u < 4; u++)
                v->ph[o][u] = P[SM_REV] ? endp - 0.001f : st;
        }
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

static inline float sat(float x)       /* a soft clip, tanh-like to |x| 3 */
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

static inline float rd(const int16_t *a, const int16_t *b, float fN, int mask, float fp, float p)
{
    float x = p * fN, fr, s0, s1v;
    int i = (int)x;
    fr = x - (float)i;
    i &= mask;                         /* the levels are 512 .. 64 long: a phase of exactly 1 wraps */
    s0 = (float)a[i] + (float)(a[i + 1] - a[i]) * fr;
    s1v = (float)b[i] + (float)(b[i + 1] - b[i]) * fr;
    return s0 + (s1v - s0) * fp;
}

static inline float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

/* an oscillator's chunk: its unison voices into the filter's bus or past it, and its mono sum (the other's FM) */
static void osc_chunk(voice_t *v, int o, float semis, const float *other, float *L0, float *R0, float *mono, int n)
{
    int u, U = ck.uni[o], i, l, mode = ck.warp[o], N, fi, msk;
    float det = clampf(ck.det[o] + v->dmod[o ? D_B_DET : D_A_DET], 0.0f, 1.0f);
    float pos = clampf(ck.pos[o] + v->dmod[o ? D_B_POS : D_A_POS], 0.0f, 1.0f) * (float)(NFR - 1);
    float w = clampf(ck.wamt[o] + v->dmod[o ? D_B_WARP : D_A_WARP], 0.0f, 1.0f);
    float lvl = clampf(ck.level[o] + v->dmod[o ? D_B_LEVEL : D_A_LEVEL], 0.0f, 1.0f);
    float spread = det * det, inc[4], gl[4], gr[4], maxinc = 0.0f, fp, norm = 0.0f, ratio = 1.0f;
    float pan = clampf(ck.pan[o], -1.0f, 1.0f), fN;
    const int16_t *f0, *f1;
    fi = (int)pos;
    if (fi > NFR - 2) fi = NFR - 2;
    fp = pos - (float)fi;
    if (fp > 0.996f) { fi++; fp = 0.0f; }
    else if (fp < 0.004f) fp = 0.0f;
    semis += ck.semi[o] + v->dmod[o ? D_B_PITCH : D_A_PITCH] * 48.0f;
    for (u = 0; u < U; u++) {          /* copy 0 sits on the note and carries the root; the others are detuned around it */
        static const float DOFF[4][4] = {{0}, {0, 1.0f}, {0, -1.0f, 1.0f}, {0, -1.0f, 1.0f, 0.4f}};
        static const float POFF[4][4] = {{0}, {-0.6f, 0.6f}, {0, -1.0f, 1.0f}, {0, -1.0f, 1.0f, -0.35f}};
        float off = DOFF[U - 1][u];
        float g = u == 0 ? 1.0f : ck.blend[o];
        float p = clampf(pan + POFF[U - 1][u] * ck.width[o], -1.0f, 1.0f);
        inc[u] = 440.0f * fm_exp2f((semis + off * spread - 69.0f) * (1.0f / 12.0f)) * ISR;
        if (inc[u] > 0.45f) inc[u] = 0.45f;
        if (inc[u] > maxinc) maxinc = inc[u];
        gl[u] = g * fm_sqrtf(0.5f - 0.5f * p);
        gr[u] = g * fm_sqrtf(0.5f + 0.5f * p);
        norm += g * g;
    }
    norm = lvl * (1.0f / 32768.0f) / fm_sqrtf(norm);
    if (mode == W_SYNC) ratio = 1.0f + 7.0f * w;
    for (l = 0; l < NLV - 1 && (float)(128 >> l) * maxinc * ratio > 0.45f; l++)
        ;
    N = LV_LEN[l];
    fN = (float)N;
    msk = N - 1;
    f0 = wt[o] + fi * FS + LV_OFF[l];
    f1 = fi < NFR - 1 ? f0 + FS : f0;
    float junk[CH], UL[CH], UR[CH], *M = mono ? mono : junk;
    for (i = 0; i < n; i++)
        M[i] = UL[i] = UR[i] = 0.0f;
    if (built[o] == T_SAMPLE) {        /* 0.4 SAMPLE: the grab across the keys, from POS to END, ROOT at its own pitch */
        float endp = (float)(grb.len > 2u ? grb.len - 2u : 0u) * (float)P[SM_END] * 0.01f, st = pos * (1.0f / (float)(NFR - 1)) * endp;
        float froot = 440.0f * fm_exp2f(((float)P[SM_ROOT] - 69.0f) * (1.0f / 12.0f)) * ISR, k = 31000.0f * grab_gain;
        int rev = P[SM_REV], loop = P[SM_LOOP] && endp - st > 64.0f;
        for (u = 0; u < U; u++) {
            float p = v->ph[o][u], r = inc[u] / froot * (UX_GRATE / SR), a = gl[u] * norm, b = gr[u] * norm;
            if (endp < 2.0f) break;
            for (i = 0; i < n; i++) {
                float smp;
                if (rev) {
                    p -= r;
                    if (p < st) p = loop ? p + (endp - st) : st - 1.0f;
                } else {
                    p += r;
                    if (p >= endp) p = loop ? p - (endp - st) : endp;
                }
                smp = p >= st && p < endp ? ux_grab_at(&grb, ulaw, p) * k : 0.0f;
                L0[i] += smp * a; R0[i] += smp * b; M[i] += smp;
            }
            v->ph[o][u] = p;
        }
        if (mono) {
            float m = 1.0f / (32768.0f * (float)U);
            for (i = 0; i < n; i++)
                mono[i] *= m;
        }
        return;
    }
    for (u = 0; u < U; u++) {
        float ph = v->ph[o][u], dp = inc[u], a = gl[u] * norm, b = gr[u] * norm;
        float *L = u ? UL : L0, *R = u ? UR : R0;
        if (ph >= 1.0f || ph < 0.0f) ph -= (float)fl(ph);   /* (a SAMPLE's position, after a table change) */
        switch (mode) {
        default:
            if (fp == 0.0f) {
                for (i = 0; i < n; i++) {
                    float s, x;
                    int j;
                    ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                    x = ph * fN; j = (int)x; x -= (float)j; j &= msk;
                    s = (float)f0[j] + (float)(f0[j + 1] - f0[j]) * x;
                    L[i] += s * a; R[i] += s * b; M[i] += s;
                }
                break;
            }
            for (i = 0; i < n; i++) {
                float s;
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                s = rd(f0, f1, fN, msk, fp, ph);
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        case W_SYNC:
            for (i = 0; i < n; i++) {
                float s, q;
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                q = ph * ratio; q -= (float)(int)q;
                s = rd(f0, f1, fN, msk, fp, q);
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        case W_BENDM:
        case W_BENDP: {
            float k = mode == W_BENDP ? w : -w;
            for (i = 0; i < n; i++) {
                float s, q;
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                q = ph + k * ph * (1.0f - ph);
                s = rd(f0, f1, fN, msk, fp, q);
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        }
        case W_PWM: {
            float m = 0.5f - 0.48f * w, k1 = 0.5f / m, k2 = 0.5f / (1.0f - m);
            for (i = 0; i < n; i++) {
                float s, q;
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                q = ph < m ? ph * k1 : 0.5f + (ph - m) * k2;
                s = rd(f0, f1, fN, msk, fp, q);
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        }
        case W_MIRROR:
            for (i = 0; i < n; i++) {
                float s, q;
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                q = ph < 0.5f ? 2.0f * ph : 2.0f - 2.0f * ph;
                s = rd(f0, f1, fN, msk, fp, ph);
                s += (rd(f0, f1, fN, msk, fp, q * 0.9999f) - s) * w;
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        case W_FLIP: {
            float split = 1.0f - 0.5f * w;
            for (i = 0; i < n; i++) {
                float s;
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                s = rd(f0, f1, fN, msk, fp, ph);
                if (ph > split) s = -s;
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        }
        case W_QUANT: {
            float st = 2.0f + (1.0f - w) * (1.0f - w) * 254.0f, ist = 1.0f / st;
            for (i = 0; i < n; i++) {
                float s, q;
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                q = (float)(int)(ph * st) * ist;
                s = rd(f0, f1, fN, msk, fp, q);
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        }
        case W_FM: {
            float k = w * 1.5f;
            for (i = 0; i < n; i++) {
                float s, q;
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                q = ph + k * other[i];
                q -= (float)fl(q);
                s = rd(f0, f1, fN, msk, fp, q);
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        }
        case W_RING:
            for (i = 0; i < n; i++) {
                float s;
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                s = rd(f0, f1, fN, msk, fp, ph) * (1.0f - w + w * other[i]);
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        case W_INFM: {                 /* 0.4 USB FM: the computer's audio moves the phase */
            float k = w * 1.5f * ck.ing;
            for (i = 0; i < n; i++) {
                float s, q;
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                q = ph + k * other[i];
                q -= (float)fl(q);
                s = rd(f0, f1, fN, msk, fp, q);
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        }
        case W_INRING:                 /* 0.4 USB RING: the wave times the computer's audio */
            for (i = 0; i < n; i++) {
                float s, x = clampf(other[i] * ck.ing, -1.2f, 1.2f);
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                s = rd(f0, f1, fN, msk, fp, ph) * (1.0f - w + w * x);
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        case W_FOLD: {
            float g = (1.0f + 6.0f * w) * (1.0f / 32768.0f);
            for (i = 0; i < n; i++) {
                float s, t;
                ph += dp; if (ph >= 1.0f) ph -= 1.0f;
                s = rd(f0, f1, fN, msk, fp, ph) * g;
                t = (s + 1.0f) * 0.25f;
                t -= (float)fl(t);
                s = (4.0f * fm_fabsf(t - 0.5f) - 1.0f) * 32768.0f;
                L[i] += s * a; R[i] += s * b; M[i] += s;
            }
            break;
        }
        }
        v->ph[o][u] = ph;
    }
    if (U > 1) {                       /* the detuned copies: two poles of high-pass at 3x the note, so they shimmer
                                          above the root instead of swelling it up and down */
        float k = 6.2831853f * 3.0f * inc[0];
        float *z = v->uhp[o][0], *y = v->uhp[o][1];
        if (k > 0.9f) k = 0.9f;
        for (i = 0; i < n; i++) {
            float h1 = UL[i] - z[0], h2;
            z[0] += k * h1; h2 = h1 - z[1]; z[1] += k * h2; L0[i] += h2 * 1.5f;
            h1 = UR[i] - y[0];
            y[0] += k * h1; h2 = h1 - y[1]; y[1] += k * h2; R0[i] += h2 * 1.5f;
        }
    }
    if (mono) {
        float m = 1.0f / (32768.0f * (float)U);
        for (i = 0; i < n; i++)
            mono[i] *= m;
    }
}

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

/* the matrix's sources for a voice as it is now (its LFOs as last smoothed) */
static void voice_src(const voice_t *v, float *src)
{
    int i;
    src[S_OFF] = 0.0f;
    for (i = 0; i < 3; i++) {
        src[S_ENV1 + i] = v->ev[i] * (1.0f - ck.env[i].vel * (1.0f - v->vel));
        src[S_LFO1 + i] = v->lsm[i];
    }
    src[S_VEL] = v->vel;
    src[S_NOTE] = ((float)v->note - 60.0f) * (1.0f / 60.0f);
    src[S_MODW] = ck.modw;
    src[S_PRESS] = v->press > ck.press ? v->press : ck.press;
    src[S_RAND] = v->rnd;
    src[S_BEND] = ck.bendv;
    for (i = 0; i < 4; i++)
        src[S_MAC1 + i] = ck.mac[i];
    src[S_INPUT] = ck.inenv;
}

static void voice_chunk(voice_t *v, float *out, const float *in, const float *im, int n, int vi)
{
    float src[NSRC], dt = (float)n * ISR, *d = v->dmod, semis, cut, res, g, k, drive, amp, pan, pl, pr;
    float FL[CH], FR[CH], BL[CH], BR[CH], MA[CH], MB[CH];
    int i, o, m;
    /* envelopes, LFOs */
    for (i = 0; i < 3; i++)
        env_step(v, i, dt);
    v->lt += dt;
    for (i = 0; i < 3; i++) {
        const lfoc_t *lc = &ck.lfo[i];
        float r = lc->rate * fm_exp2f(d[D_L1RATE + i] * 4.0f), val;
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
    /* the modulation matrix */
    for (i = 0; i < NDST; i++)
        d[i] = 0.0f;
    voice_src(v, src);
    for (m = 0; m < ck.nmod; m++)
        d[ck.mdst[m]] += src[ck.msrc[m]] * ck.mamt[m];
    if (ck.fl_on) {                    /* 0.4 USB FOLLOW: the computer's loudness, straight to these */
        float e = ck.inenv;
        d[D_CUT] += ck.fl_cut * e;
        d[D_A_POS] += ck.fl_pos * e; d[D_B_POS] += ck.fl_pos * e;
        d[D_A_WARP] += ck.fl_warp * e; d[D_B_WARP] += ck.fl_warp * e;
        d[D_DRIVE] += ck.fl_drive * e;
    }
    /* pitch: glide, bend, drift */
    if (ck.glide > 0.0f) v->pitch = v->target + (v->pitch - v->target) * ck.glide;
    else v->pitch = v->target;
    if (ck.drift > 0.0f) {
        v->drift_t -= dt;
        if (v->drift_t <= 0.0f) { v->drift_to = frand(&v->rng); v->drift_t = 0.3f + 0.4f * (0.5f + 0.5f * frand(&v->rng)); }
        v->drift += (v->drift_to - v->drift) * dt * 3.0f;
    }
    semis = v->pitch + ck.bendv * ck.bend + v->drift * ck.drift + d[D_PITCH] * 48.0f;
    /* the sources, into the two buses: through the filter (F) and past it (B) */
    for (i = 0; i < n; i++)
        FL[i] = FR[i] = BL[i] = BR[i] = MA[i] = MB[i] = 0.0f;
    {
        int first = (ck.warp[0] == W_FM || ck.warp[0] == W_RING) ? 1 : 0;   /* the modulator first */
        int need[2];
        need[0] = ck.on[0] && (ck.level[0] > 0.0f || d[D_A_LEVEL] > 0.0f || ck.warp[1] == W_FM || ck.warp[1] == W_RING);
        need[1] = ck.on[1] && (ck.level[1] > 0.0f || d[D_B_LEVEL] > 0.0f || ck.warp[0] == W_FM || ck.warp[0] == W_RING);
        for (o = 0; o < 2; o++) {
            int oo = o ? !first : first;
            if (!need[oo]) continue;
            float *mo = (ck.warp[!oo] == W_FM || ck.warp[!oo] == W_RING) ? (oo ? MB : MA) : 0;
            const float *ot = ck.warp[oo] >= W_INFM ? im : oo ? MA : MB;   /* USB FM, RING: the computer's audio */
            if (ck.filt[oo]) osc_chunk(v, oo, semis, ot, FL, FR, mo, n);
            else osc_chunk(v, oo, semis, ot, BL, BR, mo, n);
        }
    }
    {
        float lvl = clampf(ck.sublvl + d[D_SUB], 0.0f, 1.0f);
        if (lvl > 0.0f) {
            float inc = 440.0f * fm_exp2f((semis - ck.suboct - 69.0f) * (1.0f / 12.0f)) * ISR, ph = v->subph;
            float *Lb = ck.subfilt ? FL : BL, *Rb = ck.subfilt ? FR : BR;
            lvl *= 0.7f;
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
                s *= lvl;
                Lb[i] += s; Rb[i] += s;
            }
            v->subph = ph;
        }
    }
    {
        float lvl = clampf(ck.noiselvl + d[D_NOISE], 0.0f, 1.0f);
        if (lvl > 0.0f) {
            float *Lb = ck.noisefilt ? FL : BL, *Rb = ck.noisefilt ? FR : BR, a = 0.02f + 0.98f * ck.ntone * ck.ntone;
            int hold = 1 + (int)((1.0f - ck.ntone) * 40.0f);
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
                    s = fm_fabsf(w) > 0.995f - 0.05f * ck.ntone ? w : 0.0f;
                    s *= 3.0f;
                    break;
                default:
                    s = w;
                }
                if (ck.ntype != 2) { v->nlp += (s - v->nlp) * a; s = v->nlp; }
                s *= lvl;
                Lb[i] += s; Rb[i] += s;
            }
        }
    }
    if (in)                            /* USB IN: VOICES, the computer's audio into this voice's filter */
        for (i = 0; i < n; i++) {
            FL[i] += in[2 * i];
            FR[i] += in[2 * i + 1];
        }
    /* the filter */
    cut = ck.fcut + ck.fkey * ((float)v->note - 60.0f) * (12.7f / 12.0f) + ck.fenv * src[S_ENV2] * 127.0f
          + ck.fvel * v->vel * 60.0f + d[D_CUT] * 127.0f;
    v->cutl = cut;
    {
        float fc = 20.0f * fm_exp2f(cut * (1.0f / 12.7f));
        if (fc > 0.45f * SR) fc = 0.45f * SR;
        if (fc < 15.0f) fc = 15.0f;
        g = fm_tanf(FM_PI * fc * ISR);
    }
    res = clampf(ck.fres + d[D_RES], 0.0f, 1.0f);
    k = 2.0f - 1.96f * res;
    drive = clampf(ck.fdrive + d[D_DRIVE], 0.0f, 1.0f);
    if (ck.ftype != FT_OFF) {
        int t = ck.ftype, c;
        float dg = 1.0f + 15.0f * drive * drive, comp = 1.0f / (1.0f + 1.5f * drive), mx = clampf(ck.fmix + d[D_FMIX], 0.0f, 1.0f);
        float k1 = (t == FT_LP24 || t == FT_HP24 || t == FT_BP24) ? 1.414f : k;
        svfc_t c1, c2;
        svf_set(&c1, g, k1);
        svf_set(&c2, g, k);
        for (c = 0; c < 2; c++) {
            float *X = c ? FR : FL, *s1v = v->f1[c], *s2v = v->f2[c];
            for (i = 0; i < n; i++) {
                float x = X[i], lp, bp, hp, y;
                if (drive > 0.0f) x = sat(x * dg) * comp;
                svf(s1v, x, &c1, &lp, &bp, &hp);
                switch (t) {
                case FT_LP12: y = lp; break;
                case FT_LP24: svf(s2v, lp, &c2, &lp, &bp, &hp); y = lp; break;
                case FT_HP12: y = hp; break;
                case FT_HP24: svf(s2v, hp, &c2, &lp, &bp, &hp); y = hp; break;
                case FT_BP12: y = bp * k; break;
                case FT_BP24: svf(s2v, bp * k1, &c2, &lp, &bp, &hp); y = bp * k; break;
                case FT_NOTCH: y = x - k * bp; break;
                default: y = lp - hp; break;
                }
                X[i] = X[i] + (y - X[i]) * mx;
            }
        }
    }
    /* the amplifier and the pan */
    amp = v->ev[0] * (1.0f - ck.env[0].vel * (1.0f - v->vel)) * clampf(1.0f + d[D_AMP], 0.0f, 2.0f) * 0.5f;
    if (ck.fl_vol > 0.0f) amp *= 1.0f - ck.fl_vol + ck.fl_vol * ck.inenv;   /* TO VOLUME up: the computer opens it */
    else if (ck.fl_vol < 0.0f) amp *= 1.0f + ck.fl_vol * ck.inenv;          /* down: the computer ducks it */
    pan = clampf(d[D_PAN] + ck.spread * ((vi & 1) ? 1.0f : -1.0f) * (0.4f + 0.2f * (float)(vi >> 1)), -1.0f, 1.0f);
    pl = pan > 0.0f ? 1.0f - pan : 1.0f;
    pr = pan < 0.0f ? 1.0f + pan : 1.0f;
    {
        float a0 = v->amp, da = (amp - a0) / (float)n, l0 = v->pl, dl = (pl - l0) / (float)n, r0 = v->pr, dr = (pr - r0) / (float)n;
        for (i = 0; i < n; i++) {
            a0 += da; l0 += dl; r0 += dr;
            out[2 * i] += (FL[i] + BL[i]) * a0 * l0;
            out[2 * i + 1] += (FR[i] + BR[i]) * a0 * r0;
        }
    }
    v->amp = amp; v->pl = pl; v->pr = pr;
    v->last[0] = MA[n - 1]; v->last[1] = MB[n - 1];
    if (v->es[0] == ES_IDLE)
        v->on = 0;
}

static uint32_t job_n;
/* ============================================================ USB input === */
static float inb[256 * 2];             /* the computer's audio this block, cleaned up, at the synth's scale */
static float inm[256];                 /* 0.4: the same in mono, -1..1 (USB FM and RING, FOLLOW, the grab); 0: none */
static int in_voices;                  /* inb goes into the voices (USB IN VOICES) */
static volatile uint8_t in_live;       /* the computer's audio came in this block */
static struct {
    float hx[2], hy[2], env, gate, scale;
    float f1[2][2], f2[2][2];          /* FILTER: the input's own filter */
} inp;
static voice_t gv;                     /* the free LFOs' random states, for the input's filter */
static float in_thr;                   /* the GATE's threshold (0: off) */
static inline float hp1(float x, float *xs, float *ys, float a);
static float gl_val[3];                /* the free LFOs now (FILTER mode's modulation) */

/* the block's input: level, width, low cut, the level follower, the gate. 0 when there is none */
static int input_read(uint32_t n)
{
    const int32_t *in = P[IN_MODE] >= IN_FILTER ? plat_usb_in() : 0;
    float g, w, a, thr, open, rel = 1.0f - fm_exp2f(-1.0f / (0.15f * fm_exp2f((pf(FL_REL) - 0.5f) * 6.0f) * SR) * 1.4427f * 16.0f);
    uint32_t i;
    if (!in) {
        for (i = 0; i < n; i++) inm[i] = 0.0f;
        inp.env *= 0.9f;
        ck.inenv = clampf(inp.env * 3.0f, 0.0f, 1.0f);
        ck.ing = 1.0f;
        return 0;
    }
    g = P[IN_LEVEL] <= 0 ? 0.0f : fm_exp2f((float)(P[IN_LEVEL] - 80) * 0.0996578f) * (1.0f / 8388608.0f);
    w = pf(IN_WIDTH);
    a = P[IN_LOW] > 0 ? 1.0f / (1.0f + 6.2832f * (20.0f * fm_exp2f(pf(IN_LOW) * 5.0f)) * ISR) : 0.0f;
    thr = P[IN_GATE] > 0 ? 0.0005f * fm_exp2f(pf(IN_GATE) * 9.0f) : 0.0f;
    in_thr = thr;
    for (i = 0; i < n; i++) {
        float l = (float)in[2 * i] * g, r = (float)in[2 * i + 1] * g, m, s, pk;
        if (w < 1.0f) { m = (l + r) * 0.5f; s = (l - r) * 0.5f * w; l = m + s; r = m - s; }
        if (a > 0.0f) { l = hp1(l, &inp.hx[0], &inp.hy[0], a); r = hp1(r, &inp.hx[1], &inp.hy[1], a); }
        pk = fm_maxf(fm_fabsf(l), fm_fabsf(r));
        if ((i & 15u) == 0u) {
            if (pk > inp.env) inp.env += (pk - inp.env) * 0.5f;
            else inp.env += (pk - inp.env) * rel;
            open = thr <= 0.0f || inp.env > thr ? 1.0f : 0.0f;
        } else open = thr <= 0.0f || inp.env > thr ? 1.0f : 0.0f;
        if (pk > inp.env) inp.env = pk;
        inp.gate += (open - inp.gate) * (open > inp.gate ? 0.02f : 0.0015f);
        inb[2 * i] = fm_flush(l * inp.gate);
        inb[2 * i + 1] = fm_flush(r * inp.gate);
        inm[i] = (inb[2 * i] + inb[2 * i + 1]) * 0.5f;
    }
    inp.env = fm_flush(inp.env);
    ck.inenv = clampf(inp.env * 3.0f, 0.0f, 1.0f);
    ck.ing = 1.0f / fm_maxf(inp.env, 0.02f);
    return 1;
}

/* USB IN FILTER: the input through the FILTER page's filter (the sources that aren't a voice's move it), with DRY
 * beside it, into the effects */
static void input_filter(float *b, uint32_t n)
{
    float d[NDST], src[NSRC], cut, fc, g, res, k, drive, dry = pf(IN_DRY), sc = inp.scale;
    int m, t = ck.ftype;
    uint32_t i;
    for (m = 0; m < NDST; m++) d[m] = 0.0f;
    for (m = 0; m < NSRC; m++) src[m] = 0.0f;
    src[S_LFO1] = gl_val[0]; src[S_LFO2] = gl_val[1]; src[S_LFO3] = gl_val[2];
    src[S_MODW] = ck.modw; src[S_PRESS] = ck.press; src[S_BEND] = ck.bendv;
    for (m = 0; m < 4; m++) src[S_MAC1 + m] = ck.mac[m];
    src[S_INPUT] = ck.inenv;
    for (m = 0; m < ck.nmod; m++)
        d[ck.mdst[m]] += src[ck.msrc[m]] * ck.mamt[m];
    cut = ck.fcut + d[D_CUT] * 127.0f + pf(IN_FENV) * ck.inenv * 127.0f;
    fc = 20.0f * fm_exp2f(cut * (1.0f / 12.7f));
    if (fc > 0.45f * SR) fc = 0.45f * SR;
    if (fc < 15.0f) fc = 15.0f;
    g = fm_tanf(FM_PI * fc * ISR);
    res = clampf(ck.fres + d[D_RES], 0.0f, 1.0f);
    k = 2.0f - 1.96f * res;
    drive = clampf(ck.fdrive + d[D_DRIVE], 0.0f, 1.0f);
    {
        float dg = 1.0f + 15.0f * drive * drive, comp = 1.0f / (1.0f + 1.5f * drive), mx = clampf(ck.fmix + d[D_FMIX], 0.0f, 1.0f);
        float k1 = (t == FT_LP24 || t == FT_HP24 || t == FT_BP24) ? 1.414f : k;
        float amp = clampf(1.0f + d[D_AMP], 0.0f, 2.0f);
        svfc_t c1, c2;
        int c;
        svf_set(&c1, g, k1);
        svf_set(&c2, g, k);
        for (c = 0; c < 2; c++) {
            float *s1v = inp.f1[c], *s2v = inp.f2[c];
            for (i = 0; i < n; i++) {
                float x0 = inb[2 * i + c], x = x0, lp, bp, hp, y;
                if (t != FT_OFF) {
                    if (drive > 0.0f) x = sat(x * dg) * comp;
                    svf(s1v, x, &c1, &lp, &bp, &hp);
                    switch (t) {
                    case FT_LP12: y = lp; break;
                    case FT_LP24: svf(s2v, lp, &c2, &lp, &bp, &hp); y = lp; break;
                    case FT_HP12: y = hp; break;
                    case FT_HP24: svf(s2v, hp, &c2, &lp, &bp, &hp); y = hp; break;
                    case FT_BP12: y = bp * k; break;
                    case FT_BP24: svf(s2v, bp * k1, &c2, &lp, &bp, &hp); y = bp * k; break;
                    case FT_NOTCH: y = x - k * bp; break;
                    default: y = lp - hp; break;
                    }
                    y = x0 + (y - x0) * mx;
                } else y = x0;
                b[2 * i + c] += (y * amp + x0 * dry) * sc;
            }
            s1v[0] = fm_flush(s1v[0]); s1v[1] = fm_flush(s1v[1]);
            s2v[0] = fm_flush(s2v[0]); s2v[1] = fm_flush(s2v[1]);
        }
    }
}

/* ===================================================== 0.4: the grab, FOLLOW === */
static int voice_pick(int note);
static volatile uint8_t grab_req;      /* the main loop: 1 arm, 2 stop */
static uint32_t grab_ver_seen;
static ux_pitch_t pt;
static int fol_v = -1, fol_n, fol_quiet;
static uint32_t fol_age;
static float fol_s, fol_hz;
static volatile float fol_show;        /* the pitch followed, for the screen (0: none) */
static uint32_t blocks;

static void grab_run(uint32_t n)
{
    if (grab_req) {
        if (grab_req == 1) ux_grab_arm(&grb, (uint32_t)((float)grb.cap * (float)P[GR_LEN] * 0.01f));
        else ux_grab_stop(&grb);
        grab_req = 0;
    }
    if (in_live)
        ux_grab_feed(&grb, inm, n, inp.env, P[GR_TRIG] ? 0.0f : fm_maxf(in_thr, 0.01f));
    if (grab_ver_seen != grb.version) {   /* a grab finished: its quiet end cut off (END 100 is its last
                                             sound), played at its loudest as loud as a table */
        uint32_t e = grb.len;
        float floor = grb.peak * 0.03f;
        grab_ver_seen = grb.version;
        while (e > 2205u && fm_fabsf(ulaw[grb.buf[e - 1u]]) < floor) e--;
        if (e + 2205u < grb.len) grb.len = e + 2205u;   /* a tenth of a second after it */
        grab_gain = 1.0f / fm_maxf(grb.peak, 0.03f);
        grab_pub++;                    /* only now: the tables and the screen see it */
    }
}

/* FOLLOW: the computer's pitch plays a voice of its own (FREE: exactly; NOTES: to the nearest semitone) */
static void follow_run(uint32_t n)
{
    int mode = P[FL_PITCH];
    if (mode && in_live) {
        ux_pitch_feed(&pt, inm, n);
        if (blocks % 3u == 0u) fol_hz = ux_pitch_run(&pt);   /* every third block (17 ms): about 3 % of a core */
        if (fol_hz > 0.0f && inp.env > fm_maxf(in_thr, 0.004f)) {
            float semis = 69.0f + 12.0f * fm_log2f(fol_hz * (1.0f / 440.0f)) + 12.0f * (float)P[FL_OCT];
            voice_t *v = fol_v >= 0 ? &vc[fol_v] : 0;
            int note;
            semis = clampf(semis, 12.0f, 120.0f);
            if (v && (!v->on || !v->gate || v->kill || v->age != fol_age)) v = 0;   /* taken by a key */
            fol_s = v ? fol_s + (semis - fol_s) * 0.6f : semis;
            note = (int)(fol_s + 0.5f);
            if (mode == 1 || !v || fm_fabsf(fol_s - (float)fol_n) > 0.65f) fol_n = note;
            if (!v) {
                int vi = voice_pick(fol_n), vel = 50 + (int)(77.0f * clampf(inp.env * 3.0f, 0.0f, 1.0f));
                voice_start(&vc[vi], fol_n, vel, mode == 2 ? (float)fol_n : fol_s);
                fol_v = vi;
                fol_age = vc[vi].age;
                v = &vc[vi];
            }
            v->note = (int8_t)fol_n;
            v->target = mode == 2 ? (float)fol_n : fol_s;
            fol_show = v->target;
            fol_quiet = 0;
            return;
        }
        if (fol_v >= 0 && ++fol_quiet <= 8) return;   /* a gap under 50 ms: held */
    }
    if (fol_v >= 0) {
        voice_t *v = &vc[fol_v];
        if (v->on && v->gate && v->age == fol_age) voice_release(v);
        fol_v = -1;
    }
    fol_show = 0.0f;
}

static void voices_job(uint32_t core)
{
    float *out = bufv[core & 1];
    uint32_t i, c;
    int vi;
    for (i = 0; i < 2u * job_n; i++)
        out[i] = 0.0f;
    for (vi = (int)(core & 1); vi < NV; vi += 2) {
        voice_t *v = &vc[vi];
        if (!v->on) continue;
        for (c = 0; c < job_n; c += CH) {
            uint32_t len = job_n - c < CH ? job_n - c : CH;
            voice_chunk(v, out + 2 * c, in_voices ? inb + 2 * c : 0, inm + c, (int)len, vi);
            if (!v->on) break;
        }
    }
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

static void play_on(int note, int vel)
{
    if (ck.mode == 0) {
        int vi = voice_pick(note);
        float from = (ck.glide > 0.0f && ck.porta == 0) ? last_pitch : (float)note;
        voice_start(&vc[vi], note, vel, vc[vi].on && ck.glide > 0.0f ? vc[vi].pitch : from);
        if (ck.glide > 0.0f && ck.porta == 1) vc[vi].pitch = (float)note;
    } else {
        voice_t *v = &vc[0];
        int i, legato = nstack > 0 && v->on && v->gate;
        for (i = 0; i < nstack; i++)
            if (mstack[i] == note) {
                for (; i < nstack - 1; i++) mstack[i] = mstack[i + 1];
                nstack--;
                break;
            }
        if (nstack < 16) mstack[nstack++] = (int8_t)note;
        if (legato && ck.mode == 2) {
            v->note = (int8_t)note;
            v->target = (float)note;
            if (ck.glide <= 0.0f) v->pitch = (float)note;
        } else {
            float from = v->on ? v->pitch : last_pitch;
            if (ck.glide <= 0.0f || (ck.porta == 1 && !legato)) from = (float)note;
            voice_start(v, note, vel, from);
        }
        for (i = 1; i < NV; i++)
            if (vc[i].on) vc[i].kill = 1;
    }
    last_pitch = (float)note;
}

static void play_off(int note)
{
    int i;
    if (ck.mode == 0) {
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
    if (nstack > 0) {                  /* back to the note still held */
        vc[0].note = mstack[nstack - 1];
        vc[0].target = (float)mstack[nstack - 1];
        if (ck.glide <= 0.0f) vc[0].pitch = vc[0].target;
    } else {
        voice_release(&vc[0]);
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
 * sound with another mode was loaded while it was held (0.4.1, as PRISM 0.3.1: the note left hanging) */
static uint8_t key_way[128];

/* a key's voices let go, whatever mode is on now: a voice still gated on this note that the mono stack
 * has not moved on, and not the arp's or the sequencer's own note */
static void key_release(int note)
{
    int i;
    if (ck.mode == 0)                  /* a mono sound's key list kept no key a poly sound has let go */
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
            else if (d1 == 74u) eng_p[F_CUT] = (int16_t)d2;
            else if (d1 == 71u) eng_p[F_RES] = (int16_t)((d2 * 100u + 63u) / 127u);
            else if (d1 == 24u) eng_p[IN_LEVEL] = (int16_t)((d2 * 100u + 63u) / 127u);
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
    float chph, dlt, dyl, dyr, dpl, dpr, dinacc_l, dinacc_r, dtl, dtr, dhl, dhr, duck;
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
    float cm = pf(CH_MIX), crate = 0.05f * fm_exp2f(pf(CH_RATE) * 7.0f) * ISR, cdep = pf(CH_DEPTH) * 0.006f * SR;
    float cbase = (0.003f + pf(CH_TIME) * 0.025f) * SR, cfb = pf(CH_FB) * 0.8f, csp = pf(CH_SPREAD) * 0.5f;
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
    for (i = 0; i < NV; i++)
        vc[i].note = -1;
    sqs.sounding = ar.sounding = -1;
    fx.dlt = 1000.0f;
    ux_ulaw_init(ulaw);
    gv.rng = 0x1234567u;
    cook();
    if (plat_cpu2_set(1) == 0)
        two_cores = 1;
}

/* ============================================================ 0.5: live === */
/* what the sound is doing now, for the screen: the newest voice held (else the newest still sounding), once a block,
 * after the voices. About 60 copies; the screen reads it whenever it draws (a value a block old at most) */
static eng_live_t live;
#define SCOPE_N 512u                   /* the output's last 23 ms at half rate, 8 bits (the pages with no picture of
                                          their own); filled only while the screen reads it */
static int8_t scope[SCOPE_N] PLAT_POOL;
static uint32_t scope_w;
static volatile uint32_t scope_seen = 0x80000000u;
static void live_take(const float *b, uint32_t n)
{
    int i, best = -1;
    float src[NSRC];
    if (blocks - scope_seen < 64u)
        for (i = 0; i < (int)n; i += 2) {
            int32_t q = (int32_t)((b[2 * i] + b[2 * i + 1]) * 60.0f);
            scope[scope_w++ & (SCOPE_N - 1u)] = (int8_t)(q > 127 ? 127 : q < -127 ? -127 : q);
        }
    for (i = 0; i < NV; i++)
        if (vc[i].on && (best < 0 || (vc[i].gate && !vc[best].gate)
                         || (vc[i].gate == vc[best].gate && vc[i].age > vc[best].age)))
            best = i;
    live.seq++;
    if (best < 0) {                    /* no voice: the free LFOs still run */
        live.on = 0;
        for (i = 0; i < 3; i++) {
            live.lph[i] = ck.lfo[i].mode == 0 ? gl_ph[i] : 0.0f;
            live.lfo[i] = ck.lfo[i].mode == 0 ? gl_val[i] : 0.0f;
            live.env[i] = 0.0f;
            live.es[i] = ES_IDLE;
        }
        for (i = 0; i < NDST; i++) live.d[i] = 0.0f;
        for (i = 0; i < 8; i++) live.mod[i] = 0.0f;
        live.cut = ck.fcut;
        return;
    }
    {
        const voice_t *v = &vc[best];
        live.on = v->gate ? 2 : 1;
        live.note = v->note;
        for (i = 0; i < 3; i++) {
            live.env[i] = v->ev[i];
            live.es[i] = v->es[i];
            live.lph[i] = v->lph[i];
            live.lfo[i] = v->lsm[i];
        }
        for (i = 0; i < NDST; i++) live.d[i] = v->dmod[i];
        live.cut = v->cutl;
        voice_src(v, src);
        for (i = 0; i < 8; i++) {      /* each matrix slot's push, as the sound is set */
            int b = M1_SRC + 3 * i;
            live.mod[i] = (P[b] && P[b + 1] && P[b + 2] && P[b] < NSRC) ? src[P[b]] * (float)P[b + 2] * 0.01f : 0.0f;
        }
    }
}
const eng_live_t *eng_live(void) { return &live; }
/* the output's last w samples (one in every step), from just after a rise through zero when there is one, so a
 * steady note stands still on the screen; -127..127 */
void eng_scope(int8_t *out, int w, int step)
{
    uint32_t end, span = (uint32_t)(w * step), start, i, back;
    scope_seen = blocks;               /* (the render keeps filling it a while: 64 blocks) */
    end = scope_w;
    start = end - span;
    for (back = 1u; back + span < SCOPE_N && back < SCOPE_N / 2u; back++) {   /* the newest rise that still fits */
        uint32_t a = end - span - back;
        if (scope[a & (SCOPE_N - 1u)] < 0 && scope[(a + 1u) & (SCOPE_N - 1u)] >= 0) { start = a + 1u; break; }
    }
    for (i = 0; i < (uint32_t)w; i++)
        out[i] = scope[(start + i * (uint32_t)step) & (SCOPE_N - 1u)];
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
    for (i = 0; i < 3; i++) {          /* the free LFOs' phase (and their value, for the input's filter) */
        const lfoc_t *lc = &ck.lfo[i];
        float val;
        int wrapped;
        gl_ph[i] += lc->rate * (float)n * ISR;
        wrapped = gl_ph[i] >= 1.0f;
        gl_ph[i] -= (float)fl(gl_ph[i]);
        val = lfo_shape(lc->shape, gl_ph[i], &gv, (int)i, wrapped);
        if (lc->pol) val = 0.5f + 0.5f * val;
        gl_val[i] = val;
    }
    /* the computer's audio (USB IN FILTER, VOICES): read, then made as loud in the output as it came in, whatever the
     * sound's VOLUME (a voice halves its sources) */
    {
        float vol2 = P[V_VOLUME] <= 0 ? 0.0f : 0.512f * fm_exp2f((float)(P[V_VOLUME] - 80) * 0.0996578f);
        int have = input_read(n);
        in_live = (uint8_t)have;
        inp.scale = vol2 > 0.11f ? 1.0f / (vol2 * 1.125f) : 8.0f;
        in_voices = have && P[IN_MODE] == IN_VOICES;
        if (in_voices)
            for (i = 0; i < 2u * n; i++)
                inb[i] *= 2.0f * inp.scale;
        if (!have || P[IN_MODE] != IN_FILTER)
            inp.scale = 0.0f;
    }
    grab_run(n);
    follow_run(n);
    job_n = n;
    on2 = two_cores && plat_cpu2_on() && plat_cpu2_run(voices_job, 1u);
    voices_job(0u);
    if (!on2) voices_job(1u);
    else if (plat_cpu2_wait() != 0) voices_job(1u);
    for (i = 0; i < 2u * n; i++)
        b0[i] += b1[i];
    if (inp.scale > 0.0f)
        input_filter(b0, n);
    effects(b0, n);
    for (i = 0; i < n; i++) {
        gain_now += (gain - gain_now) * 0.004f;
        lr[2 * i] = (int32_t)(b0[2 * i] * gain_now);
        lr[2 * i + 1] = (int32_t)(b0[2 * i + 1] * gain_now);
    }
    live_take(b0, n);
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
    sqs.sounding = ar.sounding = -1;
    for (i = 0; i < 128; i++) key_way[i] = 0;
    for (i = 0; i < 128; i++) sus_note[i] = 0;
    sus_on = 0;
}

void eng_seq_play(int on) { seq_req = (uint8_t)(on != 0); }
int eng_seq_playing(void) { return seq_run; }
int eng_seq_pos(void) { return seq_run ? seq_pos : -1; }
int eng_arp_on(void) { return eng_p[AR_MODE] > 0; }
int eng_arp_held(void) { return arp_on_now() && narp > 0; }
void eng_arp_clear(void) { arp_clear_req = 1; }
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
float eng_in_level(void) { return ck.inenv; }
int eng_in_live(void) { return in_live; }
void eng_grab(int on) { grab_req = on ? 1u : 2u; }
int eng_grab_state(void) { return grb.state; }
float eng_grab_secs(void) { return (float)grb.len * (1.0f / UX_GRATE); }
float eng_grab_cap_secs(void) { return (float)grb.cap * (1.0f / UX_GRATE); }
float eng_grab_want_secs(void) { return (float)grb.want * (1.0f / UX_GRATE); }
uint32_t eng_grab_version(void) { return grab_pub; }
/* the grab's outline: w columns, each its loudest 0..255 (over the whole grab), for the screen */
void eng_grab_view(uint8_t *out, int w)
{
    uint32_t len = grb.len, i, a, b;
    float top = fm_maxf(grb.peak, 0.03f);
    int c;
    for (c = 0; c < w; c++) {
        float pk = 0.0f;
        a = (uint32_t)((float)len * (float)c / (float)w);
        b = (uint32_t)((float)len * (float)(c + 1) / (float)w);
        if (b > len) b = len;
        for (i = a; i < b; i += 7u) pk = fm_maxf(pk, fm_fabsf(ulaw[grb.buf[i]]));
        out[c] = (uint8_t)clampf(pk / top * 255.0f, 0.0f, 255.0f);
    }
}
float eng_follow_pitch(void) { return fol_show; }
