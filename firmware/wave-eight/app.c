/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * WAVE EIGHT's UI: the pages, the controls, the sounds (82 factory, 30 to save), the screen. Part of the unity
 * build, after the platform (gfx.c and announce.c in scope); the engine is dsp/engine.c, compiled apart. */
#include "fastmath.h"
#include "dsp/engine.h"
#include "intro.h"

/* ------------------------------------------------------------ parameters --- */
typedef struct {
    const char *name;
    int16_t lo, hi;
    uint8_t kind;
} pinfo_t;
#define PX_INFO(id, nm, lo, hi, def, kind) {nm, lo, hi, kind},
static const pinfo_t PI[NPARAM] = {PARAMS(PX_INFO)};

static const char *const TABLE_NAME[NTABLE] = {"BASIC", "PWM", "SYNC", "VOWEL", "HARMONIC", "FM", "FOLD", "GLASS",
                                               "DIGITAL", "SPECTRAL", "SQUARE", "RESO", "CHIP", "GROWL", "PHASE",
                                               "ORGAN", "GRAB WAVE", "SAMPLE"};
static const char *const WARP_NAME[NWARP] = {"OFF", "SYNC", "BEND-", "BEND+", "PWM", "MIRROR", "FLIP", "QUANT",
                                             "FM", "RING", "FOLD", "USB FM", "USB RING"};
static const char *const SUBW_NAME[] = {"SINE", "TRI", "SAW", "SQUARE"};
static const char *const NOISE_NAME[] = {"WHITE", "PINK", "DIGITAL", "CRACKLE"};
static const char *const VMODE_NAME[] = {"POLY", "MONO", "LEGATO"};
static const char *const PORTA_NAME[] = {"ALWAYS", "LEGATO"};
static const char *const FTYPE_NAME[NFT] = {"OFF", "LP12", "LP24", "HP12", "HP24", "BP12", "BP24", "NOTCH", "PEAK"};
static const char *const LSHAPE_NAME[] = {"SINE", "TRI", "RAMP UP", "RAMP DN", "SQUARE", "S&H", "SMOOTH", "PULSE"};
static const char *const DIV_NAME[15] = {"OFF", "8 BAR", "4 BAR", "2 BAR", "1 BAR", "1/2", "1/4D", "1/4", "1/4T",
                                         "1/8D", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char *const LMODE_NAME[] = {"FREE", "RETRIG", "ONCE"};
static const char *const POL_NAME[] = {"BIPOLAR", "UNIPOLAR"};
static const char *const SRC_NAME[NSRC] = {"OFF", "ENV 1", "ENV 2", "ENV 3", "LFO 1", "LFO 2", "LFO 3", "VELO",
                                           "NOTE", "MOD WHL", "PRESS", "RANDOM", "BEND", "MACRO 1", "MACRO 2",
                                           "MACRO 3", "MACRO 4", "INPUT"};
static const char *const DST_NAME[NDST] = {"OFF", "A PITCH", "A POS", "A WARP", "A LEVEL", "A DETUNE", "B PITCH",
                                           "B POS", "B WARP", "B LEVEL", "B DETUNE", "SUB LVL", "NOISE LVL",
                                           "CUTOFF", "RESO", "DRIVE", "AMP", "PAN", "LFO1 RATE", "LFO2 RATE",
                                           "LFO3 RATE", "PITCH", "FILT MIX"};
static const char *const DIST_NAME[] = {"OFF", "SOFT", "HARD", "FOLD", "BITS", "RATE"};
static const char *const ARP_NAME[] = {"OFF", "UP", "DOWN", "UP-DOWN", "RANDOM", "ORDER", "CHORD"};
static const char *const KEYS_NAME[] = {"PLAY", "TRANSP"};
static const char *const CLOCK_NAME[] = {"AUTO", "INTERNAL"};
static const char *const INMODE_NAME[] = {"OFF", "MIX", "FX BOX", "VOICES", "CONTROL"};
static const char *const FOLLOW_NAME[] = {"OFF", "FREE", "NOTES"};
static const char *const GTRIG_NAME[] = {"ON SOUND", "AT ONCE"};
static const char *const NOTE_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const REC_NAME[] = {"MASTER", "FULL"};

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}
static void text_cpy(char *d, const char *s)
{
    *d = 0;
    text_cat(d, s);
}
static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}
static void sint_text(int32_t v, char *b)   /* with a sign: +5, -5, 0 */
{
    if (v > 0) {
        *b++ = '+';
    }
    int_text(v, b);
}
static void dec1_text(float x, char *b)     /* one decimal: 1.5 */
{
    int32_t t = (int32_t)(x * 10.0f + 0.5f);
    int_text(t / 10, b);
    text_cat(b, ".");
    while (*b)
        b++;
    *b++ = (char)('0' + t % 10);
    *b = 0;
}
static void hz_text(float hz, char *b)
{
    char t[12];
    if (hz >= 1000.0f) {
        dec1_text(hz / 1000.0f, t);
        text_cpy(b, t);
        text_cat(b, "k");
    } else if (hz >= 10.0f) {
        int_text((int32_t)(hz + 0.5f), b);
    } else {
        dec1_text(hz, b);
    }
}
static void secs_text(float s, char *b)
{
    char t[12];
    if (s <= 0.0f) {
        text_cpy(b, "0ms");
    } else if (s < 1.0f) {
        int_text((int32_t)(s * 1000.0f + 0.5f), b);
        text_cat(b, "ms");
    } else {
        dec1_text(s, t);
        text_cpy(b, t);
        text_cat(b, "s");
    }
}

/* a parameter's value, as the screen shows it */
static void value_text(int id, char *b)
{
    int v = eng_p[id];
    b[0] = 0;
    switch (PI[id].kind) {
    case K_BIP: case K_OCT: case K_SEMI: case K_CENT: sint_text(v, b); break;
    case K_TABLE: text_cpy(b, TABLE_NAME[v % NTABLE]); break;
    case K_WARP: text_cpy(b, WARP_NAME[v % NWARP]); break;
    case K_ONOFF: text_cpy(b, v ? "ON" : "OFF"); break;
    case K_SUBW: text_cpy(b, SUBW_NAME[v & 3]); break;
    case K_SUBOCT: text_cpy(b, v == 2 ? "-2 OCT" : "-1 OCT"); break;
    case K_NOISE: text_cpy(b, NOISE_NAME[v & 3]); break;
    case K_VMODE: text_cpy(b, VMODE_NAME[v % 3]); break;
    case K_PORTA: text_cpy(b, PORTA_NAME[v & 1]); break;
    case K_FTYPE: text_cpy(b, FTYPE_NAME[v % NFT]); break;
    case K_CUT: hz_text(20.0f * fm_exp2f((float)v / 12.7f), b); break;
    case K_TIME: secs_text(v <= 0 ? 0.0f : 0.0005f * fm_exp2f((float)v * 15.0f / 127.0f), b); break;
    case K_LSHAPE: text_cpy(b, LSHAPE_NAME[v & 7]); break;
    case K_LRATE:
        if (eng_p[id + 1]) text_cpy(b, "SYNCED");
        else { hz_text(0.02f * fm_exp2f((float)v * 11.0f / 127.0f), b); text_cat(b, "Hz"); }
        break;
    case K_SYNC: case K_DIV: text_cpy(b, DIV_NAME[v % 15]); break;
    case K_LMODE: text_cpy(b, LMODE_NAME[v % 3]); break;
    case K_POL: text_cpy(b, POL_NAME[v & 1]); break;
    case K_SRC: text_cpy(b, SRC_NAME[v % NSRC]); break;
    case K_DST: text_cpy(b, DST_NAME[v % NDST]); break;
    case K_DIST: text_cpy(b, DIST_NAME[v % 6]); break;
    case K_DTIME:
        if (eng_p[DL_SYNC]) text_cpy(b, "SYNCED");
        else secs_text(0.01f * fm_exp2f((float)v * 0.062f), b);
        break;
    case K_ARP: text_cpy(b, ARP_NAME[v % 7]); break;
    case K_SQKEYS: text_cpy(b, KEYS_NAME[v & 1]); break;
    case K_CLOCK: text_cpy(b, CLOCK_NAME[v & 1]); break;
    case K_INMODE: text_cpy(b, INMODE_NAME[v % 5]); break;
    case K_FOLLOW: text_cpy(b, FOLLOW_NAME[v % 3]); break;
    case K_GTRIG: text_cpy(b, GTRIG_NAME[v & 1]); break;
    case K_NOTE: text_cpy(b, NOTE_NAME[v % 12]); int_text(v / 12 - 1, b + (NOTE_NAME[v % 12][1] ? 2 : 1)); break;
    case K_GLEN: secs_text(eng_grab_cap_secs() * (float)v * 0.01f, b); break;
    case K_GRAB: {
        int st = eng_grab_state();
        if (st == 1) text_cpy(b, "WAITING");
        else if (st == 2 || eng_grab_secs() > 0.0f) secs_text(eng_grab_secs(), b);
        else text_cpy(b, "EMPTY");
        break;
    }
    case K_REC: text_cpy(b, REC_NAME[v & 1]); break;
    case K_PAN:
        if (v == 0) text_cpy(b, "C");
        else { text_cpy(b, v < 0 ? "L" : "R"); int_text(v < 0 ? -v : v, b + 1); }
        break;
    default: int_text(v, b);
    }
}

/* the name a cell shows: the page says which oscillator, so "A " and "B " go */
static const char *short_name(int id)
{
    const char *n = PI[id].name;
    if ((n[0] == 'A' || n[0] == 'B') && n[1] == ' ' && id < SUB_WAVE)
        return n + 2;
    return n;
}

/* --------------------------------------------------------------- pages --- */
enum { SEC_OSCA, SEC_OSCB, SEC_FILT, SEC_ENV, SEC_LFO, SEC_MIX, SEC_FX, SEC_ARP, SEC_SEQ, NSEC };
#define PN (-1)
typedef struct {
    const char *title;
    uint8_t sec;
    int16_t p[8];                      /* K1..K4, then K1..K4 with SEL held */
} page_t;
#define PG_MATRIX 13
#define PG_SEQ 23
#define PG_USB 14
#define PG_SUBN 11
#define PG_MASTER 21
#define PG_FOLLOW 15
#define PG_SAMPLER 16
static const page_t PAGES[] = {
    {"OSC A", SEC_OSCA, {A_TABLE, A_POS, A_WARP, A_WAMT, A_OCT, A_SEMI, A_FINE, A_LEVEL}},
    {"OSC A UNISON", SEC_OSCA, {A_UNI, A_DET, A_BLEND, A_WIDTH, A_PAN, A_PHASE, A_RAND, A_FILT}},
    {"OSC B", SEC_OSCB, {B_TABLE, B_POS, B_WARP, B_WAMT, B_OCT, B_SEMI, B_FINE, B_LEVEL}},
    {"OSC B UNISON", SEC_OSCB, {B_UNI, B_DET, B_BLEND, B_WIDTH, B_PAN, B_PHASE, B_RAND, B_FILT}},
    {"FILTER", SEC_FILT, {F_TYPE, F_CUT, F_RES, F_DRIVE, F_KEY, F_ENV, F_VEL, F_MIX}},
    {"ENV 1 AMP", SEC_ENV, {E1_ATK, E1_DEC, E1_SUS, E1_REL, E1_DLY, E1_HOLD, E1_CURVE, E1_VEL}},
    {"ENV 2", SEC_ENV, {E2_ATK, E2_DEC, E2_SUS, E2_REL, E2_DLY, E2_HOLD, E2_CURVE, E2_VEL}},
    {"ENV 3", SEC_ENV, {E3_ATK, E3_DEC, E3_SUS, E3_REL, E3_DLY, E3_HOLD, E3_CURVE, E3_VEL}},
    {"LFO 1", SEC_LFO, {L1_SHAPE, L1_RATE, L1_SYNC, L1_MODE, L1_FADE, L1_PHASE, L1_SMOOTH, L1_POL}},
    {"LFO 2", SEC_LFO, {L2_SHAPE, L2_RATE, L2_SYNC, L2_MODE, L2_FADE, L2_PHASE, L2_SMOOTH, L2_POL}},
    {"LFO 3", SEC_LFO, {L3_SHAPE, L3_RATE, L3_SYNC, L3_MODE, L3_FADE, L3_PHASE, L3_SMOOTH, L3_POL}},
    {"SUB + NOISE", SEC_MIX, {SUB_WAVE, SUB_OCT, SUB_LEVEL, NOISE_LEVEL, NOISE_TYPE, NOISE_TONE, SUB_FILT, NOISE_FILT}},
    {"VOICE", SEC_MIX, {V_MODE, V_VOICES, V_GLIDE, V_BEND, V_SPREAD, V_DRIFT, V_VOLUME, V_PORTA}},
    {"MATRIX", SEC_MIX, {PN, PN, PN, PN, MAC1, MAC2, MAC3, MAC4}},
    {"USB AUDIO", SEC_MIX, {IN_MODE, IN_LEVEL, IN_DRY, IN_WIDTH, IN_GATE, IN_LOW, IN_FENV, IN_REC}},
    {"USB FOLLOW", SEC_MIX, {FL_PITCH, FL_OCT, FL_CUT, FL_VOL, FL_POS, FL_WARP, FL_REL, FL_DRIVE}},
    {"SAMPLER", SEC_MIX, {GR_GO, GR_LEN, SM_ROOT, SM_LOOP, GR_TRIG, SM_REV, SM_END, PN}},
    {"DISTORTION", SEC_FX, {DS_TYPE, DS_DRIVE, DS_MIX, DS_TONE, DS_BIAS, DS_OUT, PN, PN}},
    {"CHORUS", SEC_FX, {CH_MIX, CH_RATE, CH_DEPTH, CH_FB, CH_TIME, CH_SPREAD, CH_LOW, PN}},
    {"DELAY", SEC_FX, {DL_MIX, DL_TIME, DL_FB, DL_TONE, DL_SYNC, DL_PING, DL_LOW, DL_DUCK}},
    {"REVERB", SEC_FX, {RV_MIX, RV_SIZE, RV_DAMP, RV_WIDTH, RV_PRE, RV_LOW, PN, PN}},
    {"MASTER", SEC_FX, {MS_LOW, MS_HIGH, MS_WIDTH, MS_COMP, V_VOLUME, PN, PN, PN}},
    {"ARP", SEC_ARP, {AR_MODE, AR_RATE, AR_OCT, AR_GATE, AR_SWING, AR_LATCH, AR_REP, SQ_BPM}},
    {"SEQUENCER", SEC_SEQ, {SQ_BPM, SQ_RATE, SQ_GATE, SQ_SWING, SQ_LEN, SQ_TRANS, SQ_KEYS, SQ_CLOCK}},
};
#define NPAGE ((int)(sizeof PAGES / sizeof PAGES[0]))
static const int8_t SEC_BTN[NSEC] = {B_HOME, B_EDIT, B_GLO, B_ENV, B_LFO, B_SEL, B_FX, B_ARP, B_SEQ};

/* the parameter a control turns on this page (the matrix page's top row is its selected slot) */
static int mslot;
static int page_param(int pg, int k)
{
    if (pg == PG_MATRIX && k < 4)
        return k == 0 ? PN : M1_SRC + 3 * mslot + (k - 1);
    return PAGES[pg].p[k];
}

/* ---------------------------------------------------------------- sounds --- */
#define BANK_MAGIC 0x57384231u         /* "W8B1" */
#define NUSER 30
#define NFACT 82
typedef struct {
    char name[12];
    int16_t p[NPATCH];
} patch_t;
typedef struct {
    uint32_t magic;
    uint16_t nparam, rsv;
    patch_t s[10];
} bank_t;
static bank_t bank[3] PLAT_POOL;

/* the factory sounds: the defaults, then these changes */
enum { G_BASS, G_LEAD, G_PAD, G_KEYS, G_PLUCK, G_ARP, G_SWEEP, G_FX, G_PERC, G_USB, NGROUP };
static const char *const GROUP_NAME[NGROUP] = {"BASS", "LEAD", "PAD", "KEYS", "PLUCK", "ARP", "SWEEP", "FX", "PERC", "USB"};
typedef struct {
    const char *name;
    const int16_t *set;               /* id, value pairs, ending -1 (a USB sound also sets IN_MODE) */
    uint8_t group;
} fact_t;
static const int16_t F_SAW[] = {A_POS, 67, F_CUT, 96, F_RES, 20, F_ENV, 30, E2_DEC, 60, E2_SUS, 20, RV_MIX, 15, -1};
static const int16_t F_SUPER[] = {A_POS, 67, A_UNI, 4, A_DET, 45, A_WIDTH, 95, B_POS, 67, B_LEVEL, 45, B_OCT, 1, B_UNI, 4,
                                  B_DET, 35, F_CUT, 104, E1_ATK, 20, E1_REL, 70, CH_MIX, 30, RV_MIX, 25, RV_SIZE, 70,
                                  M1_SRC, S_MAC1, M1_DST, D_CUT, M1_AMT, 30, V_VOLUME, 93, -1};
static const int16_t F_GLASS[] = {A_TABLE, 7, A_POS, 35, E1_DEC, 72, E1_SUS, 0, E1_REL, 72, F_TYPE, 1, F_CUT, 118,
                                  L1_RATE, 52, M1_SRC, S_LFO1, M1_DST, D_A_POS, M1_AMT, 25, M2_SRC, S_VEL, M2_DST, D_A_POS,
                                  M2_AMT, 35, B_TABLE, 5, B_LEVEL, 30, B_OCT, 1, DL_MIX, 25, RV_MIX, 30, V_VOLUME, 100, -1};
static const int16_t F_VOWEL[] = {A_TABLE, 3, A_UNI, 3, A_DET, 20, B_TABLE, 4, B_POS, 30, B_LEVEL, 35, B_OCT, -1,
                                  E1_ATK, 70, E1_REL, 78, F_CUT, 100, L1_SHAPE, 1, L1_RATE, 30, L1_POL, 1,
                                  M1_SRC, S_LFO1, M1_DST, D_A_POS, M1_AMT, 90, M2_SRC, S_MAC1, M2_DST, D_B_POS, M2_AMT, 60,
                                  CH_MIX, 35, RV_MIX, 40, RV_SIZE, 80, V_VOLUME, 97, -1};
static const int16_t F_GROWL[] = {A_TABLE, 13, A_LEVEL, 80, V_MODE, 2, V_GLIDE, 15, SUB_LEVEL, 55, F_CUT, 72, F_RES, 45,
                                  F_ENV, 35, E2_DEC, 55, E2_SUS, 30, L1_SHAPE, 0, L1_SYNC, 10, L1_MODE, 1, L1_POL, 1,
                                  M1_SRC, S_LFO1, M1_DST, D_A_POS, M1_AMT, 80, M2_SRC, S_LFO1, M2_DST, D_CUT, M2_AMT, 25,
                                  DS_TYPE, 1, DS_DRIVE, 45, A_UNI, 2, A_DET, 12, A_WIDTH, 40, V_VOLUME, 66, -1};
static const int16_t F_ACID[] = {A_POS, 67, V_MODE, 2, V_GLIDE, 18, F_TYPE, 2, F_CUT, 45, F_RES, 78, F_ENV, 60, E2_ATK, 0,
                                 E2_DEC, 48, E2_SUS, 0, F_KEY, 70, F_VEL, 30, E1_SUS, 100, DS_TYPE, 1, DS_DRIVE, 35,
                                 DL_MIX, 20, DL_SYNC, 9, DL_FB, 35, V_VOLUME, 68, -1};
static const int16_t F_PWM[] = {A_TABLE, 1, A_UNI, 3, A_DET, 30, B_TABLE, 1, B_POS, 60, B_LEVEL, 40, B_SEMI, 7,
                                E1_ATK, 62, E1_REL, 70, F_TYPE, 1, F_CUT, 98, L1_SHAPE, 1, L1_RATE, 40, L1_POL, 1,
                                M1_SRC, S_LFO1, M1_DST, D_A_POS, M1_AMT, 70, M2_SRC, S_LFO1, M2_DST, D_B_POS, M2_AMT, -50,
                                CH_MIX, 50, RV_MIX, 35, V_VOLUME, 89, -1};
static const int16_t F_BELL[] = {A_TABLE, 5, A_POS, 10, E1_ATK, 0, E1_DEC, 85, E1_SUS, 0, E1_REL, 85, E2_ATK, 0, E2_DEC, 70,
                                 E2_SUS, 0, M1_SRC, S_ENV2, M1_DST, D_A_POS, M1_AMT, 80, B_TABLE, 7, B_OCT, 2, B_LEVEL, 25,
                                 F_TYPE, 0, RV_MIX, 40, RV_SIZE, 85, DL_MIX, 15, V_VOLUME, 91, -1};
static const int16_t F_CHIP[] = {A_TABLE, 12, A_POS, 30, V_MODE, 1, V_GLIDE, 8, F_TYPE, 0, L1_RATE, 88, L1_FADE, 40,
                                 M1_SRC, S_LFO1, M1_DST, D_PITCH, M1_AMT, 1, DL_MIX, 30, DL_SYNC, 9, DL_FB, 45, E1_REL, 35, V_VOLUME, 91, -1};
static const int16_t F_ARP[] = {A_TABLE, 9, A_POS, 20, E1_DEC, 55, E1_SUS, 20, E1_REL, 45, F_CUT, 92, F_RES, 35, F_ENV, 30,
                                E2_DEC, 50, E2_SUS, 0, L1_SHAPE, 5, L1_SYNC, 12, L1_POL, 1, L1_MODE, 0,
                                M1_SRC, S_LFO1, M1_DST, D_A_POS, M1_AMT, 70, AR_MODE, 1, AR_RATE, 12, AR_OCT, 2, AR_GATE, 50,
                                DL_MIX, 30, DL_SYNC, 9, DL_FB, 45, RV_MIX, 20, V_VOLUME, 100, -1};
static const int16_t F_SYNC[] = {A_TABLE, 2, A_POS, 0, V_MODE, 2, V_GLIDE, 12, E2_DEC, 70, E2_SUS, 30,
                                 M1_SRC, S_ENV2, M1_DST, D_A_POS, M1_AMT, 85, M2_SRC, S_MODW, M2_DST, D_A_POS, M2_AMT, 40,
                                 F_CUT, 110, DS_TYPE, 1, DS_DRIVE, 25, DL_MIX, 22, DL_SYNC, 10, V_VOLUME, 76, -1};
static const int16_t F_ORGAN[] = {A_TABLE, 15, A_POS, 60, E1_ATK, 0, E1_DEC, 0, E1_SUS, 100, E1_REL, 20, F_TYPE, 0,
                                  CH_MIX, 60, CH_RATE, 70, CH_DEPTH, 40, DS_TYPE, 1, DS_DRIVE, 15, DS_MIX, 60, RV_MIX, 20, V_VOLUME, 85, -1};
static const int16_t F_PLUCK[] = {A_TABLE, 8, A_POS, 40, E1_DEC, 58, E1_SUS, 0, E1_REL, 55, F_CUT, 70, F_RES, 30, F_ENV, 55,
                                  E2_DEC, 45, E2_SUS, 0, M1_SRC, S_ENV2, M1_DST, D_A_POS, M1_AMT, 50, RV_MIX, 30, DL_MIX, 18, V_VOLUME, 100, -1};
static const int16_t F_SUB[] = {A_POS, 0, A_LEVEL, 70, SUB_LEVEL, 70, SUB_WAVE, 1, V_MODE, 2, V_GLIDE, 10, F_TYPE, 1,
                                F_CUT, 80, F_KEY, 100, E1_REL, 30, MS_LOW, 30, -1};
static const int16_t F_PHASE[] = {A_TABLE, 14, A_POS, 70, E2_ATK, 0, E2_DEC, 66, E2_SUS, 20, M1_SRC, S_ENV2, M1_DST, D_A_POS,
                                  M1_AMT, -60, M2_SRC, S_VEL, M2_DST, D_A_POS, M2_AMT, 25, F_CUT, 112, E1_DEC, 75, E1_SUS, 40,
                                  CH_MIX, 30, RV_MIX, 25, V_VOLUME, 95, -1};
static const int16_t F_DRONE[] = {A_TABLE, 11, A_UNI, 4, A_DET, 30, B_TABLE, 10, B_LEVEL, 60, B_UNI, 2, B_DET, 20, B_OCT, -1,
                                  E1_ATK, 90, E1_REL, 95, L1_SHAPE, 6, L1_RATE, 25, L2_SHAPE, 0, L2_RATE, 15, L2_MODE, 0,
                                  M1_SRC, S_LFO1, M1_DST, D_A_POS, M1_AMT, 60, M2_SRC, S_LFO2, M2_DST, D_B_POS, M2_AMT, 50,
                                  M3_SRC, S_LFO2, M3_DST, D_CUT, M3_AMT, 15, F_CUT, 88, F_RES, 30, RV_MIX, 55, RV_SIZE, 92,
                                  DL_MIX, 20, V_VOLUME, 84, -1};
/* BEGIN GENERATED (p3/gen.py from presets.py): the sounds added in 0.3 (F17-F64) and 0.6 (F65-F82) */
static const int16_t N17[] = {A_POS, 67, A_UNI, 2, A_DET, 30, B_POS, 67, B_FINE, 14, B_LEVEL, 70, V_MODE, 2, V_GLIDE, 10, F_TYPE, 2, F_CUT, 68, F_RES, 20, F_KEY, 40, L1_SHAPE, 1, L1_RATE, 25, L1_MODE, 0, SUB_LEVEL, 35, DS_TYPE, 1, DS_DRIVE, 30, CH_MIX, 25, MS_LOW, 20, M1_SRC, 4, M1_DST, 13, M1_AMT, 12, V_VOLUME, 78, -1};
static const int16_t N18[] = {A_TABLE, 13, V_MODE, 2, V_GLIDE, 8, F_TYPE, 2, F_CUT, 50, F_RES, 55, SUB_LEVEL, 50, L1_SHAPE, 0, L1_SYNC, 10, L1_MODE, 1, L1_POL, 1, DS_TYPE, 1, DS_DRIVE, 40, M1_SRC, 4, M1_DST, 13, M1_AMT, 50, M2_SRC, 4, M2_DST, 2, M2_AMT, 60, M3_SRC, 9, M3_DST, 18, M3_AMT, 60, V_VOLUME, 66, -1};
static const int16_t N19[] = {A_TABLE, 5, A_POS, 35, V_MODE, 2, SUB_LEVEL, 45, F_CUT, 90, E2_ATK, 0, E2_DEC, 42, E2_SUS, 10, E1_REL, 25, M1_SRC, 2, M1_DST, 2, M1_AMT, 55, M2_SRC, 7, M2_DST, 2, M2_AMT, 25, V_VOLUME, 83, -1};
static const int16_t N20[] = {A_LEVEL, 100, A_POS, 67, V_MODE, 1, F_TYPE, 2, F_CUT, 38, F_RES, 35, F_ENV, 65, E2_ATK, 0, E2_DEC, 36, E2_SUS, 0, E1_DEC, 55, E1_SUS, 25, E1_REL, 20, F_KEY, 60, F_VEL, 40, SUB_LEVEL, 40, V_VOLUME, 99, -1};
static const int16_t N21[] = {A_TABLE, 10, A_POS, 20, SUB_WAVE, 3, SUB_LEVEL, 55, V_MODE, 2, V_GLIDE, 12, F_TYPE, 1, F_CUT, 62, F_KEY, 80, E1_REL, 22, MS_LOW, 25, V_VOLUME, 81, -1};
static const int16_t N22[] = {A_TABLE, 6, A_POS, 10, A_WARP, 10, A_WAMT, 20, V_MODE, 2, F_CUT, 84, F_RES, 15, E2_ATK, 0, E2_DEC, 50, E2_SUS, 15, SUB_LEVEL, 45, M1_SRC, 2, M1_DST, 3, M1_AMT, 60, M2_SRC, 9, M2_DST, 3, M2_AMT, 40, V_VOLUME, 85, -1};
static const int16_t N23[] = {A_TABLE, 8, A_POS, 45, V_MODE, 2, F_TYPE, 2, F_CUT, 75, F_RES, 30, F_ENV, 35, E2_ATK, 0, E2_DEC, 45, E2_SUS, 0, DS_TYPE, 4, DS_DRIVE, 45, DS_MIX, 60, SUB_LEVEL, 40, M1_SRC, 2, M1_DST, 2, M1_AMT, 40, V_VOLUME, 88, -1};
static const int16_t N24[] = {A_TABLE, 1, A_POS, 40, A_UNI, 4, A_DET, 55, B_TABLE, 1, B_OCT, -1, B_LEVEL, 55, V_MODE, 2, V_GLIDE, 30, V_PORTA, 0, F_CUT, 96, L1_SHAPE, 1, L1_RATE, 45, L1_MODE, 0, CH_MIX, 30, RV_MIX, 15, M1_SRC, 4, M1_DST, 2, M1_AMT, 40, M2_SRC, 4, M2_DST, 7, M2_AMT, -40, V_VOLUME, 93, -1};
static const int16_t N25[] = {A_POS, 22, V_MODE, 2, V_GLIDE, 15, F_TYPE, 1, F_CUT, 105, L1_RATE, 80, L1_FADE, 50, L1_MODE, 1, DL_MIX, 28, DL_SYNC, 9, DL_FB, 40, RV_MIX, 20, M1_SRC, 4, M1_DST, 21, M1_AMT, 1, M2_SRC, 9, M2_DST, 21, M2_AMT, 1, V_VOLUME, 81, -1};
static const int16_t N26[] = {A_TABLE, 10, A_POS, 10, A_WARP, 4, A_WAMT, 30, V_MODE, 2, V_GLIDE, 10, F_CUT, 100, L1_SHAPE, 1, L1_RATE, 40, L1_MODE, 0, DL_MIX, 22, DL_SYNC, 10, DL_FB, 35, M1_SRC, 4, M1_DST, 3, M1_AMT, 35, V_VOLUME, 83, -1};
static const int16_t N27[] = {A_TABLE, 2, A_WARP, 1, A_WAMT, 30, V_MODE, 2, V_GLIDE, 12, E2_ATK, 0, E2_DEC, 60, E2_SUS, 35, F_CUT, 108, DS_TYPE, 2, DS_DRIVE, 40, DS_MIX, 70, DS_TONE, 70, DL_MIX, 20, DL_SYNC, 9, M1_SRC, 2, M1_DST, 3, M1_AMT, 55, M2_SRC, 9, M2_DST, 3, M2_AMT, 40, V_VOLUME, 72, -1};
static const int16_t N28[] = {A_TABLE, 3, A_POS, 20, V_MODE, 2, V_GLIDE, 14, F_CUT, 104, L1_SHAPE, 1, L1_RATE, 38, L1_MODE, 0, L1_POL, 1, L2_RATE, 82, L2_FADE, 60, CH_MIX, 20, RV_MIX, 22, M1_SRC, 4, M1_DST, 2, M1_AMT, 70, M2_SRC, 5, M2_DST, 21, M2_AMT, 1, V_VOLUME, 89, -1};
static const int16_t N29[] = {A_POS, 67, A_UNI, 2, A_DET, 22, B_POS, 67, B_LEVEL, 45, B_FINE, -8, E1_ATK, 15, E1_REL, 40, F_TYPE, 2, F_CUT, 58, F_RES, 15, F_ENV, 50, E2_ATK, 28, E2_DEC, 62, E2_SUS, 40, F_VEL, 30, RV_MIX, 18, V_VOLUME, 88, -1};
static const int16_t N30[] = {A_POS, 0, A_LEVEL, 100, V_MODE, 2, V_GLIDE, 20, NOISE_LEVEL, 6, NOISE_TYPE, 1, F_TYPE, 1, F_CUT, 90, F_RES, 20, F_KEY, 100, E1_ATK, 12, L1_RATE, 78, L1_FADE, 60, DL_MIX, 30, DL_SYNC, 9, RV_MIX, 30, M1_SRC, 4, M1_DST, 21, M1_AMT, 1, V_VOLUME, 80, -1};
static const int16_t N31[] = {A_TABLE, 4, A_POS, 40, A_WARP, 9, A_WAMT, 45, A_LEVEL, 100, B_TABLE, 0, B_POS, 0, B_SEMI, 7, B_LEVEL, 0, V_MODE, 2, F_CUT, 104, DL_MIX, 25, DL_SYNC, 11, RV_MIX, 18, M1_SRC, 9, M1_DST, 3, M1_AMT, 40, V_VOLUME, 100, -1};
static const int16_t N32[] = {A_POS, 67, A_UNI, 3, A_DET, 28, B_POS, 50, B_LEVEL, 40, B_OCT, -1, E1_ATK, 70, E1_REL, 80, F_TYPE, 1, F_CUT, 72, F_RES, 10, L1_SHAPE, 0, L1_RATE, 20, L1_MODE, 0, CH_MIX, 40, RV_MIX, 40, RV_SIZE, 80, M1_SRC, 4, M1_DST, 13, M1_AMT, 8, V_VOLUME, 97, -1};
static const int16_t N33[] = {A_TABLE, 7, A_UNI, 2, A_DET, 15, E1_ATK, 65, E1_REL, 85, F_TYPE, 1, F_CUT, 112, L1_SHAPE, 1, L1_RATE, 22, L1_MODE, 0, L1_POL, 1, B_TABLE, 7, B_OCT, 1, B_LEVEL, 30, RV_MIX, 50, RV_SIZE, 90, DL_MIX, 18, M1_SRC, 4, M1_DST, 2, M1_AMT, 80, M2_SRC, 4, M2_DST, 7, M2_AMT, -60, V_VOLUME, 79, -1};
static const int16_t N34[] = {A_TABLE, 3, A_POS, 40, A_UNI, 4, A_DET, 22, B_TABLE, 3, B_POS, 70, B_LEVEL, 50, E1_ATK, 60, E1_REL, 78, F_CUT, 100, L1_SHAPE, 6, L1_RATE, 18, L1_MODE, 0, CH_MIX, 35, RV_MIX, 45, RV_SIZE, 85, M1_SRC, 4, M1_DST, 2, M1_AMT, 30, M2_SRC, 4, M2_DST, 7, M2_AMT, -30, V_VOLUME, 98, -1};
static const int16_t N35[] = {A_TABLE, 1, A_POS, 50, A_UNI, 4, A_DET, 35, E1_ATK, 82, E1_REL, 82, F_TYPE, 1, F_CUT, 88, L1_SHAPE, 1, L1_RATE, 35, L1_MODE, 0, CH_MIX, 55, CH_DEPTH, 60, RV_MIX, 35, M1_SRC, 4, M1_DST, 2, M1_AMT, 40, V_VOLUME, 90, -1};
static const int16_t N36[] = {A_TABLE, 9, A_POS, 30, A_UNI, 3, A_DET, 25, E1_ATK, 75, E1_REL, 95, F_CUT, 98, L1_SHAPE, 6, L1_RATE, 15, L1_MODE, 0, DL_MIX, 30, DL_SYNC, 6, DL_FB, 60, RV_MIX, 60, RV_SIZE, 95, M1_SRC, 4, M1_DST, 2, M1_AMT, 50, V_VOLUME, 70, -1};
static const int16_t N37[] = {A_TABLE, 11, A_POS, 30, A_UNI, 3, A_DET, 20, SUB_LEVEL, 30, E1_ATK, 72, E1_REL, 85, F_TYPE, 2, F_CUT, 58, F_RES, 35, L1_SHAPE, 0, L1_RATE, 12, L1_MODE, 0, RV_MIX, 45, RV_SIZE, 88, M1_SRC, 4, M1_DST, 13, M1_AMT, 15, M2_SRC, 4, M2_DST, 2, M2_AMT, 40, V_VOLUME, 94, -1};
static const int16_t N38[] = {A_TABLE, 4, A_POS, 60, A_UNI, 2, A_DET, 18, B_TABLE, 7, B_OCT, 1, B_LEVEL, 45, E1_ATK, 68, E1_REL, 95, F_TYPE, 3, F_CUT, 30, CH_MIX, 30, DL_MIX, 25, DL_SYNC, 7, DL_FB, 55, RV_MIX, 65, RV_SIZE, 98, L1_RATE, 25, L1_MODE, 0, M1_SRC, 4, M1_DST, 7, M1_AMT, 40, V_VOLUME, 82, -1};
static const int16_t N39[] = {A_TABLE, 5, A_POS, 15, E1_ATK, 3, E1_DEC, 82, E1_SUS, 15, E1_REL, 55, E2_ATK, 0, E2_DEC, 55, E2_SUS, 0, F_TYPE, 1, F_CUT, 105, L1_RATE, 58, L1_MODE, 0, CH_MIX, 35, RV_MIX, 20, M1_SRC, 2, M1_DST, 2, M1_AMT, 30, M2_SRC, 7, M2_DST, 2, M2_AMT, 30, M3_SRC, 4, M3_DST, 16, M3_AMT, -15, V_VOLUME, 90, -1};
static const int16_t N40[] = {A_TABLE, 1, A_POS, 75, E1_ATK, 3, E1_DEC, 60, E1_SUS, 0, E1_REL, 20, F_TYPE, 1, F_CUT, 80, F_RES, 25, F_ENV, 30, E2_ATK, 0, E2_DEC, 42, E2_SUS, 0, F_VEL, 40, DS_TYPE, 1, DS_DRIVE, 30, V_VOLUME, 78, -1};
static const int16_t N41[] = {A_POS, 0, B_TABLE, 7, B_POS, 50, B_OCT, 2, B_LEVEL, 35, E1_ATK, 3, E1_DEC, 88, E1_SUS, 0, E1_REL, 80, F_TYPE, 0, L1_RATE, 62, L1_MODE, 0, RV_MIX, 30, DL_MIX, 12, M1_SRC, 4, M1_DST, 16, M1_AMT, -25, V_VOLUME, 86, -1};
static const int16_t N42[] = {A_POS, 67, A_UNI, 2, A_DET, 18, E1_ATK, 3, E1_DEC, 70, E1_SUS, 55, E1_REL, 45, F_TYPE, 2, F_CUT, 62, F_ENV, 45, E2_ATK, 0, E2_DEC, 58, E2_SUS, 20, F_VEL, 35, CH_MIX, 30, RV_MIX, 22, V_VOLUME, 87, -1};
static const int16_t N43[] = {A_LEVEL, 100, A_TABLE, 12, A_POS, 50, B_TABLE, 12, B_OCT, 1, B_LEVEL, 40, E1_ATK, 8, E1_DEC, 62, E1_SUS, 0, E1_REL, 50, F_TYPE, 1, F_CUT, 110, RV_MIX, 25, RV_SIZE, 40, V_VOLUME, 93, -1};
static const int16_t N44[] = {A_LEVEL, 100, A_POS, 0, E1_ATK, 3, E1_DEC, 56, E1_SUS, 0, E1_REL, 48, E2_ATK, 0, E2_DEC, 28, E2_SUS, 0, B_POS, 0, B_OCT, 2, B_LEVEL, 25, F_TYPE, 0, RV_MIX, 22, M1_SRC, 2, M1_DST, 2, M1_AMT, 50, V_VOLUME, 94, -1};
static const int16_t N45[] = {A_LEVEL, 100, A_TABLE, 4, A_POS, 70, E1_ATK, 3, E1_DEC, 62, E1_SUS, 0, E1_REL, 52, E2_ATK, 0, E2_DEC, 45, E2_SUS, 0, F_TYPE, 2, F_CUT, 70, F_ENV, 45, F_RES, 25, DL_MIX, 20, DL_SYNC, 9, RV_MIX, 25, M1_SRC, 2, M1_DST, 2, M1_AMT, -50, V_VOLUME, 95, -1};
static const int16_t N46[] = {A_TABLE, 7, A_POS, 20, E1_ATK, 3, E1_DEC, 72, E1_SUS, 0, E1_REL, 70, F_TYPE, 1, F_CUT, 80, F_ENV, 40, E2_ATK, 0, E2_DEC, 50, E2_SUS, 0, RV_MIX, 40, RV_SIZE, 80, V_VOLUME, 91, -1};
static const int16_t N47[] = {A_LEVEL, 100, A_POS, 67, A_UNI, 3, A_DET, 30, E1_ATK, 3, E1_DEC, 62, E1_SUS, 0, E1_REL, 35, F_TYPE, 2, F_CUT, 68, F_ENV, 60, F_RES, 25, E2_ATK, 0, E2_DEC, 42, E2_SUS, 0, DL_MIX, 25, DL_SYNC, 9, RV_MIX, 20, V_VOLUME, 96, -1};
static const int16_t N48[] = {A_LEVEL, 100, A_TABLE, 9, A_POS, 90, E1_ATK, 3, E1_DEC, 58, E1_SUS, 0, E1_REL, 50, E2_ATK, 0, E2_DEC, 45, E2_SUS, 0, F_CUT, 108, DL_MIX, 28, DL_SYNC, 11, DL_FB, 45, RV_MIX, 25, M1_SRC, 2, M1_DST, 2, M1_AMT, -80, V_VOLUME, 100, -1};
static const int16_t N49[] = {A_LEVEL, 100, A_TABLE, 8, A_POS, 30, E1_DEC, 50, E1_SUS, 10, E1_REL, 40, F_CUT, 88, F_RES, 30, F_ENV, 35, E2_DEC, 45, E2_SUS, 0, AR_MODE, 1, AR_RATE, 12, AR_OCT, 2, AR_GATE, 45, DL_MIX, 25, DL_SYNC, 9, RV_MIX, 15, V_VOLUME, 98, -1};
static const int16_t N50[] = {A_POS, 67, A_UNI, 4, A_DET, 40, B_POS, 67, B_OCT, 1, B_LEVEL, 35, F_CUT, 100, E1_REL, 30, L1_SHAPE, 4, L1_SYNC, 12, L1_MODE, 1, L1_POL, 1, RV_MIX, 25, DL_MIX, 15, M1_SRC, 4, M1_DST, 16, M1_AMT, -90, V_VOLUME, 91, -1};
static const int16_t N51[] = {A_TABLE, 5, A_POS, 20, E1_ATK, 3, E1_DEC, 60, E1_SUS, 0, E1_REL, 55, F_TYPE, 0, AR_MODE, 4, AR_RATE, 12, AR_OCT, 3, AR_GATE, 40, DL_MIX, 30, DL_SYNC, 11, DL_FB, 45, RV_MIX, 30, M1_SRC, 11, M1_DST, 2, M1_AMT, 40, V_VOLUME, 96, -1};
static const int16_t N52[] = {A_LEVEL, 100, A_POS, 67, A_UNI, 2, A_DET, 25, E1_DEC, 58, E1_SUS, 0, E1_REL, 25, F_CUT, 65, F_ENV, 55, E2_DEC, 35, E2_SUS, 0, F_RES, 20, AR_MODE, 6, AR_RATE, 10, AR_GATE, 35, AR_SWING, 30, DL_MIX, 20, DL_SYNC, 9, RV_MIX, 20, V_VOLUME, 92, -1};
static const int16_t N53[] = {A_LEVEL, 100, A_TABLE, 2, A_POS, 30, E1_DEC, 55, E1_SUS, 20, E1_REL, 40, F_CUT, 100, E2_DEC, 50, E2_SUS, 0, AR_MODE, 2, AR_RATE, 11, AR_OCT, 2, AR_GATE, 55, DL_MIX, 22, DL_SYNC, 10, RV_MIX, 20, M1_SRC, 2, M1_DST, 2, M1_AMT, 60, V_VOLUME, 100, -1};
static const int16_t N54[] = {A_POS, 0, A_UNI, 2, A_DET, 15, E1_ATK, 40, E1_REL, 80, F_CUT, 112, L1_SHAPE, 1, L1_RATE, 10, L1_MODE, 1, L1_POL, 1, RV_MIX, 35, RV_SIZE, 80, M1_SRC, 4, M1_DST, 2, M1_AMT, 100, V_VOLUME, 76, -1};
static const int16_t N55[] = {A_TABLE, 9, B_TABLE, 9, B_LEVEL, 55, B_SEMI, 7, E1_ATK, 45, E1_REL, 80, F_CUT, 104, L1_SHAPE, 0, L1_RATE, 18, L1_MODE, 0, L1_POL, 1, L2_SHAPE, 1, L2_RATE, 13, L2_MODE, 0, L2_POL, 1, CH_MIX, 30, RV_MIX, 40, M1_SRC, 4, M1_DST, 2, M1_AMT, 90, M2_SRC, 5, M2_DST, 7, M2_AMT, 90, V_VOLUME, 99, -1};
static const int16_t N56[] = {A_TABLE, 14, A_UNI, 3, A_DET, 22, E1_ATK, 55, E1_REL, 85, E3_ATK, 115, E3_DEC, 100, E3_SUS, 100, E3_REL, 80, F_TYPE, 1, F_CUT, 96, RV_MIX, 45, RV_SIZE, 88, M1_SRC, 3, M1_DST, 2, M1_AMT, 100, M2_SRC, 3, M2_DST, 13, M2_AMT, 15, V_VOLUME, 73, -1};
static const int16_t N57[] = {A_TABLE, 11, A_UNI, 2, A_DET, 20, E1_ATK, 50, E1_REL, 85, F_TYPE, 2, F_CUT, 70, F_RES, 40, L1_SHAPE, 6, L1_RATE, 22, L1_MODE, 0, L1_POL, 1, L2_SHAPE, 6, L2_RATE, 16, L2_MODE, 0, DL_MIX, 25, DL_SYNC, 7, RV_MIX, 45, M1_SRC, 4, M1_DST, 2, M1_AMT, 90, M2_SRC, 5, M2_DST, 13, M2_AMT, 20, V_VOLUME, 78, -1};
static const int16_t N58[] = {A_TABLE, 3, B_TABLE, 3, B_OCT, -1, B_LEVEL, 50, E1_ATK, 60, E1_REL, 85, F_CUT, 100, L1_SHAPE, 0, L1_RATE, 14, L1_MODE, 0, L1_POL, 1, L2_SHAPE, 6, L2_RATE, 24, L2_MODE, 0, L2_POL, 1, CH_MIX, 25, RV_MIX, 45, RV_SIZE, 85, M1_SRC, 4, M1_DST, 2, M1_AMT, 100, M2_SRC, 5, M2_DST, 7, M2_AMT, 80, M3_SRC, 4, M3_DST, 16, M3_AMT, -30, V_VOLUME, 96, -1};
static const int16_t N59[] = {A_POS, 67, A_UNI, 3, A_DET, 60, NOISE_LEVEL, 45, E1_ATK, 110, E1_REL, 70, F_TYPE, 4, F_CUT, 10, F_RES, 40, F_ENV, 80, E2_ATK, 120, E2_DEC, 127, E2_SUS, 100, E3_ATK, 120, E3_SUS, 100, DL_MIX, 25, RV_MIX, 50, RV_SIZE, 90, M1_SRC, 3, M1_DST, 21, M1_AMT, 25, V_VOLUME, 89, -1};
static const int16_t N60[] = {A_LEVEL, 100, A_TABLE, 5, A_POS, 50, E1_ATK, 8, E1_DEC, 58, E1_SUS, 0, E1_REL, 40, E3_ATK, 0, E3_DEC, 42, E3_SUS, 0, F_TYPE, 0, DL_MIX, 30, DL_SYNC, 11, DL_FB, 55, RV_MIX, 25, M1_SRC, 3, M1_DST, 21, M1_AMT, 30, M2_SRC, 3, M2_DST, 2, M2_AMT, 80, V_VOLUME, 92, -1};
static const int16_t N61[] = {A_LEVEL, 0, NOISE_LEVEL, 90, NOISE_TYPE, 1, F_TYPE, 6, F_CUT, 70, F_RES, 55, F_KEY, 30, E1_ATK, 70, E1_REL, 90, L1_SHAPE, 6, L1_RATE, 20, L1_MODE, 0, L2_SHAPE, 6, L2_RATE, 12, L2_MODE, 0, RV_MIX, 50, RV_SIZE, 90, M1_SRC, 4, M1_DST, 13, M1_AMT, 30, M2_SRC, 5, M2_DST, 17, M2_AMT, 60, V_VOLUME, 93, -1};
static const int16_t N62[] = {IN_MODE, 2, F_TYPE, 2, F_CUT, 60, F_RES, 55, F_DRIVE, 15, DL_MIX, 22, DL_SYNC, 9, DL_FB, 40, A_POS, 67, E1_ATK, 2, M1_SRC, 17, M1_DST, 13, M1_AMT, 45, V_VOLUME, 82, -1};
static const int16_t N63[] = {IN_MODE, 3, A_LEVEL, 0, F_TYPE, 1, F_CUT, 95, F_ENV, 30, E2_ATK, 0, E2_DEC, 50, E2_SUS, 30, E1_ATK, 3, E1_DEC, 70, E1_SUS, 80, E1_REL, 30, RV_MIX, 20, V_VOLUME, 76, -1};
static const int16_t N64[] = {IN_MODE, 2, F_TYPE, 6, F_CUT, 70, F_RES, 45, L1_SHAPE, 1, L1_SYNC, 3, L1_MODE, 0, DL_MIX, 25, DL_SYNC, 9, RV_MIX, 30, A_POS, 67, M1_SRC, 4, M1_DST, 13, M1_AMT, 40, V_VOLUME, 84, -1};
static const int16_t N65[] = {A_POS, 67, A_WARP, 2, A_WAMT, 15, V_MODE, 2, V_PORTA, 1, V_GLIDE, 22, F_TYPE, 2, F_CUT, 66, F_RES, 30, F_ENV, 25, E2_ATK, 0, E2_DEC, 68, E2_SUS, 20, SUB_WAVE, 1, SUB_OCT, 2, SUB_LEVEL, 45, MS_COMP, 40, V_BEND, 12, M1_SRC, 2, M1_DST, 3, M1_AMT, 70, M2_SRC, 12, M2_DST, 3, M2_AMT, 60, V_VOLUME, 79, -1};
static const int16_t N66[] = {A_TABLE, 8, A_POS, 50, A_WARP, 6, A_WAMT, 45, V_MODE, 1, F_CUT, 104, DS_TYPE, 5, DS_DRIVE, 35, DS_MIX, 45, L3_SHAPE, 0, L3_RATE, 76, L3_FADE, 55, L3_MODE, 1, DL_MIX, 25, DL_SYNC, 0, DL_TIME, 38, DL_FB, 40, DL_PING, 100, M1_SRC, 8, M1_DST, 3, M1_AMT, 40, M2_SRC, 6, M2_DST, 21, M2_AMT, 1, V_VOLUME, 84, -1};
static const int16_t N67[] = {A_TABLE, 2, A_POS, 20, A_WARP, 1, A_WAMT, 10, V_MODE, 2, V_GLIDE, 10, F_CUT, 100, F_DRIVE, 20, DS_TYPE, 3, DS_DRIVE, 25, DS_MIX, 60, MAC1, 25, MAC2, 10, MAC3, 20, MAC4, 0, L1_SHAPE, 1, L1_RATE, 40, L1_MODE, 0, DL_MIX, 20, DL_SYNC, 9, M1_SRC, 13, M1_DST, 3, M1_AMT, 90, M2_SRC, 14, M2_DST, 2, M2_AMT, 80, M3_SRC, 15, M3_DST, 15, M3_AMT, 80, M4_SRC, 16, M4_DST, 18, M4_AMT, 70, M5_SRC, 4, M5_DST, 21, M5_AMT, 1, V_VOLUME, 83, -1};
static const int16_t N68[] = {A_POS, 0, A_WARP, 8, A_WAMT, 28, A_UNI, 2, A_DET, 12, B_TABLE, 7, B_POS, 30, B_OCT, 1, B_SEMI, 7, B_LEVEL, 0, B_WARP, 3, B_WAMT, 30, E1_ATK, 72, E1_REL, 85, E1_CURVE, -40, F_TYPE, 1, F_CUT, 104, L1_SHAPE, 1, L1_RATE, 22, L1_MODE, 0, L1_POL, 1, MAC2, 30, CH_MIX, 25, RV_MIX, 45, RV_SIZE, 85, RV_PRE, 35, M1_SRC, 4, M1_DST, 3, M1_AMT, 30, M2_SRC, 14, M2_DST, 3, M2_AMT, 60, V_VOLUME, 86, -1};
static const int16_t N69[] = {A_TABLE, 1, A_POS, 55, A_UNI, 4, A_DET, 45, A_WIDTH, 100, A_PAN, -35, B_TABLE, 1, B_POS, 30, B_UNI, 4, B_DET, 35, B_PAN, 35, B_LEVEL, 55, V_SPREAD, 70, E1_ATK, 68, E1_REL, 85, E1_CURVE, 80, F_TYPE, 2, F_CUT, 98, F_RES, 25, F_ENV, -20, E2_ATK, 80, E2_DEC, 90, E2_SUS, 60, L3_SHAPE, 6, L3_RATE, 18, L3_MODE, 0, CH_MIX, 40, CH_FB, 40, MS_WIDTH, 180, MS_HIGH, 20, RV_MIX, 30, M1_SRC, 6, M1_DST, 10, M1_AMT, 40, M2_SRC, 6, M2_DST, 5, M2_AMT, 30, V_VOLUME, 96, -1};
static const int16_t N70[] = {A_TABLE, 4, A_POS, 30, A_WARP, 5, A_WAMT, 40, E1_ATK, 3, E1_DEC, 88, E1_SUS, 30, E1_REL, 50, E1_CURVE, -60, F_TYPE, 8, F_CUT, 80, F_RES, 40, L2_SHAPE, 1, L2_RATE, 45, L2_MODE, 0, CH_MIX, 30, CH_FB, 30, RV_MIX, 20, RV_PRE, 40, M1_SRC, 5, M1_DST, 3, M1_AMT, 30, M2_SRC, 7, M2_DST, 3, M2_AMT, 35, V_VOLUME, 86, -1};
static const int16_t N71[] = {A_TABLE, 15, A_POS, 40, A_LEVEL, 80, NOISE_TYPE, 3, NOISE_LEVEL, 22, NOISE_FILT, 0, E1_ATK, 3, E1_DEC, 70, E1_SUS, 60, E1_REL, 40, F_TYPE, 1, F_CUT, 78, DS_TYPE, 4, DS_DRIVE, 50, DS_MIX, 40, MS_HIGH, -40, L1_SHAPE, 0, L1_RATE, 28, L1_MODE, 0, L2_SHAPE, 5, L2_RATE, 40, L2_MODE, 0, RV_MIX, 15, RV_SIZE, 35, M1_SRC, 4, M1_DST, 21, M1_AMT, 1, M2_SRC, 5, M2_DST, 21, M2_AMT, 1, V_VOLUME, 85, -1};
static const int16_t N72[] = {A_LEVEL, 100, A_TABLE, 10, A_POS, 60, E1_ATK, 3, E1_DEC, 76, E1_SUS, 0, E1_REL, 60, E1_VEL, 90, F_TYPE, 5, F_CUT, 72, F_RES, 45, F_ENV, 50, E2_ATK, 0, E2_DEC, 66, E2_SUS, 0, DS_TYPE, 1, DS_DRIVE, 30, DS_BIAS, 30, DL_MIX, 20, DL_SYNC, 11, M1_SRC, 10, M1_DST, 13, M1_AMT, 50, M2_SRC, 10, M2_DST, 14, M2_AMT, 30, V_VOLUME, 89, -1};
static const int16_t N73[] = {A_LEVEL, 100, A_TABLE, 13, A_POS, 40, A_WARP, 7, A_WAMT, 60, E1_DEC, 70, E1_SUS, 10, E1_REL, 55, F_TYPE, 2, F_CUT, 70, F_RES, 55, F_ENV, 40, E2_ATK, 0, E2_DEC, 66, E2_SUS, 0, L1_SHAPE, 2, L1_SYNC, 4, L1_MODE, 1, L1_POL, 1, AR_MODE, 3, AR_RATE, 12, AR_OCT, 3, AR_GATE, 50, AR_REP, 2, DL_MIX, 30, DL_SYNC, 9, DL_DUCK, 60, RV_MIX, 15, M1_SRC, 4, M1_DST, 2, M1_AMT, 80, V_VOLUME, 90, -1};
static const int16_t N74[] = {A_LEVEL, 100, A_TABLE, 14, A_POS, 20, B_TABLE, 12, B_POS, 60, B_OCT, 1, B_LEVEL, 45, E1_DEC, 68, E1_SUS, 0, E1_REL, 55, F_TYPE, 1, F_CUT, 100, AR_MODE, 5, AR_RATE, 13, AR_GATE, 30, AR_SWING, 40, L1_SHAPE, 7, L1_SYNC, 10, L1_MODE, 1, L1_POL, 1, DL_MIX, 25, DL_SYNC, 11, DL_FB, 50, RV_MIX, 20, M1_SRC, 11, M1_DST, 2, M1_AMT, 50, M2_SRC, 4, M2_DST, 13, M2_AMT, -22, M3_SRC, 11, M3_DST, 7, M3_AMT, 60, V_VOLUME, 100, -1};
static const int16_t N75[] = {A_TABLE, 9, A_POS, 50, A_UNI, 3, A_DET, 25, NOISE_TYPE, 1, NOISE_LEVEL, 15, F_TYPE, 7, F_CUT, 70, F_RES, 50, E1_ATK, 50, E1_REL, 80, L1_SHAPE, 3, L1_SYNC, 3, L1_MODE, 0, L1_POL, 1, L2_SHAPE, 5, L2_RATE, 50, L2_MODE, 0, RV_MIX, 40, RV_SIZE, 80, M1_SRC, 4, M1_DST, 13, M1_AMT, 60, M2_SRC, 5, M2_DST, 17, M2_AMT, 40, V_VOLUME, 80, -1};
static const int16_t N76[] = {A_OCT, -2, A_LEVEL, 100, A_POS, 0, V_DRIFT, 0, F_TYPE, 0, E1_ATK, 0, E1_DEC, 80, E1_SUS, 0, E1_REL, 60, E3_ATK, 0, E3_DEC, 62, E3_SUS, 0, DS_TYPE, 1, DS_DRIVE, 30, MS_LOW, 20, M1_SRC, 3, M1_DST, 21, M1_AMT, 75, V_VOLUME, 68, -1};
static const int16_t N77[] = {A_OCT, -1, A_LEVEL, 60, A_POS, 0, V_DRIFT, 0, NOISE_TYPE, 0, NOISE_LEVEL, 75, NOISE_TONE, 60, F_TYPE, 3, F_CUT, 40, E1_ATK, 0, E1_DEC, 72, E1_SUS, 0, E1_REL, 60, E3_ATK, 0, E3_DEC, 52, E3_SUS, 0, RV_MIX, 20, RV_SIZE, 40, M1_SRC, 3, M1_DST, 21, M1_AMT, 40, V_VOLUME, 94, -1};
static const int16_t N78[] = {A_LEVEL, 0, NOISE_TYPE, 2, NOISE_LEVEL, 100, F_TYPE, 4, F_CUT, 94, F_RES, 35, F_DRIVE, 30, F_KEY, 0, E1_ATK, 0, E1_DEC, 60, E1_SUS, 0, E1_REL, 55, E1_VEL, 100, M1_SRC, 8, M1_DST, 13, M1_AMT, 50, V_VOLUME, 100, -1};
static const int16_t N79[] = {A_OCT, -1, A_LEVEL, 90, A_POS, 0, V_DRIFT, 0, SUB_WAVE, 1, SUB_LEVEL, 40, F_TYPE, 1, F_CUT, 90, E1_ATK, 0, E1_HOLD, 40, E1_DEC, 82, E1_SUS, 0, E1_REL, 65, E3_ATK, 0, E3_DEC, 68, E3_SUS, 0, RV_MIX, 25, RV_SIZE, 55, M1_SRC, 3, M1_DST, 21, M1_AMT, 30, V_VOLUME, 84, -1};
static const int16_t N80[] = {IN_MODE, 4, FL_PITCH, 2, FL_CUT, 40, FL_VOL, 30, A_POS, 67, A_UNI, 2, A_DET, 15, V_MODE, 2, V_GLIDE, 12, F_TYPE, 2, F_CUT, 70, F_RES, 25, DL_MIX, 25, DL_SYNC, 9, RV_MIX, 25, V_VOLUME, 79, -1};
static const int16_t N81[] = {IN_MODE, 4, A_TABLE, 4, A_POS, 50, A_WARP, 12, A_WAMT, 60, B_TABLE, 5, B_WARP, 11, B_WAMT, 40, B_LEVEL, 50, FL_CUT, 50, F_TYPE, 2, F_CUT, 60, F_RES, 40, RV_MIX, 20, V_VOLUME, 89, -1};
static const int16_t N82[] = {IN_MODE, 4, A_TABLE, 16, A_UNI, 3, A_DET, 22, B_TABLE, 3, B_POS, 40, B_LEVEL, 45, B_OCT, -1, E1_ATK, 60, E1_REL, 80, F_TYPE, 1, F_CUT, 100, L1_SHAPE, 1, L1_RATE, 15, L1_MODE, 0, L1_POL, 1, CH_MIX, 30, RV_MIX, 45, RV_SIZE, 85, M1_SRC, 4, M1_DST, 2, M1_AMT, 80, V_VOLUME, 100, -1};
static const fact_t FACT[NFACT] = {
    {"SAW", F_SAW, G_LEAD},
    {"SUPER SAW", F_SUPER, G_LEAD},
    {"GLASS KEYS", F_GLASS, G_KEYS},
    {"VOWEL PAD", F_VOWEL, G_PAD},
    {"GROWL BASS", F_GROWL, G_BASS},
    {"ACID LINE", F_ACID, G_BASS},
    {"PWM STRINGS", F_PWM, G_PAD},
    {"FM BELL", F_BELL, G_KEYS},
    {"CHIP LEAD", F_CHIP, G_LEAD},
    {"WAVE ARP", F_ARP, G_ARP},
    {"SYNC LEAD", F_SYNC, G_LEAD},
    {"ORGAN", F_ORGAN, G_KEYS},
    {"DIGI PLUCK", F_PLUCK, G_PLUCK},
    {"SUB BASS", F_SUB, G_BASS},
    {"PHASE KEYS", F_PHASE, G_KEYS},
    {"DARK DRONE", F_DRONE, G_PAD},
    {"REESE", N17, G_BASS},
    {"WOBBLE", N18, G_BASS},
    {"FM BASS", N19, G_BASS},
    {"PLUCK BASS", N20, G_BASS},
    {"SQUARE SUB", N21, G_BASS},
    {"FOLD BASS", N22, G_BASS},
    {"DIGI BASS", N23, G_BASS},
    {"HOOVER", N24, G_BASS},
    {"SOFT LEAD", N25, G_LEAD},
    {"SQUARE LEAD", N26, G_LEAD},
    {"SCREAMER", N27, G_LEAD},
    {"VOX LEAD", N28, G_LEAD},
    {"BRASS", N29, G_LEAD},
    {"WHISTLE", N30, G_LEAD},
    {"RING LEAD", N31, G_LEAD},
    {"WARM PAD", N32, G_PAD},
    {"GLASS PAD", N33, G_PAD},
    {"CHOIR", N34, G_PAD},
    {"SLOW STRING", N35, G_PAD},
    {"SPACE PAD", N36, G_PAD},
    {"DARK PAD", N37, G_PAD},
    {"SHIMMER", N38, G_PAD},
    {"E PIANO", N39, G_KEYS},
    {"CLAV", N40, G_KEYS},
    {"VIBES", N41, G_KEYS},
    {"POLY KEYS", N42, G_KEYS},
    {"TOY PIANO", N43, G_KEYS},
    {"MARIMBA", N44, G_PLUCK},
    {"KOTO", N45, G_PLUCK},
    {"HARP", N46, G_PLUCK},
    {"STAB", N47, G_PLUCK},
    {"DROP PLUCK", N48, G_PLUCK},
    {"UP ARP", N49, G_ARP},
    {"GATE PAD", N50, G_ARP},
    {"RANDOM ARP", N51, G_ARP},
    {"CHORD STAB", N52, G_ARP},
    {"DOWN ARP", N53, G_ARP},
    {"SLOW SCAN", N54, G_SWEEP},
    {"SPECTRUM", N55, G_SWEEP},
    {"MORPH PAD", N56, G_SWEEP},
    {"TIDES", N57, G_SWEEP},
    {"BREATHING", N58, G_SWEEP},
    {"RISER", N59, G_FX},
    {"LASER", N60, G_FX},
    {"WIND", N61, G_FX},
    {"USB WAH", N62, G_USB},
    {"USB KEYS", N63, G_USB},
    {"USB SWEEP", N64, G_USB},
    {"BEND BASS", N65, G_BASS},
    {"FLIP LEAD", N66, G_LEAD},
    {"MACRO LEAD", N67, G_LEAD},
    {"FM PAD", N68, G_PAD},
    {"WIDE STRING", N69, G_PAD},
    {"MIRROR KEY", N70, G_KEYS},
    {"OLD RECORD", N71, G_KEYS},
    {"NASAL PLUCK", N72, G_PLUCK},
    {"QUANT ARP", N73, G_ARP},
    {"ORDER ARP", N74, G_ARP},
    {"NOTCH SWEEP", N75, G_SWEEP},
    {"KICK", N76, G_PERC},
    {"SNARE", N77, G_PERC},
    {"HI HAT", N78, G_PERC},
    {"TOM DRUM", N79, G_PERC},
    {"USB SINGER", N80, G_USB},
    {"USB RINGER", N81, G_USB},
    {"GRAB PAD", N82, G_USB},
};
/* END GENERATED */

/* ------------------------------------------------------------- settings --- */
#define SET_MAGIC 0x57385334u          /* "W8S4": 0.6 has 82 factory sounds (the user slots moved up by 18) */
#define SET_MAGIC_03 0x57385333u       /* 0.3 to 0.5's: the same, with 64 factory sounds */
#define SET_MAGIC_02 0x57385332u       /* 0.2's: the same, with 16 factory sounds */
typedef struct {
    uint32_t magic;
    int8_t octave, transpose;
    uint8_t slot, usb_prev;            /* usb_prev: USB IN + 1 before a USB sound changed it, 0: none */
    int16_t g[NSAVED];                 /* the grab's settings (after IN REC) are not kept */
    uint8_t seq[16];
} settings_t;
static settings_t set;

static char cur_name[12];
static int cur_slot;                   /* 0..81 factory, 82..111 user */
static uint8_t edited, set_dirty;

static int user_used(int u) { return bank[u / 10].s[u % 10].name[0] != 0; }

static void load_defaults(void)
{
    int i;
    for (i = 0; i < NPATCH; i++)
        eng_p[i] = eng_pdef[i];
}
/* a USB sound sets USB IN; the next other sound (or INIT) puts back what it was, unless USB IN was turned since */
static void usb_put_back(void)
{
    if (set.usb_prev) {
        eng_p[IN_MODE] = (int16_t)(set.usb_prev - 1);
        set.usb_prev = 0;
        set_dirty = 1;
    }
}
static void load_slot(int slot)
{
    int i;
    load_defaults();
    if (slot < NFACT && FACT[slot].group == G_USB) {
        if (!set.usb_prev) set.usb_prev = (uint8_t)(eng_p[IN_MODE] + 1);   /* to put back afterwards */
        set_dirty = 1;
    } else
        usb_put_back();
    if (slot < NFACT) {
        const int16_t *s = FACT[slot].set;
        for (; s[0] >= 0; s += 2)
            eng_p[s[0]] = s[1];
        text_cpy(cur_name, FACT[slot].name);
    } else {
        const patch_t *p = &bank[(slot - NFACT) / 10].s[(slot - NFACT) % 10];
        for (i = 0; i < NPATCH; i++)
            eng_p[i] = p->p[i];
        for (i = 0; i < 11; i++)
            cur_name[i] = p->name[i];
        cur_name[11] = 0;
    }
    for (i = 0; i < NPATCH; i++) {     /* whatever was stored, inside its range */
        if (eng_p[i] < PI[i].lo) eng_p[i] = PI[i].lo;
        if (eng_p[i] > PI[i].hi) eng_p[i] = PI[i].hi;
    }
    cur_slot = slot;
    edited = 0;
    if (set.slot != slot) {
        set.slot = (uint8_t)slot;
        set_dirty = 1;
    }
    eng_arp_clear();
}

static void banks_load(void)
{
    int b, s, i;
    for (b = 0; b < 3; b++) {
        bank_t *k = &bank[b];
        if (plat_store_load(OBJ_BANK0 + (uint32_t)b, k, sizeof *k) < 8 || k->magic != BANK_MAGIC) {
            for (i = 0; i < (int)sizeof *k; i++)
                ((uint8_t *)k)[i] = 0;
            k->magic = BANK_MAGIC;
            k->nparam = NPATCH;
            continue;
        }
        if (k->nparam > 0 && k->nparam < NPATCH) {   /* saved by an older version (0.3: 170 parameters): each
                                          sound moves up to where it sits now, last first, its new parameters at
                                          their defaults */
            uint32_t os = 12u + 2u * k->nparam, ns = (uint32_t)sizeof(patch_t);
            uint8_t *base = (uint8_t *)k->s;
            for (s = 9; s >= 0; s--) {
                uint8_t *src = base + (uint32_t)s * os, *dst = base + (uint32_t)s * ns;
                for (i = (int)os - 1; i >= 0; i--)
                    dst[i] = src[i];
                for (i = k->nparam; i < NPATCH; i++)
                    k->s[s].p[i] = eng_pdef[i];
            }
        }
        k->nparam = NPATCH;
    }
}

static int bank_save(int u)
{
    return plat_store_save(OBJ_BANK0 + (uint32_t)(u / 10), &bank[u / 10], sizeof bank[0]);
}

static void settings_defaults(void)
{
    int i;
    set.magic = SET_MAGIC;
    set.octave = 0;
    set.transpose = 0;
    set.slot = 1;
    set.usb_prev = 0;
    for (i = 0; i < NSAVED; i++)
        set.g[i] = eng_pdef[NPATCH + i];
    for (i = 0; i < 16; i++)
        set.seq[i] = 0;
}

static void settings_save(void)
{
    int i;
    for (i = 0; i < NSAVED; i++)
        set.g[i] = eng_p[NPATCH + i];
    for (i = 0; i < 16; i++)
        set.seq[i] = eng_seq[i];
    if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0)
        set_dirty = 0;
}

void app_init(void)
{
    int i, got;
    eng_init();
    got = plat_store_load(OBJ_SETTINGS, &set, sizeof set);
    if (got == (int)sizeof set && set.magic == SET_MAGIC_02) {
        set.magic = SET_MAGIC;         /* 0.2's settings kept: its user slots (16..45) are 82..111 now */
        if (set.slot >= 16) set.slot = (uint8_t)(set.slot + NFACT - 16);
        set.usb_prev = 0;
        set_dirty = 1;
    } else if (got == (int)sizeof set && set.magic == SET_MAGIC_03) {
        set.magic = SET_MAGIC;         /* 0.3 to 0.5's settings kept: their user slots (64..93) are 82..111 now */
        if (set.slot >= 64) set.slot = (uint8_t)(set.slot + NFACT - 64);
        set_dirty = 1;
    }
    if (got != (int)sizeof set || set.magic != SET_MAGIC || set.usb_prev > IN_CONTROL + 1
        || set.octave < -3 || set.octave > 3 || set.transpose < -12 || set.transpose > 12)
        settings_defaults();
    for (i = 0; i < NSAVED; i++) {
        int v = set.g[i], id = NPATCH + i;
        eng_p[id] = (int16_t)(v < PI[id].lo || v > PI[id].hi ? eng_pdef[id] : v);
    }
    for (i = 0; i < 16; i++)
        eng_seq[i] = set.seq[i] < 128 ? set.seq[i] : 0;
    banks_load();
    if (set.slot >= NFACT + NUSER || (set.slot >= NFACT && !user_used(set.slot - NFACT)))
        set.slot = 1;
    load_slot(set.slot);
    while (eng_tables_update())       /* both tables before the first note */
        ;
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) { eng_render(lr, n, master_q12); }
void app_panic(void) { eng_panic(); }
void app_overload(void) { eng_shed(); }

/* ------------------------------------------------------------------- UI --- */
#define SEL_LONG 600u                  /* SEL held this long alone, then let go: the lower row locks or frees */
static struct {
    int page, sec_page[NSEC];
    char msg[2][24];
    uint32_t msg_until;
    uint32_t keys, btn;
    uint32_t sel_t;                    /* SEL went down; 0 = up */
    uint8_t sel_used;                  /* something else was used while SEL was held: it was SHIFT, not a tap */
    uint8_t row2, sel_hint;            /* 0.3: the lower knob row locked (a long SEL press); its hint shown */
    uint8_t redraw, rec, saving, confirm;
    int rec_pos, rec_count;
    int save_slot, save_cur;
    char save_name[12];
    uint32_t confirm_until;
    int big_id;                        /* the parameter turned last: shown big for a moment */
    uint32_t big_until;
    uint32_t tap_t[4];
    int ntap;
    int last_load, load_hi_t, load_lo_t, limit;
    uint8_t prs[NKEYS];
    int8_t held_note[NKEYS];
    uint32_t last_draw;
    intro_t intro;                     /* 0.4: the start-up animation */
    uint8_t dirty;                     /* 0.5: the bands to draw now (DS_*; redraw: all four) */
    uint8_t lag_band;                  /* the band that shows the knob just turned */
    uint32_t lag_t24, lag_ms;          /* when it was turned (plat_ticks24, plat_ms; 0: none waiting) */
    uint32_t last_anim, last_rows;     /* the moving pictures' last frame; the knob wells' live marks' */
    uint32_t last_frame;               /* any frame's start */
} ui;
/* 0.5: the four bands of the screen, each drawn only when something in it changed */
enum { DS_HEAD = 1, DS_PIC = 2, DS_ROW1 = 4, DS_ROW2 = 8, DS_ALL = 15 };
#define ANIM_MS 32u                    /* the moving pictures: about 30 frames a second (two main-loop frames) */
#define ROWS_MS 66u                    /* the live marks on the knob wells: about 15 */
#define KNOB_MS 16u                    /* a knob's own frame: at most one every 16 ms (as the FM-1's main loop) */

/* 0.5: the screen's own timing, measured as it runs (shown on MASTER's lower row; see the README) */
static struct {
    uint16_t lag[32];                  /* the last 32 knob turns: from the turn read to its value on the screen, in
                                          0.1 ms (the panel's own refresh, up to 16.7 ms more, isn't counted) */
    uint8_t nlag, at;
    uint32_t lag_max;                  /* the most of those 32 */
    uint32_t frames, bands, sec_t, fps, bps;   /* frames and bands drawn, and the last full second's */
    uint32_t draw_us, draw_max_us;     /* the last frame's drawing time (to its last band's start), the most */
    int load_max, load_max_prev;       /* LOAD's most in this 5 s and the last */
    uint32_t lag_sim_ms;               /* (the simulator: the last turn's lag in its own milliseconds) */
    uint32_t tot_frames, tot_bands[4];  /* (since the start: frames, and each band's count) */
    uint32_t load_t;
} perf;

static void lag_note(uint32_t us)
{
    uint32_t i, m = 0, t = us / 100u;
    perf.lag[perf.at] = (uint16_t)(t > 65535u ? 65535u : t);
    perf.at = (uint8_t)((perf.at + 1u) & 31u);
    if (perf.nlag < 32u) perf.nlag++;
    for (i = 0; i < perf.nlag; i++)
        if (perf.lag[i] > m) m = perf.lag[i];
    perf.lag_max = m;
}
static uint32_t lag_avg(void)          /* in 0.1 ms */
{
    uint32_t i, s = 0;
    for (i = 0; i < perf.nlag; i++) s += perf.lag[i];
    return perf.nlag ? (s + perf.nlag / 2u) / perf.nlag : 0u;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static void slot_code(int slot, char *b)
{
    b[0] = slot < NFACT ? 'F' : 'U';
    slot = slot < NFACT ? slot + 1 : slot - NFACT + 1;
    b[1] = (char)('0' + slot / 10);
    b[2] = (char)('0' + slot % 10);
    b[3] = 0;
}

/* 0.5: a knob turned: only the bands that show it are drawn again, its own well first (the band the lag is
 * measured to); the big value in the picture, the * after the name if the sound wasn't edited yet, the wave under
 * the name if it is osc A's table or position */
static void knob_dirty(int id, int was_edited)
{
    int j, band = DS_PIC;
    for (j = 0; j < 8; j++)
        if (page_param(ui.page, j) == id) { band = j < 4 ? DS_ROW1 : DS_ROW2; break; }
    ui.dirty |= (uint8_t)(band | DS_PIC);
    if (!was_edited && edited) ui.dirty |= DS_HEAD;
    if (id == A_POS || id == A_TABLE) ui.dirty |= DS_HEAD;
    ui.lag_band = (uint8_t)band;
}

static void param_change(int id, int d)
{
    int v, lo = PI[id].lo, hi = PI[id].hi, was = edited;
    char t[16];
    if (id < 0)
        return;
    if (id == DL_TIME && eng_p[DL_SYNC]) {   /* 0.3: turning Time frees a synced delay (Sync goes to Off) */
        float sec = 60.0f / eng_bpm() * eng_div_beats(eng_p[DL_SYNC]);   /* 0.4: at the time it was playing */
        int tv = (int)(fm_log2f(sec * 100.0f) / 0.062f + 0.5f);
        eng_p[DL_TIME] = (int16_t)(tv < 0 ? 0 : tv > 100 ? 100 : tv);
        eng_p[DL_SYNC] = 0;
        edited = 1;
        d = 0;                         /* this click only frees it: the time it had stays, then turns smoothly */
    }
    v = eng_p[id] + d;
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    if (v == eng_p[id] && !(id == DL_TIME && d == 0))
        return;
    eng_p[id] = (int16_t)v;
    if (id == IN_MODE) set.usb_prev = 0;     /* turned by hand: stays */
    if (id == GR_GO) {                 /* 0.4: GRAB on arms it (it starts on the next sound), off stops it */
        if (v && eng_p[IN_MODE] < IN_FILTER) {   /* (MIX and OFF don't take the computer's audio: nothing to grab) */
            eng_p[GR_GO] = 0;
            app_say("USB IN TO", "FX BOX FIRST");
            return;
        }
        eng_grab(v);
        app_say("GRAB", v ? (eng_p[GR_TRIG] ? "RECORDING" : "WAITING") : "STOPPED");
    }
    if (id < NPATCH) edited = 1;
    else if (id <= IN_REC) set_dirty = 1;   /* the grab's own settings are not kept */
    ui.big_id = id;
    ui.big_until = plat_ms() + 900u;
    knob_dirty(id, was);
    if (ann_on()) {
        value_text(id, t);
        ann_say(PI[id].name, t, ANN_NOW);
    }
}

static int accel(int id, int e)        /* a fast turn moves big ranges further */
{
    int span = id >= 0 ? PI[id].hi - PI[id].lo : 0;
    if (span >= 60 && (e >= 2 || e <= -2))
        return e * 3;
    return e;
}

static void goto_page(int pg)
{
    if (pg < 0) pg = NPAGE - 1;
    if (pg >= NPAGE) pg = 0;
    ui.page = pg;
    ui.sec_page[PAGES[pg].sec] = pg;
    ui.big_until = 0;
    ui.redraw = 1;
    if (ann_on())
        ann_say(PAGES[pg].title, 0, ANN_NOW);
}

static void section_press(int sec)
{
    int pg = ui.sec_page[sec];
    if (PAGES[ui.page].sec == sec) {   /* already here: its next page (ARP: on and off) */
        if (sec == SEC_ARP) {
            static int16_t last_mode = 1;
            if (eng_p[AR_MODE]) { last_mode = eng_p[AR_MODE]; eng_p[AR_MODE] = 0; }
            else eng_p[AR_MODE] = last_mode;
            edited = 1;
            app_say("ARP", eng_p[AR_MODE] ? ARP_NAME[eng_p[AR_MODE]] : "OFF");
            return;
        }
        pg = ui.page + 1;
        if (pg >= NPAGE || PAGES[pg].sec != sec)
            for (pg = 0; PAGES[pg].sec != sec; pg++)
                ;
    }
    goto_page(pg);
}

/* SEL held and a section button: that section's page gets random values (a new start) */
static uint32_t rnd_state = 0x9E3779B9u;
static uint32_t rnd(void)
{
    rnd_state ^= rnd_state << 13; rnd_state ^= rnd_state >> 17; rnd_state ^= rnd_state << 5;
    return rnd_state;
}
static void randomize(int pg)
{
    int k;
    rnd_state ^= plat_ms() * 2654435761u;
    for (k = 0; k < 8; k++) {
        int id = page_param(pg, k), lo, hi;
        if (id < 0 || id >= NPATCH || id == V_VOLUME || id == A_LEVEL || id == V_VOICES || id == AR_MODE)
            continue;
        lo = PI[id].lo; hi = PI[id].hi;
        if (PI[id].kind == K_OCT || PI[id].kind == K_SEMI) { lo = lo / 2; hi = hi / 2; }
        if (PI[id].kind == K_TABLE) hi = T_GRAB - 1;   /* 0.4: never GRAB WAVE, SAMPLE, USB FM or USB RING by chance */
        if (PI[id].kind == K_WARP) hi = W_INFM - 1;
        eng_p[id] = (int16_t)(lo + (int)(rnd() % (uint32_t)(hi - lo + 1)));
    }
    edited = 1;
    app_say("RANDOM", PAGES[pg].title);
}

static void octave_step(int d)
{
    int o = set.octave + d;
    char t[8];
    if (o < -3 || o > 3)
        return;
    set.octave = (int8_t)o;
    set_dirty = 1;
    sint_text(o, t);
    app_say("OCTAVE", t);
}
static void transpose_step(int d)
{
    int o = set.transpose + d;
    char t[8];
    if (o < -12 || o > 12)
        return;
    set.transpose = (int8_t)o;
    set_dirty = 1;
    sint_text(o, t);
    app_say("TRANSPOSE", t);
}

static void tap_tempo(void)
{
    uint32_t now = plat_ms();
    if (ui.ntap && now - ui.tap_t[(ui.ntap - 1) & 3] > 2000u)
        ui.ntap = 0;
    ui.tap_t[ui.ntap & 3] = now;
    ui.ntap++;
    if (ui.ntap >= 2) {
        int n = ui.ntap > 4 ? 4 : ui.ntap;
        uint32_t span = now - ui.tap_t[(ui.ntap - n) & 3];
        int bpm = (int)(60000u * (uint32_t)(n - 1) / (span ? span : 1u));
        char t[8];
        if (bpm < 40) bpm = 40;
        if (bpm > 240) bpm = 240;
        eng_p[SQ_BPM] = (int16_t)bpm;
        set_dirty = 1;
        int_text(bpm, t);
        app_say("TAP TEMPO", t);
    } else {
        app_say("TAP TEMPO", "TAP AGAIN");
    }
}

static int seq_empty(void)
{
    int i;
    for (i = 0; i < 16; i++)
        if (eng_seq[i]) return 0;
    return 1;
}

/* saving: PRESET picks the slot, K1 / K2 the name's letters, SAVE stores, any other button leaves */
static const char CHARS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+&#";
static void save_begin(void)
{
    int i;
    ui.saving = 1;
    ui.save_slot = cur_slot >= NFACT ? cur_slot - NFACT : 0;
    if (cur_slot < NFACT)
        for (i = 0; i < NUSER; i++)
            if (!user_used(i)) { ui.save_slot = i; break; }
    for (i = 0; i < 11; i++)
        ui.save_name[i] = ' ';
    for (i = 0; i < 11 && cur_name[i]; i++)
        ui.save_name[i] = cur_name[i];
    ui.save_name[11] = 0;
    ui.save_cur = 0;
    ui.redraw = 1;
    app_say("SAVE TO", "PRESET PICKS");
}
static void save_commit(void)
{
    patch_t *p = &bank[ui.save_slot / 10].s[ui.save_slot % 10];
    int i, end = 10;
    while (end >= 0 && ui.save_name[end] == ' ')
        end--;
    for (i = 0; i < 12; i++)
        p->name[i] = 0;
    for (i = 0; i <= end; i++)
        p->name[i] = ui.save_name[i];
    if (!p->name[0]) text_cpy(p->name, "SOUND");
    for (i = 0; i < NPATCH; i++)
        p->p[i] = eng_p[i];
    ui.saving = 0;
    if (bank_save(ui.save_slot) == 0) {
        char c[4];
        cur_slot = NFACT + ui.save_slot;
        for (i = 0; i < 12; i++)
            cur_name[i] = p->name[i];
        edited = 0;
        set.slot = (uint8_t)cur_slot;
        settings_save();
        slot_code(cur_slot, c);
        app_say("SAVED", c);
    } else {
        app_say("SAVE", "FAILED");
    }
}
static void save_char(int d)
{
    int n = (int)sizeof CHARS - 1, i, c = 0;
    for (i = 0; i < n; i++)
        if (CHARS[i] == ui.save_name[ui.save_cur]) c = i;
    c = ((c + d) % n + n) % n;
    ui.save_name[ui.save_cur] = CHARS[c];
    ui.redraw = 1;
}

static void preset_step(int d)
{
    int s = cur_slot, tries = NFACT + NUSER;
    char c[4];
    do {
        s += d > 0 ? 1 : -1;
        if (s >= NFACT + NUSER) s = 0;
        if (s < 0) s = NFACT + NUSER - 1;
    } while (s >= NFACT && !user_used(s - NFACT) && --tries);
    load_slot(s);
    slot_code(s, c);
    app_say(c, cur_name);
    ui.msg_until = 0;                  /* (0.3: the top line already shows it; the screen reader still says it) */
}

static void step_record(int note)
{
    char t[8];
    eng_seq[ui.rec_pos] = (uint8_t)note;
    ui.rec_count++;
    if (ui.rec_count <= 16)            /* the length follows the steps entered */
        eng_p[SQ_LEN] = (int16_t)ui.rec_count;
    ui.rec_pos = (ui.rec_pos + 1) % 16;
    set_dirty = 1;
    int_text(ui.rec_pos + 1, t);
    app_say(note ? "STEP" : "REST", t);
}

static void button(int k)
{
    int shift = ui.sel_t != 0;
    if (shift) ui.sel_used = 1;
    if (ui.saving && k != B_SAVE && k != B_SEL) {
        ui.saving = 0;
        app_say("SAVE", "LEFT");
        return;
    }
    if (ui.confirm && k != ui.confirm) ui.confirm = 0;
    switch (k) {
    case B_HOME: case B_EDIT: case B_GLO: case B_ENV: case B_LFO: case B_FX: {
        int sec = k == B_HOME ? SEC_OSCA : k == B_EDIT ? SEC_OSCB : k == B_GLO ? SEC_FILT : k == B_ENV ? SEC_ENV
                : k == B_LFO ? SEC_LFO : SEC_FX;
        if (shift) randomize(PAGES[ui.page].sec == sec ? ui.page : ui.sec_page[sec]);
        else section_press(sec);
        break;
    }
    case B_ARP:
        if (shift) {
            eng_p[AR_LATCH] = (int16_t)!eng_p[AR_LATCH];
            if (!eng_p[AR_LATCH]) eng_arp_clear();
            edited = 1;
            app_say("LATCH", eng_p[AR_LATCH] ? "ON" : "OFF");
        } else section_press(SEC_ARP);
        break;
    case B_SEQ:
        if (shift) {
            if (ui.confirm == B_SEQ && plat_ms() < ui.confirm_until) {
                int i;
                for (i = 0; i < 16; i++) eng_seq[i] = 0;
                ui.confirm = 0;
                set_dirty = 1;
                eng_seq_play(0);
                app_say("SEQUENCE", "CLEARED");
            } else {
                ui.confirm = B_SEQ; ui.confirm_until = plat_ms() + 2000u;
                app_say("CLEAR SEQ?", "AGAIN: YES");
            }
        } else section_press(SEC_SEQ);
        break;
    case B_PLAY:
        if (shift) tap_tempo();
        else if (eng_seq_playing()) { eng_seq_play(0); app_say("SEQUENCER", "STOP"); }
        else if (seq_empty()) app_say("NO STEPS", "REC TO ADD");
        else { eng_seq_play(1); app_say("SEQUENCER", "PLAY"); }
        break;
    case B_REC:
        if (shift) { eng_panic(); eng_arp_clear(); app_say("ALL NOTES", "OFF"); }
        else {
            ui.rec = !ui.rec;
            if (ui.rec) { ui.rec_pos = 0; ui.rec_count = 0; goto_page(PG_SEQ); app_say("STEP REC", "PLAY KEYS"); }
            else app_say("STEP REC", "DONE");
        }
        break;
    case B_SAVE:
        if (ui.saving) save_commit();
        else if (shift) {
            if (ui.confirm == B_SAVE && plat_ms() < ui.confirm_until) {
                load_defaults();
                usb_put_back();
                eng_p[A_POS] = 67;     /* a plain saw to start from */
                text_cpy(cur_name, "INIT");
                edited = 1;
                ui.confirm = 0;
                app_say("INIT", "SOUND");
            } else {
                ui.confirm = B_SAVE; ui.confirm_until = plat_ms() + 2000u;
                app_say("INIT SOUND?", "AGAIN: YES");
            }
        } else save_begin();
        break;
    case B_OCTDN: if (shift) transpose_step(-1); else octave_step(-1); break;
    case B_OCTUP: if (shift) transpose_step(1); else octave_step(1); break;
    }
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, now = plat_ms();
    int32_t e;
    int shift;
    touch_poll();
    keys = touch_keys();
    if (intro_running(&ui.intro)) {    /* 0.4: anything ends the animation; a key still plays, a button or a
                                          knob does nothing else */
        uint32_t i;
        int any = (keys & ~ui.keys) != 0;
        if (btn & ~ui.btn) {
            any = 1;
            ui.btn = btn;              /* (taken: its release does nothing either) */
            if (btn >> B_SEL & 1u) ui.sel_used = 1;
        }
        for (i = 0; i < NE; i++)
            if (plat_enc((int)i)) any = 1;
        if (any) intro_skip(&ui.intro);
    }
    /* SEL: held, it is SHIFT; tapped alone, the SUB / VOICE / MATRIX pages */
    if ((btn >> B_SEL & 1u) && !(ui.btn >> B_SEL & 1u)) {
        ui.sel_t = now ? now : 1u;
        ui.sel_used = 0;
        ui.redraw = 1;
    } else if (!(btn >> B_SEL & 1u) && (ui.btn >> B_SEL & 1u)) {
        if (!ui.sel_used && now - ui.sel_t < 400u && !ui.saving)
            section_press(SEC_MIX);
        else if (!ui.sel_used && now - ui.sel_t >= SEL_LONG && !ui.saving) {   /* held alone: lock or free the lower row */
            ui.row2 = !ui.row2;
            if (ui.row2) app_say("LOWER ROW", "LOCKED");
            else app_say("TOP ROW", "BACK");
        }
        ui.sel_t = 0;
        ui.sel_hint = 0;
        ui.redraw = 1;
    }
    shift = ui.sel_t != 0;
    if (shift && !ui.sel_used && !ui.sel_hint && now - ui.sel_t >= SEL_LONG) {
        ui.sel_hint = 1;               /* the screen says "let go to lock" */
        ui.redraw = 1;
    }
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            int note = 53 + (int)k + 12 * set.octave + set.transpose, v = touch_vel(k);
            if (note < 0) note = 0;
            if (note > 127) note = 127;
            ui.held_note[k] = (int8_t)note;
            ui.prs[k] = 0;
            if (shift) ui.sel_used = 1;
            if (ui.rec) {
                step_record(shift ? 0 : note);
                if (shift) { ui.held_note[k] = -1; continue; }
            }
            eng_key(note, v ? v : 100);
            plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)note << 16 | (uint32_t)(v ? v : 100) << 24, TO_USB);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            int note = ui.held_note[k];
            if (note >= 0) {
                eng_key(note, 0);
                plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)note << 16, TO_USB);
            }
            ui.held_note[k] = -1;
        } else if ((keys & bit) && ui.held_note[k] >= 0 && touch_pressure(k) != ui.prs[k]) {
            ui.prs[k] = touch_pressure(k);
            eng_press(ui.held_note[k], ui.prs[k]);
        }
    }
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if ((btn & bit) && !(ui.btn & bit) && k != B_SEL)
            button((int)k);
    }
    /* the encoders */
    for (k = 0; k < NE; k++) {
        if ((e = plat_enc((int)k)) == 0)
            continue;
        if (shift) ui.sel_used = 1;
        if (!ui.lag_t24) {             /* 0.5: the turn's time, for the knob-to-screen lag */
            ui.lag_t24 = plat_ticks24() | 1u;
            ui.lag_ms = now;
            ui.lag_band = DS_PIC;
        }
        if (ui.saving) {
            ui.redraw = 1;
            if (k == EN_PRESET) {
                char c[4];
                ui.save_slot = ((ui.save_slot + (e > 0 ? 1 : -1)) % NUSER + NUSER) % NUSER;
                slot_code(NFACT + ui.save_slot, c);
                app_say("SAVE TO", c);
            } else if (k == EN_K1) {
                ui.save_cur += e > 0 ? 1 : -1;
                if (ui.save_cur < 0) ui.save_cur = 0;
                if (ui.save_cur > 10) ui.save_cur = 10;
            } else if (k == EN_K2) {
                save_char(e);
            }
            continue;
        }
        switch (k) {
        case EN_SELECT:
            if (shift) param_change(B_POS, accel(B_POS, e));
            else goto_page(ui.page + (e > 0 ? 1 : -1));
            break;
        case EN_ALGO:
            if (shift) param_change(F_RES, accel(F_RES, e));
            else param_change(F_CUT, accel(F_CUT, e));
            break;
        case EN_PRESET:
            if (shift) param_change(A_POS, accel(A_POS, e));
            else preset_step(e);
            break;
        default: {
            int kk = (int)(k - EN_K1) + (shift || ui.row2 ? 4 : 0);
            if (ui.page == PG_MATRIX && kk == 0) {
                char t[4];
                mslot = ((mslot + (e > 0 ? 1 : -1)) % 8 + 8) % 8;
                int_text(mslot + 1, t);
                app_say("SLOT", t);
            } else {
                int id = page_param(ui.page, kk);
                param_change(id, accel(id, e));
            }
        }
        }
    }
    if (btn != ui.btn)
        ui.redraw = 1;
    else if (keys != ui.keys)          /* 0.5: a key: the footer (the voices); the pictures move on their own */
        ui.dirty |= DS_ROW2;
    if (ui.lag_t24 && !ui.redraw && !ui.dirty)
        ui.lag_t24 = 0;                /* (a turn that changed nothing: nothing to time) */
    ui.keys = keys;
    ui.btn = btn;
    {
        uint32_t lit = 1u << SEC_BTN[PAGES[ui.page].sec];
        if (shift || ui.row2) lit |= 1u << B_SEL;
        if (edited || set_dirty || ui.saving) lit |= 1u << B_SAVE;
        if (eng_arp_on()) lit |= 1u << B_ARP;
        if (ui.rec) lit |= 1u << B_REC;
        if (eng_seq_playing()) lit |= 1u << B_PLAY;
        plat_glow(1);
        plat_play_red(ui.rec);
        plat_leds(lit, keys);
    }
}

static void screen(uint32_t now);
/* 0.5: between frames: a knob turned is drawn at once (its own band first), not at the next frame */
void app_input_only(void)
{
    uint32_t now;
    input();
    now = plat_ms();
    if (ui.lag_t24 && (ui.dirty || ui.redraw) && !intro_running(&ui.intro) && now - ui.last_frame >= KNOB_MS)
        screen(now);
}

/* ---------------------------------------------------------------- screen --- */
/* 0.3's look (design plan: graphite ground, slate knob wells, teal for what sounds and what
 * turns, paper for "this one", fog for context; alarm red only for LOAD and REC). Every line
 * that is sound (the wave under the name, the page's curve) gets a one-pixel teal-dim glow. */
#define T_BG RGB(0x1F, 0x25, 0x29)      /* graphite: the ground */
#define T_WELL RGB(0x2C, 0x35, 0x3A)    /* slate: a live knob's well */
#define T_WOFF RGB(0x25, 0x2C, 0x30)    /* a knob well not live */
#define T_REC RGB(0x17, 0x1C, 0x1F)     /* recess: the picture's well */
#define T_ETCH RGB(0x44, 0x52, 0x5A)    /* rules, empty tracks */
#define T_MUTE RGB(0x62, 0x70, 0x76)    /* labels not live */
#define T_FOG RGB(0x8F, 0xA1, 0xA7)     /* labels, context */
#define T_TEAL RGB(0x3E, 0xDC, 0xC8)    /* live values, curves */
#define T_GLOW RGB(0x16, 0x5E, 0x55)    /* teal-dim: glow, the slot chip */
#define T_PAPER RGB(0xE7, 0xF0, 0xEE)   /* the name, the value being turned */
#define T_ALARM RGB(0xFF, 0x6A, 0x5C)   /* LOAD over 80 %, REC */

/* the screen's words in sentence case: acronyms, words with a digit and single letters stay
 * as they are ("OSC A UNISON" -> "Osc A unison", "LFO1 RATE" -> "LFO1 rate", "FM BASS" ->
 * "FM bass"); the tables and saved names are unchanged */
static const char *say_as(const char *s, int cap)
{
    static const char *const KEEP[] = {"LFO", "FM", "PWM", "USB", "EQ", "BPM", "FX", "S&H", "MIDI", "AM", "RM", "OS"};
    static char buf[4][32];
    static int at;
    char *o = buf[at = (at + 1) & 3];
    int i = 0, first = cap;
    while (*s && i < 31) {
        const char *e = s;
        int n, keep = 0, k, j;
        while (*e && *e != ' ') e++;
        n = (int)(e - s);
        if (n == 1) keep = 1;
        for (j = 0; j < n; j++)
            if (s[j] >= '0' && s[j] <= '9') keep = 1;
        for (k = 0; !keep && k < (int)(sizeof KEEP / sizeof KEEP[0]); k++) {
            for (j = 0; j < n && KEEP[k][j] == s[j]; j++)
                ;
            if (j == n && !KEEP[k][j]) keep = 1;
        }
        for (j = 0; j < n && i < 31; j++) {
            char c = s[j];
            if (!keep && !(first && j == 0) && c >= 'A' && c <= 'Z') c = (char)(c + 32);
            if (first && j == 0 && c >= 'a' && c <= 'z') c = (char)(c - 32);
            o[i++] = c;
        }
        if (n) first = 0;
        s = e;
        while (*s == ' ' && i < 31) { o[i++] = ' '; s++; }
    }
    o[i] = 0;
    return o;
}

static const char *say(const char *s) { return say_as(s, 1); }

static int32_t say_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    return cv_text(x, y, f, say(s), c);
}

/* a well: a filled box with its corners knocked back to the colour around it */
static void well(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, uint16_t around)
{
    cv_rect(x, y, w, h, c);
    cv_pset(x, y, around); cv_pset(x + w - 1, y, around);
    cv_pset(x, y + h - 1, around); cv_pset(x + w - 1, y + h - 1, around);
}

/* a curve through n points, glow first (a pixel above and below), then the line */
#define NPT 120
static int16_t pt_x[NPT], pt_y[NPT];
static void curve(int n, uint16_t c)
{
    int i;
    for (i = 1; i < n; i++) {
        cv_line(pt_x[i - 1], pt_y[i - 1] - 1, pt_x[i], pt_y[i] - 1, T_GLOW);
        cv_line(pt_x[i - 1], pt_y[i - 1] + 1, pt_x[i], pt_y[i] + 1, T_GLOW);
    }
    for (i = 1; i < n; i++)
        cv_line(pt_x[i - 1], pt_y[i - 1], pt_x[i], pt_y[i], c);
}

/* ------------------------------------------------------------ 0.5: live --- */
/* What the sound is doing now (the engine's snapshot, a block old at most): every picture and knob well that has a
 * live side draws it. A knob's set value stays the teal bar; where the sound has it now is a paper mark on the same
 * bar, with a teal-dim stretch between the two. */
static const eng_live_t *LV;           /* read once a frame */

static float clampv(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

/* the parameter's value as the sound plays it now, in the knob's own units; 1 if that differs from the knob */
static int live_val(int id, float *out)
{
    const eng_live_t *L = LV ? LV : eng_live();
    float d, v;
    int s;
    if (!L->on) return 0;
    switch (id) {
    case A_POS: d = L->d[D_A_POS] * 100.0f; break;
    case B_POS: d = L->d[D_B_POS] * 100.0f; break;
    case A_WAMT: d = L->d[D_A_WARP] * 100.0f; break;
    case B_WAMT: d = L->d[D_B_WARP] * 100.0f; break;
    case A_LEVEL: d = L->d[D_A_LEVEL] * 100.0f; break;
    case B_LEVEL: d = L->d[D_B_LEVEL] * 100.0f; break;
    case A_DET: d = L->d[D_A_DET] * 100.0f; break;
    case B_DET: d = L->d[D_B_DET] * 100.0f; break;
    case SUB_LEVEL: d = L->d[D_SUB] * 100.0f; break;
    case NOISE_LEVEL: d = L->d[D_NOISE] * 100.0f; break;
    case F_RES: d = L->d[D_RES] * 100.0f; break;
    case F_DRIVE: d = L->d[D_DRIVE] * 100.0f; break;
    case F_MIX: d = L->d[D_FMIX] * 100.0f; break;
    case L1_RATE: case L2_RATE: case L3_RATE:
        if (eng_p[id + 1]) return 0;   /* (synced: the rate knob isn't used) */
        d = L->d[D_L1RATE + (id - L1_RATE) / (L2_RATE - L1_RATE)] * (4.0f * 127.0f / 11.0f);
        break;
    case F_CUT:
        v = clampv(L->cut, (float)PI[id].lo, (float)PI[id].hi);
        *out = v;
        return fm_fabsf(v - (float)eng_p[id]) >= 0.5f;
    default:
        s = id - M1_SRC;               /* a matrix slot's amount: where its source pushes now */
        if (s >= 0 && s < 24 && s % 3 == 2) {
            *out = clampv(L->mod[s / 3] * 100.0f, -100.0f, 100.0f);
            return eng_p[id] != 0 && eng_p[id - 2] != 0 && eng_p[id - 1] != 0;
        }
        return 0;
    }
    v = clampv((float)eng_p[id] + d, (float)PI[id].lo, (float)PI[id].hi);
    *out = v;
    return fm_fabsf(v - (float)eng_p[id]) >= 0.5f;
}

/* x of a value v on a bar from x over w for id (bipolar: from the middle) */
static int32_t bar_x(int32_t x, int32_t w, int id, float v)
{
    int lo = PI[id].lo, hi = PI[id].hi;
    if (lo < 0 && hi > 0 && PI[id].kind != K_OCT)
        return x + w / 2 + (int32_t)(v * (float)(w / 2) / (float)(v < 0.0f ? -lo : hi));
    return x + (int32_t)((v - (float)lo) * (float)w / (float)(hi - lo));
}

/* the shapes a knob picks, drawn instead of their names: LFO shapes, the sub's wave, the filter's response, the
 * envelopes' curve. w x h at x, y; 1 if it drew one */
static int shape_glyph(int32_t x, int32_t y, int32_t w, int32_t h, int id, uint16_t c)
{
    int kind = PI[id].kind, v = eng_p[id], i, n = w;
    int32_t m = y + h / 2, a = h / 2;
    if (kind != K_LSHAPE && kind != K_SUBW && kind != K_FTYPE && !(kind == K_BIP && (id == E1_CURVE || id == E2_CURVE
                                                                                         || id == E3_CURVE)))
        return 0;
    if (n > NPT) n = NPT;
    for (i = 0; i < n; i++) {
        float p = (float)i / (float)(n - 1), q = p * 2.0f - (float)(int)(p * 2.0f), u = 0.0f;   /* two cycles */
        if (i == n - 1) q = 1.0f;
        if (kind == K_LSHAPE || kind == K_SUBW) {
            int sh = kind == K_SUBW ? (v == 0 ? 0 : v == 1 ? 1 : v == 2 ? 2 : 4) : v;
            static const int8_t SH[8] = {60, -50, 80, -20, 30, -90, 40, 70};   /* S&H and smooth: a fixed walk */
            int st = (int)(p * 8.0f) & 7, st2 = (st + 1) & 7;
            float f = p * 8.0f - (float)(int)(p * 8.0f);
            switch (sh) {
            case 0: u = fm_sin_turns(q); break;
            case 1: u = 4.0f * fm_fabsf(q - 0.5f) - 1.0f; break;
            case 2: u = 2.0f * q - 1.0f; break;
            case 3: u = 1.0f - 2.0f * q; break;
            case 4: u = q < 0.5f ? 1.0f : -1.0f; break;
            case 5: u = (float)SH[st] * 0.01f; break;
            case 6: u = ((float)SH[st] + (float)(SH[st2] - SH[st]) * f * f * (3.0f - 2.0f * f)) * 0.01f; break;
            default: u = q < 0.25f ? 1.0f : -1.0f;
            }
            pt_y[i] = (int16_t)(m - (int32_t)(u * (float)(a - 1)));
        } else if (kind == K_FTYPE) {  /* the response: gain over frequency, a peak at the cutoff */
            float r = (p - 0.55f) * 8.0f, g, pk = 0.9f * fm_expf(-r * r * 6.0f);
            switch (v) {
            case FT_LP12: case FT_LP24: g = r < 0.0f ? 0.0f : -r * (v == FT_LP24 ? 1.6f : 0.8f); g += pk; break;
            case FT_HP12: case FT_HP24: g = r > 0.0f ? 0.0f : r * (v == FT_HP24 ? 1.6f : 0.8f); g += pk; break;
            case FT_BP12: case FT_BP24: g = -fm_fabsf(r) * (v == FT_BP24 ? 1.2f : 0.6f) + pk; break;
            case FT_NOTCH: g = -2.4f * fm_expf(-r * r * 5.0f); break;
            case FT_PEAK: g = 1.2f * fm_expf(-r * r * 5.0f); break;
            default: g = 0.0f;
            }
            pt_y[i] = (int16_t)clampv((float)(y + 3) - g * (float)(h - 4) * 0.45f, (float)y, (float)(y + h - 1));
        } else {                       /* an envelope's curve: one rise and fall */
            float c = (float)v * 0.01f, e = 1.0f + 4.0f * fm_fabsf(c), t = p < 0.3f ? p / 0.3f : 1.0f - (p - 0.3f) / 0.7f;
            if (e > 1.001f) t = c < 0.0f ? fm_powf(t, e) : 1.0f - fm_powf(1.0f - t, e);
            pt_y[i] = (int16_t)(y + h - 1 - (int32_t)(t * (float)(h - 1)));
        }
        pt_x[i] = (int16_t)(x + i);
    }
    if (kind == K_FTYPE && v == FT_OFF) {
        cv_rect(x, m, w, 1, c);
        return 1;
    }
    for (i = 1; i < n; i++)
        cv_line(pt_x[i - 1], pt_y[i - 1], pt_x[i], pt_y[i], c);
    return 1;
}

static void bar(int32_t x, int32_t y, int32_t w, int id)
{
    int lo = PI[id].lo, hi = PI[id].hi, v = eng_p[id];
    int32_t f, sx, lx;
    float lv;
    cv_rect(x, y, w, 3, T_ETCH);
    if (hi <= lo) return;
    if (lo < 0 && hi > 0 && PI[id].kind != K_OCT) {   /* bipolar: from the middle */
        int32_t m = x + w / 2;
        cv_rect(m, y - 1, 1, 5, T_FOG);
        f = (int32_t)v * (w / 2) / (v < 0 ? -lo : hi);
        if (f >= 0) cv_rect(m, y, f ? f : 1, 3, T_TEAL);
        else cv_rect(m + f, y, -f, 3, T_TEAL);
        sx = m + f;
    } else {
        f = (int32_t)(v - lo) * w / (hi - lo);
        cv_rect(x, y, f ? f : 1, 3, T_TEAL);
        sx = x + f;
    }
    if (live_val(id, &lv)) {           /* 0.5: where the sound has it now */
        lx = bar_x(x, w, id, lv);
        if (lx < x) lx = x;
        if (lx > x + w - 2) lx = x + w - 2;
        if (lx > sx) cv_rect(sx, y, lx - sx, 3, T_GLOW);
        else if (lx < sx) cv_rect(lx, y, sx - lx, 3, T_GLOW);
        cv_rect(lx, y - 2, 2, 7, T_PAPER);
    }
}

/* a knob's well: its job, its value, a bar along the bottom edge. 0.5: a shape instead of the shape's name; on an
 * envelope page the stage the sound is in lights its knob's label */
#define WELL_W 56
#define WELL_H 42
static int env_stage_of(int id)        /* the envelope stage a knob sets (ES_ numbers as eng_live_t's), else 0 */
{
    int e, k;
    for (e = 0; e < 3; e++) {
        int b = E1_ATK + e * (E2_ATK - E1_ATK);
        k = id - b;
        if (k >= 0 && k < 6) {
            static const uint8_t ST[6] = {2, 4, 5, 6, 1, 3};   /* attack, decay, sustain, release, delay, hold */
            return ST[k] | (e << 4);
        }
    }
    return 0;
}
static void cell(int32_t x, int32_t y, int id, int lit)
{
    char t[16];
    const felucca_font_t *f = &FONT_B;
    const char *v;
    uint16_t lab = lit ? T_FOG : T_MUTE;
    int st;
    well(x, y, WELL_W, WELL_H, lit ? T_WELL : T_WOFF, T_BG);
    if (id < 0) {
        cv_rect(x + 4, y + 20, 10, 1, T_ETCH);
        return;
    }
    if ((st = env_stage_of(id)) && LV && LV->on && LV->es[st >> 4] == (st & 15))
        lab = T_TEAL;                  /* this stage is playing now */
    say_text(x + 4, y + 2, &FONT_XS, short_name(id), lab);
    if (shape_glyph(x + 5, y + 19, WELL_W - 10, 13, id, lit ? T_PAPER : T_MUTE)) {
        if (PI[id].kind == K_FTYPE && eng_p[id] != FT_OFF) {   /* the slope's 12 or 24 */
            const char *n = FTYPE_NAME[eng_p[id] % NFT];
            if (n[2] >= '0' && n[2] <= '9')
                cv_text(x + WELL_W - 4 - text_w(&FONT_XS, n + 2), y + 2, &FONT_XS, n + 2, lit ? T_TEAL : T_MUTE);
        }
    } else {
        value_text(id, t);
        v = say(t);
        if (text_w(f, v) > WELL_W - 7) f = &FONT_XS;
        cv_text(x + 4, y + 17, f, v, lit ? T_PAPER : T_MUTE);
    }
    if (lit) bar(x + 4, y + 36, WELL_W - 8, id);
    else cv_rect(x + 4, y + 37, WELL_W - 8, 1, T_ETCH);
}

/* 0.5: a read-only well (MASTER's lower row): what the screen and the engine measure, label above, value under */
static void readout(int32_t x, int32_t y, const char *label, const char *val, int alarm)
{
    well(x, y, WELL_W, WELL_H, T_WOFF, T_BG);
    cv_text(x + 4, y + 2, &FONT_XS, label, T_MUTE);
    cv_text(x + 4, y + 17, text_w(&FONT_B, val) > WELL_W - 7 ? &FONT_XS : &FONT_B, val, alarm ? T_ALARM : T_FOG);
    cv_rect(x + 4, y + 37, WELL_W - 8, 1, T_ETCH);
}
static void ms_text(uint32_t tenths, char *b)   /* 0.1 ms -> "9.4 ms", "23 ms" */
{
    char o[8];
    int_text((int32_t)(tenths / 10u), b);
    if (tenths < 100u) {
        o[0] = '.'; o[1] = (char)('0' + tenths % 10u); o[2] = 0;
        text_cat(b, o);
    }
    text_cat(b, " ms");
}

/* the picture strip: a recessed well, the curve inside it */
static void recess(void)
{
    well(4, 1, 232, 58, T_REC, T_BG);
}

/* the position the sound plays osc o's table at now (0..100), the knob's if nothing moves it */
static float live_pos(int o)
{
    float v;
    return live_val(o ? B_POS : A_POS, &v) ? v : (float)eng_p[o ? B_POS : A_POS];
}

/* a dot on a picture: paper, its corners knocked back, a teal-dim ring */
static void dot(int32_t x, int32_t y)
{
    well(x - 3, y - 3, 7, 7, T_GLOW, T_REC);
    well(x - 2, y - 2, 5, 5, T_PAPER, T_GLOW);
}

static void draw_wave(int osc)
{
    float lp = live_pos(osc);
    int pos = eng_p[osc ? B_POS : A_POS] * 31 / 100, fr = (int)(lp * 31.0f / 100.0f + 0.5f), i;
    const int16_t *w = eng_frame(osc, fr);
    cv_rect(10, 27, 220, 1, T_ETCH);                  /* the zero line */
    if (eng_p[osc ? B_TABLE : A_TABLE] == T_SAMPLE) { /* 0.4: the grab it plays, and where it starts */
        static uint8_t col[220];
        int e = eng_p[SM_END];
        if (eng_grab_secs() <= 0.0f) {
            cv_text(12, 18, &FONT_XS, "Nothing grabbed yet: see Sampler", T_MUTE);
            return;
        }
        eng_grab_view(col, 220);
        for (i = 0; i < 220; i++) {
            int h = col[i] * 20 / 255;
            cv_rect(10 + i, 27 - h, 1, 2 * h + 1, T_GLOW);
            cv_pset(10 + i, 27 - h, T_TEAL);
            cv_pset(10 + i, 27 + h, T_TEAL);
        }
        cv_rect(10, 53, 220, 2, T_ETCH);
        cv_rect(10 + (int32_t)(lp * (float)e * 219.0f / 10000.0f), 50, 2, 8, T_PAPER);
        cv_rect(10 + e * 219 / 100, 50, 1, 8, T_FOG);
        return;
    }
    if (!w) {
        cv_text(92, 18, &FONT_B, "Building", T_FOG);
        return;
    }
    for (i = 0; i <= 64; i++) {
        pt_x[i] = (int16_t)(10 + i * 220 / 64);
        pt_y[i] = (int16_t)(27 - (int32_t)w[i & 63] * 21 / 32768);
    }
    curve(65, T_TEAL);
    cv_rect(10, 53, 220, 2, T_ETCH);                  /* where in the table: frame 0 .. 31 (the knob) */
    cv_rect(10, 53, 4 + pos * 216 / 31, 2, T_PAPER);
    if (fr != pos) {                                  /* 0.5: and where the sound has it now */
        int32_t a = 10 + 4 + pos * 216 / 31, b = 10 + 4 + fr * 216 / 31;
        cv_rect(a < b ? a : b, 53, a < b ? b - a : a - b, 2, T_GLOW);
        cv_rect(b - 1, 50, 2, 8, T_TEAL);
    }
}

/* the inverse of the envelopes' curve: where along a stage a level k (0..1 of the way) is */
static float env_inv(float k, float c)
{
    float e = 1.0f + 4.0f * fm_fabsf(c);
    k = clampv(k, 0.0f, 1.0f);
    if (e <= 1.001f || k <= 0.0f || k >= 1.0f) return k;
    return c < 0.0f ? fm_powf(k, 1.0f / e) : 1.0f - fm_powf(1.0f - k, 1.0f / e);
}
static float env_crv(float t, float c)
{
    float e = 1.0f + 4.0f * fm_fabsf(c);
    if (e <= 1.001f) return t;
    return c < 0.0f ? fm_powf(t, e) : 1.0f - fm_powf(1.0f - t, e);
}

/* 0.5: the envelope as it is set (its curve too), and the sound's own place on it: a dot at its level, and the
 * level itself as a bar at the right */
static void draw_env(int e)
{
    int b = E1_ATK + e * (E2_ATK - E1_ATK), n = 0, i;
    float c = (float)eng_p[b + 6] * 0.01f, sus = (float)eng_p[b + 2] * 0.01f, sc = 1.0f;
    float seg[6], x0[7];
    seg[0] = (float)eng_p[b + 4] / 4.0f; seg[1] = 4.0f + (float)eng_p[b] / 3.0f; seg[2] = (float)eng_p[b + 5] / 4.0f;
    seg[3] = (float)eng_p[b + 1] / 3.0f; seg[4] = 40.0f; seg[5] = (float)eng_p[b + 3] / 3.0f;
    {
        float tot = seg[0] + seg[1] + seg[2] + seg[3] + seg[4] + seg[5];
        if (tot > 212.0f) sc = 212.0f / tot;          /* (long times: the whole shape still fits) */
    }
    x0[0] = 10.0f;
    for (i = 0; i < 6; i++) x0[i + 1] = x0[i] + seg[i] * sc;
#define EP(X, L) do { pt_x[n] = (int16_t)(X); pt_y[n] = (int16_t)(52.0f - (L) * 44.0f); n++; } while (0)
    cv_rect(10, 52, 214, 1, T_ETCH);
    EP(x0[0], 0.0f);
    EP(x0[1], 0.0f);
    for (i = 1; i <= 12; i++) { float t = (float)i / 12.0f; EP(x0[1] + (x0[2] - x0[1]) * t, env_crv(t, c)); }
    EP(x0[3], 1.0f);
    for (i = 1; i <= 12; i++) { float t = (float)i / 12.0f; EP(x0[3] + (x0[4] - x0[3]) * t, sus + (1.0f - sus) * (1.0f - env_crv(t, c))); }
    EP(x0[5], sus);
    for (i = 1; i <= 12; i++) { float t = (float)i / 12.0f; EP(x0[5] + (x0[6] - x0[5]) * t, sus * (1.0f - env_crv(t, c))); }
#undef EP
    curve(n, T_TEAL);
    if (LV && LV->on && LV->es[e]) {   /* where the sound is on it now */
        float lev = LV->env[e], x;
        int st = LV->es[e];
        switch (st) {
        case 1: x = (x0[0] + x0[1]) * 0.5f; break;
        case 2: x = x0[1] + (x0[2] - x0[1]) * env_inv(lev, c); break;
        case 3: x = (x0[2] + x0[3]) * 0.5f; break;
        case 4: x = x0[3] + (x0[4] - x0[3]) * env_inv(sus < 0.999f ? (1.0f - lev) / (1.0f - sus) : 1.0f, c); break;
        case 5: x = (x0[4] + x0[5]) * 0.5f; break;
        default: x = x0[5] + (x0[6] - x0[5]) * env_inv(sus > 0.01f ? 1.0f - lev / sus : 1.0f - lev, c);
        }
        cv_rect((int32_t)x, 6, 1, 46, T_GLOW);
        dot((int32_t)x, (int32_t)(52.0f - lev * 44.0f));
        cv_rect(228, 52 - (int32_t)(lev * 44.0f), 3, (int32_t)(lev * 44.0f) + 1, T_TEAL);
    }
}

/* 0.5: the LFO's shape, the sound's own place in it (a dot riding the line, a short trail behind it) */
static void draw_lfo(int l)
{
    int b = L1_SHAPE + l * (L2_SHAPE - L1_SHAPE), i, shape = eng_p[b];
    uint32_t h = 12345u;
    float hold = 0.0f, prev = 0.0f, next = 0.0f;
    static int16_t tx[6], ty[6];
    static int tn, tl = -1;
    cv_rect(10, 29, 220, 1, T_ETCH);
    for (i = 0; i <= 110; i++) {
        float p = (float)(i % 55) / 55.0f, v;
        if (i % 55 == 0) { h = h * 1103515245u + 12345u; prev = next; next = (float)(h >> 16 & 1023u) / 512.0f - 1.0f; hold = next; }
        switch (shape) {
        case 0: v = fm_sin_turns(p); break;
        case 1: v = 4.0f * fm_fabsf(p - 0.5f) - 1.0f; break;
        case 2: v = 2.0f * p - 1.0f; break;
        case 3: v = 1.0f - 2.0f * p; break;
        case 4: v = p < 0.5f ? 1.0f : -1.0f; break;
        case 5: v = hold; break;
        case 6: v = prev + (next - prev) * p * p * (3.0f - 2.0f * p); break;
        default: v = p < 0.25f ? 1.0f : -1.0f;
        }
        pt_x[i] = (int16_t)(10 + i * 2);
        pt_y[i] = (int16_t)(29 - (int32_t)(v * 21.0f));
    }
    curve(111, T_TEAL);
    if (l != tl) { tl = l; tn = 0; }
    if (LV && (LV->on || eng_p[b + 3] == 0)) {   /* a voice's LFO, or the free one (it runs with no key held) */
        float u = LV->lfo[l];
        int32_t x = 10 + (int32_t)(LV->lph[l] * 108.0f), y;
        if (eng_p[b + 7]) u = u * 2.0f - 1.0f;           /* (unipolar: drawn on the same line) */
        y = 29 - (int32_t)(clampv(u, -1.0f, 1.0f) * 21.0f);
        for (i = 0; i < tn; i++) cv_rect(tx[i] - 1, ty[i] - 1, 3, 3, T_GLOW);
        cv_rect(x, 6, 1, 46, T_GLOW);
        cv_rect(x + 110, 6, 1, 46, T_ETCH);           /* (the same place a cycle on) */
        dot(x, y);
        for (i = 5; i > 0; i--) { tx[i] = tx[i - 1]; ty[i] = ty[i - 1]; }
        tx[0] = (int16_t)x; ty[0] = (int16_t)y;
        if (tn < 6) tn++;
    } else {
        tn = 0;
    }
}

/* 0.5: the filter where the sound has it now (the cutoff and resonance the envelope, keys and matrix make), and
 * where the knobs set it, faint behind */
static void filter_curve(float cut, float q, int t)
{
    int i;
    for (i = 0; i <= 110; i++) {
        float x = (float)i / 110.0f, r = (x - cut) * 10.0f, g, pk = q * 2.5f * fm_expf(-r * r * 4.0f);
        int32_t Y;
        switch (t) {
        case FT_LP12: case FT_LP24: g = r < 0.0f ? 0.0f : -r * (t == FT_LP24 ? 2.0f : 1.0f); g += pk; break;
        case FT_HP12: case FT_HP24: g = r > 0.0f ? 0.0f : r * (t == FT_HP24 ? 2.0f : 1.0f); g += pk; break;
        case FT_BP12: case FT_BP24: g = -fm_fabsf(r) * (t == FT_BP24 ? 1.5f : 0.8f) + pk; break;
        case FT_NOTCH: g = -2.5f * fm_expf(-r * r * 6.0f) * (1.0f - q * 0.7f); break;
        case FT_PEAK: g = pk + 0.8f * fm_expf(-r * r * 4.0f); break;
        default: g = 0.0f;
        }
        Y = 24 - (int32_t)(g * 10.0f);
        if (Y < 4) Y = 4;
        if (Y > 55) Y = 55;
        pt_x[i] = (int16_t)(10 + i * 2);
        pt_y[i] = (int16_t)Y;
    }
}
static void draw_filter(void)
{
    int i, t = eng_p[F_TYPE];
    float cut = (float)eng_p[F_CUT] / 127.0f, q = (float)eng_p[F_RES] * 0.01f, lc, lq;
    int mc = live_val(F_CUT, &lc), mr = live_val(F_RES, &lq), moved = mc | mr;
    if (!mc) lc = (float)eng_p[F_CUT];
    if (!mr) lq = (float)eng_p[F_RES];
    lc /= 127.0f;
    lq *= 0.01f;
    cv_rect(10 + (int32_t)(cut * 220.0f), 4, 1, 52, T_ETCH);   /* where the cutoff knob sits */
    if (moved) {
        filter_curve(cut, q, t);                       /* the knobs' curve, faint */
        for (i = 1; i <= 110; i++)
            cv_line(pt_x[i - 1], pt_y[i - 1], pt_x[i], pt_y[i], T_ETCH);
        cv_rect(10 + (int32_t)(clampv(lc, 0.0f, 1.0f) * 219.0f), 4, 1, 52, T_GLOW);
    }
    filter_curve(lc, lq, t);
    curve(111, T_TEAL);
}

/* 0.5: each slot's "to" is a little meter: how hard its source pushes the destination now, either way */
static void draw_matrix(void)
{
    int i;
    for (i = 0; i < 4; i++) {
        int s = (mslot / 4) * 4 + i, b = M1_SRC + 3 * s, y = 3 + i * 13;
        char t[8];
        uint16_t c = s == mslot ? T_PAPER : T_FOG;
        int_text(s + 1, t);
        cv_text(12, y, &FONT_XS, t, s == mslot ? T_TEAL : T_MUTE);
        say_text(28, y, &FONT_XS, SRC_NAME[eng_p[b] % NSRC], c);
        cv_rect(84, y + 8, 21, 1, s == mslot ? T_TEAL : T_ETCH);   /* "to" */
        if (LV && LV->on && eng_p[b] && eng_p[b + 1] && eng_p[b + 2]) {
            int32_t w = (int32_t)(clampv(LV->mod[s], -1.0f, 1.0f) * 10.0f + (LV->mod[s] < 0.0f ? -0.5f : 0.5f));
            cv_rect(94, y + 5, 1, 7, T_FOG);
            if (w > 0) cv_rect(95, y + 7, w, 3, s == mslot ? T_PAPER : T_TEAL);
            else if (w < 0) cv_rect(94 + w, y + 7, -w, 3, s == mslot ? T_PAPER : T_TEAL);
        }
        say_text(110, y, &FONT_XS, DST_NAME[eng_p[b + 1] % NDST], c);
        sint_text(eng_p[b + 2], t);
        cv_text(226 - text_w(&FONT_XS, t), y, &FONT_XS, t, c);
    }
}

/* 0.5: the pages with no picture of their own: the sound's output, steadied, faint behind the value */
static void draw_scope(void)
{
    static int8_t sc[110];
    int i;
    if (!LV || !LV->on) {
        cv_rect(12, 30, 216, 1, T_ETCH);
        return;
    }
    eng_scope(sc, 110, 2);
    for (i = 0; i < 110; i++) {
        pt_x[i] = (int16_t)(12 + i * 216 / 109);
        pt_y[i] = (int16_t)(30 - (int32_t)sc[i] * 24 / 127);
    }
    for (i = 1; i < 110; i++)
        cv_line(pt_x[i - 1], pt_y[i - 1], pt_x[i], pt_y[i], T_GLOW);
}

static void note_name(int note, char *b)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[6];
    text_cpy(b, N[note % 12]);
    int_text(note / 12 - 1, o);
    text_cat(b, o);
}

static void draw_seq(void)
{
    int i, pos = eng_seq_pos(), len = eng_p[SQ_LEN];
    for (i = 0; i < 16; i++) {
        int32_t x = 8 + (i % 8) * 28, y = 4 + (i / 8) * 27;
        int playing = i == pos && eng_seq_playing(), rec = ui.rec && i == ui.rec_pos;
        uint16_t c = i >= len ? T_WOFF : playing ? T_TEAL : rec ? T_GLOW : T_WELL;   /* past the length: dim */
        char t[6];
        well(x, y, 26, 25, c, T_REC);
        if (rec) cv_rect(x, y + 23, 26, 2, T_TEAL);
        if (eng_seq[i] && i < len) {
            note_name(eng_seq[i], t);
            cv_text(x + 3, y + 5, &FONT_XS, t, playing ? T_BG : T_PAPER);
        }
    }
}

static void draw_big(void)
{
    char t[16];
    int id = ui.big_id;
    value_text(id, t);
    say_text(12, 2, &FONT_XS, PI[id].name, T_FOG);
    cv_text(12, 15, &FONT_L, t, T_PAPER);
    bar(12, 51, 216, id);
}

static void draw_usb(void)              /* the USB AUDIO page: the mode, and the input's level */
{
    char t[16];
    int mode = eng_p[IN_MODE];
    float lv = eng_in_level();
    int w = (int)(lv * 216.0f);
    value_text(IN_MODE, t);
    cv_text(12, 2, &FONT_XS, "From the computer", T_FOG);
    cv_text(12, 15, &FONT_L, t, T_PAPER);
    if (mode >= IN_FILTER) {
        const char *s = eng_in_live() ? "Signal" : "No audio";
        cv_text(226 - text_w(&FONT_XS, s), 2, &FONT_XS, s, eng_in_live() ? T_TEAL : T_MUTE);
        cv_rect(12, 51, 216, 3, T_ETCH);
        if (w > 0) cv_rect(12, 51, w > 216 ? 216 : w, 3, T_TEAL);
    } else {
        const char *s = mode == IN_MIX ? "After the synth" : "Muted";
        cv_text(226 - text_w(&FONT_XS, s), 2, &FONT_XS, s, T_MUTE);
    }
}

/* 0.4: USB FOLLOW: the input's loudness and the pitch being followed */
static void usb_hint(void)
{
    cv_text(12, 30, &FONT_XS, "Set USB IN to FX box, voices or control", T_MUTE);
}
static void draw_follow(void)
{
    char t[16];
    float lv = eng_in_level(), pt = eng_follow_pitch();
    int w = (int)(lv * 216.0f);
    cv_text(12, 2, &FONT_XS, "Follow the computer", T_FOG);
    if (eng_p[IN_MODE] < IN_FILTER) {
        usb_hint();
        return;
    }
    if (eng_p[FL_PITCH] && pt > 0.0f) {          /* the note it plays, and how far off the note it is */
        int n = (int)(pt + 0.5f), c = (int)((pt - (float)n) * 100.0f);
        text_cpy(t, NOTE_NAME[n % 12]);
        int_text(n / 12 - 1, t + (NOTE_NAME[n % 12][1] ? 2 : 1));
        cv_text(12, 15, &FONT_L, t, T_PAPER);
        cv_rect(150, 34, 72, 1, T_ETCH);
        cv_rect(186, 28, 1, 12, T_ETCH);
        cv_rect(186 + c * 36 / 50, 28, 2, 12, T_TEAL);
    } else {
        cv_text(12, 15, &FONT_L, eng_p[FL_PITCH] ? "--" : "OFF", T_MUTE);   /* (no pitch yet / pitch follow off) */
    }
    cv_rect(12, 51, 216, 3, T_ETCH);
    if (w > 0) cv_rect(12, 51, w > 216 ? 216 : w, 3, T_TEAL);
}

/* 0.4: SAMPLER: the grab's outline, where it plays from and to, and a grab in progress */
static void draw_sampler(void)
{
    static uint8_t col[216];
    char t[16];
    int i, st = eng_grab_state();
    float have = eng_grab_secs();
    cv_text(12, 2, &FONT_XS, st == 1 ? "Waiting for a sound" : st == 2 ? "Grabbing" : "Grab from the computer",
            st ? T_ALARM : T_FOG);
    if (eng_p[IN_MODE] < IN_FILTER && have <= 0.0f) {
        usb_hint();
        return;
    }
    secs_text(have, t);
    cv_text(226 - text_w(&FONT_XS, t), 2, &FONT_XS, t, T_FOG);
    if (have <= 0.0f && st != 2) {
        cv_text(12, 26, &FONT_XS, "Turn Grab on, then play something", T_MUTE);
        return;
    }
    eng_grab_view(col, 216);
    for (i = 0; i < 216; i++) {
        int h = col[i] * 16 / 255;     /* the outline: teal-dim inside, its edge teal */
        if (h > 0) {
            cv_rect(12 + i, 36 - h, 1, 2 * h, T_GLOW);
            cv_pset(12 + i, 36 - h, T_TEAL);
            cv_pset(12 + i, 35 + h, T_TEAL);
        } else {
            cv_rect(12 + i, 36, 1, 1, T_ETCH);
        }
    }
    if (st != 2) {                     /* where SAMPLE plays: POS (osc A's, else B's) to END */
        int e = 12 + eng_p[SM_END] * 215 / 100;
        int ps = eng_p[A_TABLE] == T_SAMPLE ? eng_p[A_POS] : eng_p[B_TABLE] == T_SAMPLE ? eng_p[B_POS] : -1;
        cv_rect(e, 16, 1, 40, T_PAPER);
        if (ps >= 0) cv_rect(12 + ps * eng_p[SM_END] * 215 / 10000, 16, 1, 40, T_PAPER);
    } else {
        int p = 12 + (int)(have / (eng_grab_want_secs() > 0.01f ? eng_grab_want_secs() : 1.0f) * 215.0f);
        cv_rect(p > 227 ? 227 : p, 16, 2, 40, T_ALARM);
    }
}

/* under the name: the sound's own wave, osc A's frame as it is now (0.5: where the sound has the position now) */
static int head_fr = -1;               /* the frame the wave under the name shows */
static void wave_line(void)
{
    int pos = (int)(live_pos(0) * 31.0f / 100.0f + 0.5f), i;
    head_fr = pos;
    const int16_t *w = eng_frame(0, pos);
    if (!w) {
        cv_rect(8, 50, 224, 1, T_ETCH);
        return;
    }
    for (i = 0; i <= 64; i++) {                       /* one cycle across the strip */
        pt_x[i] = (int16_t)(8 + i * 224 / 64);
        pt_y[i] = (int16_t)(50 - (int32_t)w[i & 63] * 8 / 32768);
    }
    curve(65, T_TEAL);
}

/* the slot code in its chip; returns the end x */
static int32_t chip(int32_t x, int32_t y, const char *c, uint16_t fill, uint16_t ink)
{
    int32_t w = text_w(&FONT_B, c) + 9;
    well(x, y, w, 20, fill, T_BG);
    cv_text(x + 5, y + 2, &FONT_B, c, ink);
    return x + w;
}

/* band 1: the sound, the page, the sound's wave */
static void band_head(uint32_t now, int wave_only)
{
    char c[4];
    int pg = ui.page, shift = ui.sel_t != 0, k;
    const page_t *P = &PAGES[pg];
    cv_begin(240, 60, T_BG);
    if (ui.saving) {
        int32_t x;
        slot_code(NFACT + ui.save_slot, c);
        x = cv_text(8, 4, &FONT_B, "Save to", T_FOG);
        x = chip(x + 8, 2, c, T_GLOW, T_TEAL);
        if (user_used(ui.save_slot))
            cv_text(x + 8, 7, &FONT_XS, "replaces a saved sound", T_FOG);
        for (k = 0; k < 11; k++) {
            char ch[2] = {ui.save_name[k], 0};
            int32_t x2 = 8 + k * 20;
            cv_rect(x2, 52, 16, 2, k == ui.save_cur ? T_TEAL : T_ETCH);
            cv_text(x2 + 3, 30, &FONT_B, ch, k == ui.save_cur ? T_PAPER : T_FOG);
        }
    } else {
        int32_t x;
        const char *g = cur_slot < NFACT ? GROUP_NAME[FACT[cur_slot].group] : "SAVED";
        slot_code(cur_slot, c);
        x = chip(6, 2, c, T_GLOW, T_TEAL);
        x = say_text(x + 7, 4, &FONT_B, cur_name, T_PAPER);
        if (edited) cv_text(x + 3, 4, &FONT_B, "*", T_TEAL);
        say_text(232 - text_w(&FONT_XS, say(g)), 6, &FONT_XS, g, T_FOG);
        if (now < ui.msg_until) {
            x = say_text(8, 25, &FONT_B, ui.msg[0], T_PAPER);
            cv_text(x + 6, 25, &FONT_B, say_as(ui.msg[1], 0), T_TEAL);   /* the second half reads on */
        } else if (shift && !ui.sel_used && now - ui.sel_t >= SEL_LONG) {
            cv_text(8, 25, &FONT_B, ui.row2 ? "Let go to unlock" : "Let go to lock the lower row", T_TEAL);
        } else {
            int n = 0, i = 0, j;
            int32_t r = 232;
            say_text(8, 25, &FONT_B, P->title, T_FOG);
            for (j = 0; j < NPAGE; j++)
                if (PAGES[j].sec == P->sec) { if (j == pg) i = n; n++; }
            for (j = n - 1; n > 1 && j >= 0; j--) {      /* the section's pages, this one long */
                int32_t w = j == i ? 12 : 4;
                r -= w;
                cv_rect(r, 32, w, 4, j == i ? T_TEAL : T_ETCH);
                r -= 4;
            }
            if (shift || ui.row2) {
                const char *s = shift ? "Shift" : "Lower row";
                cv_text(r - 6 - text_w(&FONT_XS, s), 26, &FONT_XS, s, T_TEAL);
            }
        }
        wave_line();
    }
    if (wave_only) cv_blit_from(0, 0, 40);   /* 0.5: only the wave moved: its rows alone (a third of the band) */
    else cv_blit(0, 0);
}

/* band 2: a picture of the page, or the value turned last */
static void band_pic(uint32_t now)
{
    int pg = ui.page;
    const page_t *P = &PAGES[pg];
    cv_begin(240, 60, T_BG);
    recess();
    if (ui.saving) {
        cv_text(12, 4, &FONT_XS, "Preset knob: pick the slot", T_FOG);
        cv_text(12, 20, &FONT_XS, "K1: move along    K2: change the letter", T_FOG);
        cv_text(12, 36, &FONT_XS, "Save: store it    other buttons: leave", T_FOG);
    } else if (now < ui.big_until && ui.big_id >= 0 && pg != PG_MATRIX && pg != PG_SEQ) {
        draw_big();
    } else if (P->sec == SEC_OSCA || P->sec == SEC_OSCB) {
        draw_wave(P->sec == SEC_OSCB);
    } else if (P->sec == SEC_ENV) {
        draw_env(pg - 5);
    } else if (P->sec == SEC_LFO) {
        draw_lfo(pg - 8);
    } else if (P->sec == SEC_FILT) {
        draw_filter();
    } else if (pg == PG_MATRIX) {
        draw_matrix();
    } else if (pg == PG_SEQ) {
        draw_seq();
    } else if (pg == PG_USB) {
        draw_usb();
    } else if (pg == PG_FOLLOW) {
        draw_follow();
    } else if (pg == PG_SAMPLER) {
        draw_sampler();
    } else {                           /* the value turned last if it is on this page, else the page's first */
        int j, here = 0;
        for (j = 0; j < 8; j++)
            if (page_param(pg, j) == ui.big_id) here = 1;
        if (!here) ui.big_id = page_param(pg, 0);
        draw_scope();                  /* 0.5: the sound, faint behind it */
        if (ui.big_id >= 0) draw_big();
    }
    cv_blit(0, 60);
}

/* bands 3 and 4: the four knobs, then the four with SEL held (or the lower row locked); the footer under them */
static void band_row(int k)
{
    char t[24];
    int pg = ui.page, lower = ui.sel_t != 0 || ui.row2, i;
    int32_t y = k ? 0 : 10;
    cv_begin(240, 60, T_BG);
    for (i = 0; i < 4; i++) {
        int id = page_param(pg, k * 4 + i), lit = k ? lower : !lower;
        int32_t x = 2 + i * 60;
        if (pg == PG_MATRIX && k == 0 && i == 0) {
            well(x, y, WELL_W, WELL_H, lit ? T_WELL : T_WOFF, T_BG);
            cv_text(x + 4, y + 2, &FONT_XS, "Slot", lit ? T_FOG : T_MUTE);
            int_text(mslot + 1, t);
            cv_text(x + 4, y + 17, &FONT_B, t, lit ? T_PAPER : T_MUTE);
            continue;
        }
        if (pg == PG_MASTER && k == 1 && id < 0) {   /* 0.5: the screen's and the engine's own measures */
            if (i == 1) { ms_text(lag_avg(), t); readout(x, y, "Lag", perf.nlag ? t : "turn", 0); }
            else if (i == 2) { ms_text(perf.lag_max, t); readout(x, y, "Lag max", perf.nlag ? t : "--", 0); }
            else {
                int m = perf.load_max > perf.load_max_prev ? perf.load_max : perf.load_max_prev;
                int_text(m, t);
                text_cat(t, "%");
                readout(x, y, "Load max", t, m > 80);
            }
            continue;
        }
        cell(x, y, id, lit);
    }
    if (k == 1) {                      /* the footer: load, voices, octave, arp, sequencer, tempo */
        char ld[12], vo[12], oc[8], bp[16];
        int32_t x, bx, need;
        text_cpy(ld, "Load ");
        int_text((int32_t)plat_cpu_pct(), ld + 5);
        text_cat(ld, "%");
        int_text(eng_voices(), vo);
        text_cat(vo, eng_voices() == 1 ? " voice" : " voices");
        oc[0] = 0;
        if (set.octave) { text_cpy(oc, "Oct "); sint_text(set.octave, oc + 4); }
        int_text((int32_t)(eng_bpm() + 0.5f), bp);
        text_cat(bp, eng_ext_clock() ? " BPM ext" : " BPM");
        bx = 234 - text_w(&FONT_XS, bp);
        cv_text(bx, 44, &FONT_XS, bp, T_MUTE);
        need = text_w(&FONT_XS, ld) + 10 + text_w(&FONT_XS, vo) + (oc[0] ? 10 + text_w(&FONT_XS, oc) : 0)
             + (eng_arp_on() ? 10 + text_w(&FONT_XS, "Arp") : 0) + (eng_seq_playing() ? 10 + text_w(&FONT_XS, "Seq") : 0)
             + (ui.rec ? 10 + text_w(&FONT_XS, "Rec") : 0);
        x = cv_text(6, 44, &FONT_XS, ld, ui.last_load > 80 ? T_ALARM : T_MUTE);
        if (6 + need <= bx - 8)        /* (crowded: the voice count gives way first) */
            x = cv_text(x + 10, 44, &FONT_XS, vo, T_MUTE);
        if (oc[0]) x = cv_text(x + 10, 44, &FONT_XS, oc, T_FOG);
        if (eng_arp_on()) x = cv_text(x + 10, 44, &FONT_XS, "Arp", T_TEAL);
        if (eng_seq_playing()) x = cv_text(x + 10, 44, &FONT_XS, "Seq", T_TEAL);
        if (ui.rec) x = cv_text(x + 10, 44, &FONT_XS, "Rec", T_ALARM);
    }
    cv_blit(0, 120 + k * 60);
}

/* 0.5: draw the bands in mask, the knob's own band first when a turn waits for the screen. The turn's lag is timed
 * to the end of that band's transfer (the next band's start waits for it; after the last band, a wait here) */
static void draw_bands(int mask, int head_wave)
{
    static const uint8_t ORDER[4] = {DS_HEAD, DS_PIC, DS_ROW1, DS_ROW2};
    uint32_t now = plat_ms(), t0 = plat_ticks24(), us;
    int i, first = ui.lag_t24 && (mask & ui.lag_band) ? ui.lag_band : 0, sent = 0, nb = 0;
    LV = eng_live();
    for (i = -1; i < 4; i++) {
        int b = i < 0 ? first : ORDER[i];
        if (!b || !(mask & b) || (i >= 0 && b == first)) continue;
        if (sent) {                    /* the knob's band is out: its time */
            lcd_sync();
            lag_note((plat_ticks24() - ui.lag_t24) / PLAT_TICKS_PER_US);
            perf.lag_sim_ms = now - ui.lag_ms;
            ui.lag_t24 = 0;
            sent = 0;
        }
        if (b == DS_HEAD) band_head(now, head_wave);
        else if (b == DS_PIC) band_pic(now);
        else band_row(b == DS_ROW2);
        nb++;
        perf.tot_bands[b == DS_HEAD ? 0 : b == DS_PIC ? 1 : b == DS_ROW1 ? 2 : 3]++;
        if (b == first) sent = 1;
    }
    us = (plat_ticks24() - t0) / PLAT_TICKS_PER_US;
    if (sent) {
        lcd_sync();
        lag_note((plat_ticks24() - ui.lag_t24) / PLAT_TICKS_PER_US);
        perf.lag_sim_ms = now - ui.lag_ms;
        ui.lag_t24 = 0;
    }
    perf.draw_us = us;
    if (us > perf.draw_max_us) perf.draw_max_us = us;
    perf.frames++;
    perf.tot_frames++;
    perf.bands += (uint32_t)nb;
    if (mask == DS_ALL) ui.last_draw = now;
    LV = 0;
}

static void draw(void) { draw_bands(DS_ALL, 0); }

/* 0.5: what moves on the screen by itself, and which bands it needs this frame */
static int row_sig[2] = {-1, -1};
static int rows_now(int k)             /* a signature of row k's live marks (the bar's mark x, a lit stage label) */
{
    int i, sig = 7;
    for (i = 0; i < 4; i++) {
        int id = page_param(ui.page, k * 4 + i), st;
        float v;
        if (id < 0) continue;
        sig = sig * 31 + (live_val(id, &v) ? (int)bar_x(0, WELL_W - 8, id, v) + 1 : 0);
        if ((st = env_stage_of(id)) && LV->on && LV->es[st >> 4] == (st & 15)) sig += 1000;
    }
    return sig;
}
static int pic_moves(void)             /* the page's picture follows the sound */
{
    int pg = ui.page, sec = PAGES[pg].sec;
    if (ui.saving || pg == PG_SEQ || pg == PG_USB || pg == PG_FOLLOW || pg == PG_SAMPLER) return 0;
    if (sec == SEC_LFO && eng_p[L1_MODE + (pg - 8) * (L2_SHAPE - L1_SHAPE)] == 0) return 1;   /* a free LFO runs */
    if (plat_ms() < ui.big_until && pg != PG_MATRIX) return LV->on && !(sec == SEC_OSCA || sec == SEC_OSCB
               || sec == SEC_ENV || sec == SEC_LFO || sec == SEC_FILT);   /* (the big value: its scope still moves) */
    return LV->on;
}

static void screen(uint32_t now)
{
    static uint32_t foot_t, meter_t;
    static int was_on;
    int mask = ui.redraw ? DS_ALL : ui.dirty, k, asked = mask;
    LV = eng_live();
    if (now - ui.last_anim >= ANIM_MS) {
        int fr = (int)(live_pos(0) * 31.0f / 100.0f + 0.5f);
        if (pic_moves() || (was_on && !LV->on)) mask |= DS_PIC;   /* (and once more as it stops) */
        if (fr != head_fr && !ui.saving) mask |= DS_HEAD;
        was_on = LV->on;
        ui.last_anim = now;
    }
    if (now - ui.last_rows >= ROWS_MS) {
        for (k = 0; k < 2; k++) {
            int sg = rows_now(k);
            if (sg != row_sig[k]) { row_sig[k] = sg; mask |= k ? DS_ROW2 : DS_ROW1; }
        }
        ui.last_rows = now;
    }
    if ((ui.page >= PG_USB && ui.page <= PG_SAMPLER && eng_p[IN_MODE] >= IN_FILTER) || eng_grab_state()) {
        if (now - meter_t >= 80u) { mask |= DS_PIC; meter_t = now; }   /* (the USB pages' meters) */
    }
    if (now - foot_t >= 500u) mask |= DS_ROW2;     /* the footer's LOAD */
    if (now - ui.last_draw >= 2000u) mask = DS_ALL;
    if (mask & DS_ROW2) foot_t = now;
    if (now - perf.sec_t >= 1000u) {
        perf.fps = perf.frames; perf.bps = perf.bands;
        perf.frames = perf.bands = 0;
        perf.sec_t = now;
    }
    LV = 0;
    if (!mask) return;
    ui.redraw = 0;
    ui.dirty = 0;
    if (mask == DS_ALL) row_sig[0] = row_sig[1] = -1;
    ui.last_frame = now;
    draw_bands(mask, !(asked & DS_HEAD) && mask != DS_ALL);
}

/* ---------------------------------------------------------------- start --- */
/* 0.4: the start-up animation. A wavetable synth draws its table as a stack of single-cycle frames in depth; this
 * builds WAVE EIGHT's own: eight frames rise back to front, a sine at the back growing into a bright saw at the
 * front. A light runs through them the way Pos sweeps a table and settles on the front frame, and the name comes up
 * under it. About 1.85 s, drawn in code (no pictures: the eight shapes are 568 bytes worked out at the start). The
 * sound is ready the whole time: a key plays and ends it, a button or knob only ends it (intro.h keeps the time). */
#define IN_NF 8                        /* frames: one for each of the eight */
#define IN_W 71                        /* points across a frame (every 2 px) */
#define IN_X0 22                       /* the front frame: left edge, baseline */
#define IN_YB 140
#define IN_DX 9                        /* each frame further back: right and up */
#define IN_DY 11
#define IN_A 26                        /* half a frame's height */
#define IN_LEN 1850
static int8_t in_shape[IN_NF][IN_W];
static int32_t in_oy;                  /* the band being drawn: its first row */

static void in_shapes(void)
{
    int f, n, h;
    for (f = 0; f < IN_NF; f++) {
        float m = (float)f / (float)(IN_NF - 1), v[IN_W], pk = 1e-6f;
        for (n = 0; n < IN_W; n++) {   /* the back a sine; to the front, harmonics come in (a saw) with a lift
                                          around the 5th (the bright edge a wavetable's later frames have) */
            float p = (float)n / (float)(IN_W - 1), x = 0.0f;
            for (h = 1; h <= 8; h++) {
                float a = h == 1 ? 1.0f : fm_powf(m, 0.55f * (float)(h - 1)) / (float)h;
                if (h == 5) a *= 1.0f + 1.4f * m;
                x += a * fm_sinf(6.2831853f * (float)h * p);
            }
            v[n] = x;
            if (fm_fabsf(x) > pk) pk = fm_fabsf(x);
        }
        for (n = 0; n < IN_W; n++)
            in_shape[f][n] = (int8_t)(v[n] / pk * 127.0f);
    }
}

static void in_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    if ((y0 < in_oy - 1 && y1 < in_oy - 1) || (y0 > in_oy + 61 && y1 > in_oy + 61))
        return;                        /* (not in this band) */
    cv_line(x0, y0 - in_oy, x1, y1 - in_oy, c);
}

/* one band of the frame at ms */
static void intro_band(int32_t ms)
{
    float out = intro_ease((float)(ms - (IN_LEN - 200)) / 200.0f);   /* the last 200 ms: down to the ground */
    float scan = intro_ease((float)(ms - 700) / 550.0f) * (float)(IN_NF - 1);   /* the light: back to front */
    int f, n;
    for (f = 0; f < IN_NF; f++) {      /* back to front, each hiding what it stands in front of */
        int d = IN_NF - 1 - f;
        int32_t x0 = IN_X0 + d * IN_DX, yb = IN_YB - d * IN_DY;
        float grow = intro_ease((float)(ms - 80 - f * 60) / 240.0f), lit, a;
        uint16_t c, g;
        int32_t px = 0, py = 0;
        if (grow <= 0.0f) continue;
        if (yb - IN_A - 2 > in_oy + 60 || yb + IN_A + 4 < in_oy) continue;
        lit = ms < 700 ? 0.0f : 1.0f - fm_fabsf((float)f - scan) / 1.6f;
        if (ms >= 1250 && f == IN_NF - 1) lit = 1.0f;   /* it stays on the front frame */
        if (lit < 0.0f) lit = 0.0f;
        c = intro_mix(T_ETCH, T_TEAL, fm_maxf(lit, 1.0f - grow));   /* teal as it rises, etched once it stands */
        g = intro_mix(T_BG, T_GLOW, lit);
        if (out > 0.0f) { c = intro_mix(c, T_BG, out); g = intro_mix(g, T_BG, out); }
        a = (float)IN_A * grow / 127.0f;
        for (n = 0; n < IN_W; n++) {
            int32_t x = x0 + n * 2, y = yb - (int32_t)((float)in_shape[f][n] * a);
            cv_rect(x, y - in_oy, 2, yb + IN_A + 3 - y, T_BG);   /* the ground under it: the frames behind, hidden */
            if (n) {
                if (lit > 0.05f) {
                    in_line(px, py - 1, x, y - 1, g);
                    in_line(px, py + 1, x, y + 1, g);
                }
                in_line(px, py, x, y, c);
            }
            px = x; py = y;
        }
        in_line(x0, yb, x0 + (IN_W - 1) * 2, yb, intro_mix(T_BG, T_REC, grow * (1.0f - out)));   /* its zero line */
    }
    {                                  /* the name, a teal rule drawn out from its middle, the line under it */
        float nm = intro_ease((float)(ms - 950) / 450.0f) * (1.0f - out);
        float tg = intro_ease((float)(ms - 1150) / 350.0f) * (1.0f - out);
        float ru = intro_ease((float)(ms - 1000) / 400.0f) * (1.0f - out);
        int32_t w = text_w(&FONT_L, "WAVE EIGHT"), rw = (int32_t)((float)w * intro_ease((float)(ms - 1000) / 400.0f));
        const char *t = "Wavetable synth";
        if (nm > 0.0f) cv_text((240 - w) / 2, 178 - in_oy, &FONT_L, "WAVE EIGHT", intro_mix(T_BG, T_PAPER, nm));
        if (ru > 0.0f) cv_rect(120 - rw / 2, 211 - in_oy, rw, 1, intro_mix(T_BG, T_TEAL, ru));
        if (tg > 0.0f)
            cv_text((240 - text_w(&FONT_XS, t)) / 2, 217 - in_oy, &FONT_XS, t, intro_mix(T_BG, T_FOG, tg));
    }
}

static void intro_draw(int32_t ms)
{
    int k;
    for (k = 0; k < 4; k++) {
        cv_begin(240, 60, T_BG);
        in_oy = k * 60;
        intro_band(ms);
        cv_blit(0, (uint32_t)(k * 60));
    }
}

static uint8_t intro_shown;

#ifdef PLAT_HOST
void app_host_reboot(void)             /* the simulator's "reboot": the RAM a power-on forgets, forgotten */
{
    uint8_t *u = (uint8_t *)&ui;
    uint32_t i;
    for (i = 0; i < sizeof ui; i++) u[i] = 0;
    intro_shown = 0;
    edited = 0;
}
#endif

/* the boot's first screen (before the engine is up): the ground, so the animation starts from it */
void app_splash(void)
{
    lcd_fill(0, 0, 240, 240, T_BG);
}

void app_ui_init(void)
{
    int i;
    touch_on(1);
    lcd_fill(0, 0, 240, 240, T_BG);
    for (i = 0; i < NSEC; i++) {
        int j;
        for (j = 0; PAGES[j].sec != i; j++)
            ;
        ui.sec_page[i] = j;
    }
    for (i = 0; i < NKEYS; i++)
        ui.held_note[i] = -1;
    ui.big_id = -1;
    ui.limit = 8;
    ui.redraw = 1;
    if (!intro_shown) {                /* 0.4: the animation at power-on only (not after a restore) */
        {
            intro_shown = 1;
            in_shapes();
            intro_start(&ui.intro, plat_ms(), IN_LEN, 33);
        }
    }
}

/* the load guard: over 80 % for a while, one voice fewer; under 50 % for two seconds, one back */
/* USB audio: what the platform does with the computer's audio, from USB IN and REC LEVEL */
static void usb_route(void)
{
    static int last_mode = -1, last_lvl = -1, last_rec = -1;
    int mode = eng_p[IN_MODE], lvl = eng_p[IN_LEVEL], rec = eng_p[IN_REC];
    if (mode == last_mode && lvl == last_lvl && rec == last_rec)
        return;
    plat_usb_take(mode >= IN_FILTER);
    if (mode == IN_MIX && lvl > 0) {   /* as stock: mixed after the synth, at MASTER (above 80: as it comes) */
        float g = fm_exp2f((float)(lvl - 80) * 0.0996578f) * 4096.0f;
        plat_usb_play_gain(g > 4096.0f ? 4096u : (uint32_t)g);
    } else {
        plat_usb_play_gain(0u);
    }
    plat_usb_audio_full(rec);
    last_mode = mode; last_lvl = lvl; last_rec = rec;
}

static void load_guard(void)
{
    static uint32_t t;
    uint32_t now = plat_ms();
    int pct = (int)plat_cpu_pct();
    if (now - t < 100u) return;
    t = now;
    ui.last_load = pct;
    if (pct > perf.load_max) perf.load_max = pct;   /* 0.5: LOAD's most, over the last 5 to 10 seconds */
    if (now - perf.load_t >= 5000u) { perf.load_max_prev = perf.load_max; perf.load_max = pct; perf.load_t = now; }
    if (pct > 80) {
        if (++ui.load_hi_t >= 3 && ui.limit > 2) { ui.limit--; eng_limit(ui.limit); ui.load_hi_t = 0; }
        ui.load_lo_t = 0;
    } else if (pct < 50) {
        if (++ui.load_lo_t >= 20 && ui.limit < 8) { ui.limit++; eng_limit(ui.limit); ui.load_lo_t = 0; }
        ui.load_hi_t = 0;
    } else {
        ui.load_hi_t = ui.load_lo_t = 0;
    }
}

/* nothing sounding, no key held, the sequencer stopped, no grab under way: a flash write here is not heard */
static int quiet_now(void)
{
    int k;
    if (eng_voices() || eng_seq_playing() || eng_arp_held() || eng_grab_state())
        return 0;
    for (k = 0; k < NKEYS; k++)
        if (ui.held_note[k] >= 0)
            return 0;
    return 1;
}

/* Rack's browser posts a one-based factory slot. The normal UI thread
 * consumes it, preserving the native load routine and its audio locking. */
static volatile unsigned rack_factory_request;

void app_frame(void)
{
    unsigned request = rack_factory_request;
    if (request != 0x5241434bu) {
        rack_factory_request = 0x5241434bu;
        if (request && request <= NFACT) {
            load_slot((int)request - 1);
            ui.redraw = 1;
        }
    }
    uint32_t now = plat_ms();
    static uint32_t save_t, last_midi;
    static int last_pos = -2, last_v = -1;
    input();
    usb_route();
    if (eng_tables_update())
        ui.redraw = 1;
    load_guard();
    ann_tick(now);
    if (ui.msg_until && now >= ui.msg_until) {
        ui.msg_until = 0;
        ui.redraw = 1;
    }
    if (ui.big_until && now >= ui.big_until) {
        ui.big_until = 0;
        ui.redraw = 1;
    }
    if (eng_midi_count() != last_midi) {   /* (a MIDI message may have changed anything) */
        last_midi = eng_midi_count();
        ui.redraw = 1;
    }
    if (eng_seq_pos() != last_pos) { last_pos = eng_seq_pos(); ui.dirty |= DS_PIC; }   /* 0.5: the step */
    if (eng_voices() != last_v) { last_v = eng_voices(); ui.dirty |= DS_ROW2; }       /* the footer's count */
    {                                  /* 0.4: a grab that finished (full) turns GRAB off and says so */
        static uint32_t gv;
        if (eng_grab_version() != gv) {
            char t[12];
            gv = eng_grab_version();
            eng_p[GR_GO] = 0;
            secs_text(eng_grab_secs(), t);
            app_say("GRABBED", t);
        } else if (eng_p[GR_GO] && eng_grab_state() == 0) {
            eng_p[GR_GO] = 0;          /* stopped by the engine (nothing came) */
            ui.redraw = 1;
        }
    }
    if (intro_running(&ui.intro)) {    /* 0.4: the start-up animation instead of the screen, while it runs */
        int32_t ms = intro_frame(&ui.intro, now);
        if (ms >= 0) intro_draw(ms);
        else if (ms == INTRO_END) ui.redraw = 1;
    }
    if (!intro_running(&ui.intro))
        screen(now);                   /* 0.5: only the bands that changed, the moving pictures ~30 times a second */
    /* the player's settings save themselves a few seconds after they change, once nothing is sounding: writing
     * the flash stops the audio for a moment (0.4.1, as PRISM 0.3.1: the drop a few seconds after a sound
     * change). Playing on puts it off; a sound saved with SAVE stores them at once. */
    if (set_dirty) {
        if (!save_t) save_t = now;
        else if (now - save_t > 4000u && quiet_now()) { settings_save(); save_t = 0; }
    } else {
        save_t = 0;
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "page"))
        *got = ui.page;
    else if (!strcmp(what, "slot"))
        *got = cur_slot;
    else if (!strcmp(what, "voices"))
        *got = eng_voices();
    else if (!strcmp(what, "edited"))
        *got = edited;
    else if (!strcmp(what, "inlevel"))
        *got = (int)(eng_in_level() * 100.0f + 0.5f);
    else if (!strcmp(what, "inlive"))
        *got = eng_in_live();
    else if (!strcmp(what, "inmode"))
        *got = eng_p[IN_MODE];
    else if (!strcmp(what, "seqlen"))
        *got = eng_p[SQ_LEN];
    else if (!strcmp(what, "playing"))
        *got = eng_seq_playing();
    else if (!strcmp(what, "octave"))
        *got = set.octave;
    else if (!strcmp(what, "tables"))
        *got = eng_tables_ready();
    else if (!strcmp(what, "bpm"))
        *got = (int)(eng_bpm() + 0.5f);
    else if (!strcmp(what, "ext"))
        *got = eng_ext_clock();
    else if (!strcmp(what, "row2"))
        *got = ui.row2;
    else if (!strcmp(what, "grab"))           /* 0.4: 0 idle, 1 waiting, 2 grabbing */
        *got = eng_grab_state();
    else if (!strcmp(what, "grabms"))
        *got = (int)(eng_grab_secs() * 1000.0f + 0.5f);
    else if (!strcmp(what, "grabcap"))
        *got = (int)(eng_grab_cap_secs() * 1000.0f + 0.5f);
    else if (!strcmp(what, "follow"))         /* the note FOLLOW plays, in tenths of a semitone (0: none) */
        *got = (int)(eng_follow_pitch() * 10.0f + 0.5f);
    else if (what[0] == 'k' && what[1] >= '0' && what[1] <= '7' && !what[2])   /* kN: knob N's value on this page (4..7: lower row) */
        *got = page_param(ui.page, what[1] - '0') >= 0 ? eng_p[page_param(ui.page, what[1] - '0')] : -999;
    else if (!strcmp(what, "lagn"))           /* 0.5: knob turns timed to the screen */
        *got = perf.nlag;
    else if (!strcmp(what, "lagms"))          /* the last one, in simulated ms (the host's own drawing takes none) */
        *got = (int)perf.lag_sim_ms;
    else if (!strcmp(what, "fps"))            /* frames drawn in the last full second */
        *got = (int)perf.fps;
    else if (!strcmp(what, "bps"))            /* bands drawn in it */
        *got = (int)perf.bps;
    else if (!strcmp(what, "frames"))
        *got = (int)perf.tot_frames;
    else if (what[0] == 'b' && what[1] == 'a' && what[2] == 'n' && what[3] == 'd' && what[4] >= '0' && what[4] <= '3')
        *got = (int)perf.tot_bands[what[4] - '0'];   /* band0..band3: head, picture, knobs, knobs and footer */
    else if (!strcmp(what, "live"))           /* the snapshot: 2 a voice held, 1 released, 0 none */
        *got = eng_live()->on;
    else if (!strcmp(what, "loadmax"))
        *got = perf.load_max > perf.load_max_prev ? perf.load_max : perf.load_max_prev;
    else if (!strcmp(what, "unsaved"))  /* settings changed and not yet written to the flash */
        *got = set_dirty;
    else if (!strncmp(what, "p", 1) && what[1] >= '0' && what[1] <= '9')   /* pN: parameter N's value */
        *got = eng_p[atoi(what + 1) % NPARAM];
    else
        return 0;
    return 1;
}
#endif
