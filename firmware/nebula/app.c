/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * The UI shared by NEBULA and PRISM: the pages, the controls, the sounds (factory.h, 30 to save), the screen. Part of
 * the unity build, after the platform (gfx.c and announce.c in scope); the engine is dsp/engine.c, compiled apart.
 * flavor.h says which synth this is. */
#include "fastmath.h"
#include "dsp/engine.h"
#include "viz/viz.c"                   /* the moving pictures (shared with WAVE EIGHT) */

/* ------------------------------------------------------------ parameters --- */
typedef struct {
    const char *name;
    int16_t lo, hi;
    uint8_t kind;
} pinfo_t;
#define PX_INFO(id, nm, lo, hi, def, kind) {nm, lo, hi, kind},
static const pinfo_t PI[NPARAM] = {PARAMS(PX_INFO)};

static const char *const SUBW_NAME[] = {"SINE", "TRI", "SAW", "SQUARE"};
static const char *const NOISE_NAME[] = {"WHITE", "PINK", "DIGITAL", "CRACKLE"};
static const char *const VMODE_NAME[] = {"POLY", "MONO", "LEGATO", "UNISON"};
static const char *const PORTA_NAME[] = {"ALWAYS", "LEGATO"};
#if !FLAV_PRISM
static const char *const FTYPE_NAME[NFT] = {"THRU", "LP", "HP", "BP", "NOTCH", "LP+BP", "HP+BP", "PEAK", "ALLPASS"};
static const char *const DST_NAME[NDST] = {"OFF", "1 PITCH", "1 SHAPE", "1 PW", "1 LEVEL", "2 PITCH", "2 SHAPE", "2 PW",
                                           "2 LEVEL", "FM", "SUB LVL", "NOISE LVL", "RING", "2P CUT", "2P RESO",
                                           "4P CUT", "4P RESO", "CUTOFF", "BALANCE", "DRIVE", "AMP", "PAN",
                                           "LFO1 RATE", "LFO2 RATE", "LFO3 RATE", "PITCH", "ENV SPEED"};
static const char *const ROUTE_NAME[] = {"SERIES", "PARALLEL"};
#else
static const char *const FTYPE_NAME[NFT] = {"OFF", "LP6", "LP12", "LP18", "LP24", "LP SOFT", "DIODE", "HP6", "HP12",
                                            "HP24", "BP12", "BP24", "NOTCH", "PEAK", "LP+BP", "COMB+", "COMB-",
                                            "VOWEL", "PHASER", "LO-FI", "FOLD LP"};
static const char *const DST_NAME[NDST] = {"OFF", "1 PITCH", "1 SHAPE", "1 LEVEL", "2 PITCH", "2 SHAPE", "2 LEVEL",
                                           "3 PITCH", "3 SHAPE", "3 LEVEL", "FM", "NOISE LVL", "RING", "F1 CUT",
                                           "F1 RESO", "F2 CUT", "F2 RESO", "CUTOFF", "BALANCE", "DRIVE", "AMP", "PAN",
                                           "LFO1 RATE", "LFO2 RATE", "LFO3 RATE", "PITCH", "ENV SPEED"};
static const char *const ROUTE_NAME[] = {"SERIES", "PARALLEL", "SPLIT"};
#endif
static const char *const WAVE_NAME[] = {"SAW", "PULSE", "TRI", "SINE"};
static const char *const OSYNC_NAME[] = {"OFF", "HARD", "SOFT"};
static const char *const LOOP_NAME[] = {"OFF", "LOOP", "BOUNCE"};
static const char *const CHMODE_NAME[] = {"CHORUS", "ENSEMBLE", "FLANGER"};
static const char *const LSHAPE_NAME[] = {"SINE", "TRI", "RAMP UP", "RAMP DN", "SQUARE", "S&H", "SMOOTH", "PULSE"};
static const char *const DIV_NAME[15] = {"OFF", "8 BAR", "4 BAR", "2 BAR", "1 BAR", "1/2", "1/4D", "1/4", "1/4T",
                                         "1/8D", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char *const LMODE_NAME[] = {"FREE", "RETRIG", "ONCE"};
static const char *const POL_NAME[] = {"BIPOLAR", "UNIPOLAR"};
static const char *const SRC_NAME[NSRC] = {"OFF", "ENV 1", "ENV 2", "ENV 3", "LFO 1", "LFO 2", "LFO 3", "VELO",
                                           "NOTE", "MOD WHL", "PRESS", "RANDOM", "BEND", "MACRO 1", "MACRO 2",
                                           "MACRO 3", "MACRO 4", "INPUT"};
static const char *const DIST_NAME[] = {"OFF", "SOFT", "HARD", "FOLD", "BITS", "RATE"};
static const char *const ARP_NAME[] = {"OFF", "UP", "DOWN", "UP-DOWN", "RANDOM", "ORDER", "CHORD"};
static const char *const KEYS_NAME[] = {"PLAY", "TRANSP"};
static const char *const CLOCK_NAME[] = {"AUTO", "INTERNAL"};
#if FLAV_PRISM
static const char *const INMODE_NAME[] = {"OFF", "THRU", "FX", "FILTER", "VOCODER", "RING/FM", "PITCH", "SAMPLE"};
#else
static const char *const INMODE_NAME[] = {"OFF", "THRU", "FX", "FILTER", "RING/FM", "PITCH", "SAMPLE"};
#endif

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}
static char *text_end(char *s) { while (*s) s++; return s; }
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
/* a parameter's value, as the screen shows it */
static void value_text(int id, char *b)
{
    int v = eng_p[id];
    b[0] = 0;
    switch (PI[id].kind) {
    case K_BIP: case K_OCT: case K_SEMI: case K_CENT: sint_text(v, b); break;
    case K_ONOFF: case K_TRK: text_cpy(b, v ? "ON" : "OFF"); break;
    case K_SUBW: text_cpy(b, SUBW_NAME[v & 3]); break;
    case K_SUBOCT: text_cpy(b, v == 2 ? "-2 OCT" : "-1 OCT"); break;
    case K_NOISE: text_cpy(b, NOISE_NAME[v & 3]); break;
    case K_VMODE: text_cpy(b, VMODE_NAME[v & 3]); break;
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
        if (eng_p[DL_SYNC]) text_cpy(b, DIV_NAME[eng_p[DL_SYNC] % 15]);   /* synced: the note value (a turn frees it) */
        else secs_text(0.01f * fm_exp2f((float)v * 0.062f), b);
        break;
    case K_ARP: text_cpy(b, ARP_NAME[v % 7]); break;
    case K_SQKEYS: text_cpy(b, KEYS_NAME[v & 1]); break;
    case K_CLOCK: text_cpy(b, CLOCK_NAME[v & 1]); break;
    case K_PAN:
        if (v == 0) text_cpy(b, "C");
        else { text_cpy(b, v < 0 ? "L" : "R"); int_text(v < 0 ? -v : v, b + 1); }
        break;
    case K_SHAPE:                      /* NEBULA's morph: the four waves by name, the rest a number */
        if (v == 0) text_cpy(b, "SINE");
        else if (v == 33) text_cpy(b, "TRI");
        else if (v == 67) text_cpy(b, "SAW");
        else if (v == 100) text_cpy(b, "PULSE");
        else { text_cpy(b, v < 33 ? "SIN>" : v < 67 ? "TRI>" : "SAW>"); int_text(v, b + 4); }
        break;
    case K_PW: int_text(v, b); text_cat(b, "%"); break;
    case K_OSYNC: text_cpy(b, OSYNC_NAME[v % 3]); break;
    case K_RESET: text_cpy(b, v ? "RESET" : "FREE"); break;
    case K_BREAK: if (v < 0) text_cpy(b, "OFF"); else int_text(v, b); break;
    case K_LOOP: text_cpy(b, LOOP_NAME[v % 3]); break;
    case K_ROUTE: text_cpy(b, ROUTE_NAME[v % (int)(sizeof ROUTE_NAME / sizeof ROUTE_NAME[0])]); break;
    case K_POLES: int_text(v * 6, b); text_cat(b, " dB"); break;
    case K_WAVE: text_cpy(b, WAVE_NAME[v & 3]); break;
    case K_CHMODE: text_cpy(b, CHMODE_NAME[v % 3]); break;
    case K_INMODE: text_cpy(b, INMODE_NAME[v % IN_NMODE]); break;
    case K_REC: text_cpy(b, v ? "ARMED" : "OFF"); break;
    case K_QUAL: text_cpy(b, v ? "LO-FI" : "CLEAN"); break;
    case K_DB: {                       /* IN LEVEL: -24 .. +24 dB, 50 as sent */
        sint_text((v - 50) * 48 / 100, b);
        text_cat(b, " dB");
        break;
    }
    case K_LOWCUT:
        if (v <= 0) text_cpy(b, "OFF");
        else { int_text((int)(20.0f * fm_exp2f((float)v * 0.07f) + 0.5f), b); text_cat(b, " Hz"); }
        break;
    case K_HICUT:
        if (v <= 0) text_cpy(b, "OFF");
        else {
            int hz = (int)(20000.0f * fm_exp2f(-(float)v * 0.05f) + 0.5f);
            if (hz >= 1000) {
                char t[8];
                int_text(hz / 1000, b); text_cat(b, "."); int_text(hz / 100 % 10, t); text_cat(b, t); text_cat(b, " kHz");
            }
            else { int_text(hz, b); text_cat(b, " Hz"); }
        }
        break;
    case K_BANDS: int_text(v <= 0 ? 8 : v == 1 ? 12 : 16, b); break;
    case K_MS: int_text((int)(5.0f * fm_exp2f((float)v * 0.0532f) + 0.5f), b); text_cat(b, " ms"); break;
    case K_SHIFT: sint_text(v, b); break;
    default: int_text(v, b);
    }
}

/* the name a cell shows: on an oscillator's page the page says which, so "1 " goes */
static int strip_num;
static const char *short_name(int id)
{
    const char *n = PI[id].name;
    if (strip_num && n[0] >= '1' && n[0] <= '3' && n[1] == ' ')
        return n + 2;
    return n;
}

/* --------------------------------------------------------------- pages --- */
enum { SEC_OSC, SEC_MIX, SEC_FILT, SEC_ENV, SEC_LFO, SEC_VOICE, SEC_FX, SEC_ARP, SEC_SEQ, NSEC };
#define PN (-1)
typedef struct {
    const char *title;
    uint8_t sec;
    int16_t p[8];                      /* K1..K4, then K1..K4 with SEL held */
} page_t;
static const page_t PAGES[] = {
#if !FLAV_PRISM
    {"OSC 1", SEC_OSC, {O1_SHAPE, O1_PW, O1_OCT, O1_SEMI, O1_FINE, O1_SYNC, O1_FM, SUB_OCT}},
    {"OSC 2", SEC_OSC, {O2_SHAPE, O2_PW, O2_OCT, O2_SEMI, O2_FINE, O2_TRK, O_RESET, O_PWM}},
    {"MIXER", SEC_MIX, {MX_O1, MX_O2, MX_SUB, MX_NOISE, MX_RING, NOISE_TYPE, NOISE_TONE, SUB_WAVE}},
    {"USB IN", SEC_MIX, {IN_MODE, IN_LEVEL, IN_LOW, IN_HIGH, IN_GATE, IN_FOLLOW, IN_MON, IN_PAN}},
    {"USB IN PLAYS", SEC_MIX, {IN_RAMT, IN_FMAMT, IN_POCT, IN_SNAP, IN_REC, IN_QUAL, IN_LOOP, IN_START}},
    {"2-POLE FILTER", SEC_FILT, {F1_TYPE, F1_CUT, F1_RES, F1_DRIVE, F1_KEY, F1_ENV, F1_VEL, F1_FM}},
    {"4-POLE FILTER", SEC_FILT, {F2_CUT, F2_RES, F2_POLES, F2_ROUTE, F2_KEY, F2_ENV, F2_VEL, F_BAL}},
#else
    {"OSC 1", SEC_OSC, {O1_WAVE, O1_SHAPE, O1_OCT, O1_SEMI, O1_FINE, O1_LEVEL, O1_FM, O_RESET}},
    {"OSC 2", SEC_OSC, {O2_WAVE, O2_SHAPE, O2_OCT, O2_SEMI, O2_FINE, O2_LEVEL, O2_SYNC, O2_TRK}},
    {"OSC 3", SEC_OSC, {O3_WAVE, O3_SHAPE, O3_OCT, O3_SEMI, O3_FINE, O3_LEVEL, O3_SYNC, O3_TRK}},
    {"MIXER", SEC_MIX, {O1_LEVEL, O2_LEVEL, O3_LEVEL, MX_NOISE, MX_RING, NOISE_TYPE, NOISE_TONE, O1_FM}},
    {"USB IN", SEC_MIX, {IN_MODE, IN_LEVEL, IN_LOW, IN_HIGH, IN_GATE, IN_FOLLOW, IN_MON, IN_PAN}},
    {"USB IN PLAYS", SEC_MIX, {IN_RAMT, IN_FMAMT, IN_POCT, IN_SNAP, IN_REC, IN_QUAL, IN_LOOP, IN_START}},
    {"VOCODER", SEC_MIX, {VC_MIX, VC_SHIFT, VC_SIBIL, VC_RESP, VC_BANDS, VC_NOISE, VC_EMPH, VC_WIDTH}},
    {"FILTER 1", SEC_FILT, {F1_TYPE, F1_CUT, F1_RES, F1_DRIVE, F1_KEY, F1_ENV, F1_VEL, F1_PAN}},
    {"FILTER 2", SEC_FILT, {F2_TYPE, F2_CUT, F2_RES, F2_DRIVE, F2_KEY, F2_ENV, F2_VEL, F2_PAN}},
    {"FILTER ROUTING", SEC_FILT, {F_ROUTE, F_BAL, F_LINK, F_FM, PN, PN, PN, PN}},
#endif
    {"ENV 1 AMP", SEC_ENV, {E1_ATK, E1_DEC, E1_SUS, E1_REL, E1_DLY, E1_BRK, E1_SLP, E1_LOOP}},
    {"ENV 2 FILTER", SEC_ENV, {E2_ATK, E2_DEC, E2_SUS, E2_REL, E2_DLY, E2_BRK, E2_SLP, E2_LOOP}},
    {"ENV 3 MOD", SEC_ENV, {E3_ATK, E3_DEC, E3_SUS, E3_REL, E3_DLY, E3_BRK, E3_SLP, E3_LOOP}},
    {"ENV MORE", SEC_ENV, {E1_CURVE, E2_CURVE, E3_CURVE, E_KEYT, E1_VEL, E2_VEL, E3_VEL, E3_PITCH}},
    {"LFO 1", SEC_LFO, {L1_SHAPE, L1_RATE, L1_SYNC, L1_MODE, L1_FADE, L1_PHASE, L1_SMOOTH, L1_POL}},
    {"LFO 2", SEC_LFO, {L2_SHAPE, L2_RATE, L2_SYNC, L2_MODE, L2_FADE, L2_PHASE, L2_SMOOTH, L2_POL}},
    {"LFO 3", SEC_LFO, {L3_SHAPE, L3_RATE, L3_SYNC, L3_MODE, L3_FADE, L3_PHASE, L3_SMOOTH, L3_POL}},
    {"VOICE", SEC_VOICE, {V_MODE, V_VOICES, V_GLIDE, V_BEND, V_SPREAD, V_DRIFT, V_VOLUME, V_PORTA}},
    {"UNISON + ANALOG", SEC_VOICE, {U_STACK, U_DET, U_WIDTH, V_SLOP, V_PUNCH, V_SAT, PN, PN}},
    {"MATRIX", SEC_VOICE, {PN, PN, PN, PN, MAC1, MAC2, MAC3, MAC4}},
    {"DISTORTION", SEC_FX, {DS_TYPE, DS_DRIVE, DS_MIX, DS_TONE, DS_BIAS, DS_OUT, PN, PN}},
    {"CHORUS", SEC_FX, {CH_MIX, CH_RATE, CH_DEPTH, CH_FB, CH_TIME, CH_SPREAD, CH_LOW, CH_MODE}},
    {"DELAY", SEC_FX, {DL_MIX, DL_TIME, DL_FB, DL_TONE, DL_SYNC, DL_PING, DL_LOW, DL_DUCK}},
    {"REVERB", SEC_FX, {RV_MIX, RV_SIZE, RV_DAMP, RV_WIDTH, RV_PRE, RV_LOW, PN, PN}},
    {"MASTER", SEC_FX, {MS_LOW, MS_HIGH, MS_WIDTH, MS_COMP, V_VOLUME, PN, PN, PN}},
    {"ARP", SEC_ARP, {AR_MODE, AR_RATE, AR_OCT, AR_GATE, AR_SWING, AR_LATCH, AR_REP, SQ_BPM}},
    {"SEQUENCER", SEC_SEQ, {SQ_BPM, SQ_RATE, SQ_GATE, SQ_SWING, SQ_LEN, SQ_TRANS, SQ_KEYS, SQ_CLOCK}},
};
#define NPAGE ((int)(sizeof PAGES / sizeof PAGES[0]))
static const int8_t SEC_BTN[NSEC] = {B_HOME, B_EDIT, B_GLO, B_ENV, B_LFO, B_SEL, B_FX, B_ARP, B_SEQ};
static int PG_MATRIX, PG_SEQ;          /* found at start-up */

/* the big knobs: ALGO the main cutoff (SEL: its resonance), SEL + PRESET and SEL + SELECT a wave each */
#if !FLAV_PRISM
#define ENC_ALGO F2_CUT
#define ENC_ALGO_S F2_RES
#define ENC_PRESET_S O1_SHAPE
#define ENC_SELECT_S O2_SHAPE
#define LEVEL1 MX_O1
#else
#define ENC_ALGO F1_CUT
#define ENC_ALGO_S F1_RES
#define ENC_PRESET_S O1_SHAPE
#define ENC_SELECT_S F2_CUT
#define LEVEL1 O1_LEVEL
#endif

/* the parameter a control turns on this page (the matrix page's top row is its selected slot) */
static int mslot;
static int page_param(int pg, int k)
{
    if (pg == PG_MATRIX && k < 4)
        return k == 0 ? PN : M1_SRC + 3 * mslot + (k - 1);
    return PAGES[pg].p[k];
}

/* ---------------------------------------------------------------- sounds --- */
#if !FLAV_PRISM
#define BANK_MAGIC 0x4E454231u         /* "NEB1" */
#define SET_MAGIC 0x4E455331u          /* "NES1" */
#else
#define BANK_MAGIC 0x50524231u         /* "PRB1" */
#define SET_MAGIC 0x50525331u          /* "PRS1" */
#endif
#define NUSER 30
typedef struct {
    char name[12];
    uint8_t p[NPATCH];                 /* each value less its lowest: a byte (every range fits 0..255) */
} patch_t;
typedef struct {
    uint32_t magic;
    uint16_t nparam, rsv;
    patch_t s[10];
} bank_t;
static bank_t bank[3] PLAT_POOL;

/* the factory sounds: the defaults, then these changes */
typedef struct {
    const char *name;
    const int16_t *set;               /* id, value pairs, ending -1 */
} fact_t;
#include "factory.h"                   /* F01.. per synth: factory.h beside flavor.h */

/* ------------------------------------------------------------- settings --- */
typedef struct {
    uint32_t magic;
    int8_t octave, transpose;
    uint8_t slot, rsv;
    int16_t g[NGLOBAL];
    uint8_t seq[16];
} settings_t;
static settings_t set;

static char cur_name[12];
static int cur_slot;                   /* 0..NFACT-1 factory, then the 30 user slots */
static uint8_t edited, set_dirty;

static int user_used(int u) { return bank[u / 10].s[u % 10].name[0] != 0; }

static void load_defaults(void)
{
    int i;
    for (i = 0; i < NPATCH; i++)
        eng_p[i] = eng_pdef[i];
}
static void load_slot(int slot)
{
    int i;
    load_defaults();
    if (slot < NFACT) {
        const int16_t *s = FACT[slot].set;
        for (; s[0] >= 0; s += 2)
            eng_p[s[0]] = s[1];
        text_cpy(cur_name, FACT[slot].name);
    } else {
        const patch_t *p = &bank[(slot - NFACT) / 10].s[(slot - NFACT) % 10];
        for (i = 0; i < NPATCH; i++)
            eng_p[i] = (int16_t)(PI[i].lo + p->p[i]);
        for (i = 0; i < 11; i++)
            cur_name[i] = p->name[i];
        cur_name[11] = 0;
    }
    for (i = 0; i < NPATCH; i++) {     /* whatever was stored, inside its range */
        if (eng_p[i] < PI[i].lo) eng_p[i] = PI[i].lo;
        if (eng_p[i] > PI[i].hi) eng_p[i] = PI[i].hi;
    }
    eng_p[IN_REC] = 0;                 /* a stored RECORD never arms a recording by itself */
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
        if (k->nparam == 0 || k->nparam > NPATCH) {   /* not ours to read: start the bank empty */
            for (i = 0; i < (int)sizeof k->s; i++)
                ((uint8_t *)k->s)[i] = 0;
        } else if (k->nparam < NPATCH) {  /* saved by an older version: shorter patches, moved up to the new size,
                                           * last first (they only move later); the new parameters get defaults */
            int old = 12 + k->nparam, nw = (int)sizeof(patch_t);
            uint8_t *base = (uint8_t *)k->s;
            for (s = 9; s >= 0; s--) {
                for (i = old - 1; i >= 0; i--)
                    base[s * nw + i] = base[s * old + i];
                for (i = k->nparam; i < NPATCH; i++)
                    k->s[s].p[i] = (uint8_t)(eng_pdef[i] - PI[i].lo);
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
    set.rsv = NFACT;
    for (i = 0; i < NGLOBAL; i++)
        set.g[i] = eng_pdef[NPATCH + i];
    for (i = 0; i < 16; i++)
        set.seq[i] = 0;
}

static void settings_save(void)
{
    int i;
    for (i = 0; i < NGLOBAL; i++)
        set.g[i] = eng_p[NPATCH + i];
    for (i = 0; i < 16; i++)
        set.seq[i] = eng_seq[i];
    if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0)
        set_dirty = 0;
}

static void smpf_load(void);           /* the kept SAMPLE take (below, with the frame code) */

/* the opening picture (viz/intro.c): on from power-up until it ends or anything is touched */
static struct { uint8_t on; uint32_t t0; } intro;

void app_init(void)
{
    int i;
    eng_init();
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC
        || set.octave < -3 || set.octave > 3 || set.transpose < -12 || set.transpose > 12)
        settings_defaults();
    for (i = 0; i < NGLOBAL; i++) {
        int v = set.g[i], id = NPATCH + i;
        eng_p[id] = (int16_t)(v < PI[id].lo || v > PI[id].hi ? eng_pdef[id] : v);
    }
    for (i = 0; i < 16; i++)
        eng_seq[i] = set.seq[i] < 128 ? set.seq[i] : 0;
    banks_load();
    {   /* the last sound played: a user slot keeps pointing at the same user sound when the factory list grows */
        int was = set.rsv ? set.rsv : NFACT_02;
        if (was != NFACT && set.slot >= was) set.slot = (uint8_t)(set.slot + NFACT - was);
        if (set.rsv != NFACT) { set.rsv = NFACT; set_dirty = 1; }
    }
    if (set.slot >= NFACT + NUSER || (set.slot >= NFACT && !user_used(set.slot - NFACT)))
        set.slot = 1;
    load_slot(set.slot);
    smpf_load();                       /* the last SAMPLE take, if one was kept */
}

/* -------------------------------------------------------- the USB input --- */
/* The computer's audio (the FM-1 as its output device) reaches an app only as the platform's playback, mixed after the
 * render (bsp/chip/usb.c uac_play, device/uac_mix.h). USB IN reads it first: the same samples, read the same way, a
 * render early, changing nothing (uac_play still reads them and moves the ring on); plat_usb_play_gain then says how
 * much of it the platform plays as it came (THRU: IN LEVEL; the other modes: MONITOR; OFF: none). */
static float usb_in[2 * 256];
#if !defined(PLAT_HOST) && defined(FELUCCA_UAC_OUT) && FELUCCA_UAC_OUT
static int usb_peek(float *o, uint32_t n)
{
    uint32_t r = uo_r, w = uo_w, fill = w - r, pos = uo.pos, step, i;
    float err = uo.err, adj;
    if (!uo.alt || !usb.config)
        return 0;
    if (!uo.go) {
        if (fill < UO_TGT)
            return 0;
        r = w - UO_TGT;
        pos = 0;
        err = 0.0f;
        fill = UO_TGT;
    }
    err += ((float)fill - (float)UO_TGT - err) * 0.05f;
    adj = err * 2.0f;
    adj = adj > 400.0f ? 400.0f : adj < -400.0f ? -400.0f : adj;
    step = (uint32_t)(65510.0f + adj);
    if (fill < (uint32_t)(((uint64_t)n * step) >> 16) + 2u)
        return 0;
    RING_PUBLISH();
    for (i = 0; i < n; i++) {
        uint32_t k = pos >> 16, a = uo_ring[(r + k) & (UO_N - 1u)], b = uo_ring[(r + k + 1u) & (UO_N - 1u)];
        float fr = (float)(pos & 0xFFFFu) * (1.0f / 65536.0f);
        float l = (float)(int16_t)a + ((float)(int16_t)b - (float)(int16_t)a) * fr;
        float rr = (float)(int16_t)(a >> 16) + ((float)(int16_t)(b >> 16) - (float)(int16_t)(a >> 16)) * fr;
        o[2u * i] = l * (1.0f / 32768.0f);
        o[2u * i + 1u] = rr * (1.0f / 32768.0f);
        pos += step;
    }
    return 1;
}
#elif defined(PLAT_HOST)
/* the simulator: usbin FILE.wav plays a file as the computer would (44.1 kHz, 16-bit, mono or stereo) */
static float *hin;
static uint32_t hin_n, hin_pos;
static int usb_peek(float *o, uint32_t n)
{
    uint32_t i;
    if (!hin || hin_pos >= hin_n)
        return 0;
    for (i = 0; i < n; i++, hin_pos++) {
        float l = hin_pos < hin_n ? hin[2 * hin_pos] : 0.0f, r = hin_pos < hin_n ? hin[2 * hin_pos + 1] : 0.0f;
        o[2 * i] = l;
        o[2 * i + 1] = r;
    }
    return 1;
}
static int hin_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    uint8_t h[12], ck[8];
    int ch = 0, bits = 0;
    uint32_t i;
    free(hin); hin = 0; hin_n = hin_pos = 0;
    if (!f) return 0;
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) { fclose(f); return 0; }
    while (fread(ck, 1, 8, f) == 8) {
        uint32_t len = ck[4] | ck[5] << 8 | ck[6] << 16 | (uint32_t)ck[7] << 24;
        if (!memcmp(ck, "fmt ", 4)) {
            uint8_t fm[16];
            if (len < 16 || fread(fm, 1, 16, f) != 16) break;
            ch = fm[2]; bits = fm[14];
            fseek(f, (long)(len - 16 + (len & 1)), SEEK_CUR);
        } else if (!memcmp(ck, "data", 4) && ch >= 1 && ch <= 2 && bits == 16) {
            int16_t *d = malloc(len);
            uint32_t fr = len / (2u * (uint32_t)ch);
            if (!d || fread(d, 1, len, f) != len) { free(d); break; }
            hin = malloc(sizeof(float) * 2u * fr);
            for (i = 0; hin && i < fr; i++) {
                hin[2 * i] = (float)d[i * (uint32_t)ch] * (1.0f / 32768.0f);
                hin[2 * i + 1] = (float)d[i * (uint32_t)ch + (uint32_t)ch - 1u] * (1.0f / 32768.0f);
            }
            hin_n = hin ? fr : 0;
            free(d);
            break;
        } else fseek(f, (long)(len + (len & 1)), SEEK_CUR);
    }
    fclose(f);
    return hin_n > 0;
}
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)b, (void)c, (void)d;
    if (!strcmp(cmd, "set")) {                 /* set ID VALUE: a parameter straight (a test's shortcut) */
        int id = atoi(a);
        if (id >= 0 && id < NPARAM) eng_p[id] = (int16_t)atoi(b);
        return 1;
    }
    if (!strcmp(cmd, "intro")) {               /* intro: the opening picture now (off in the simulator by default) */
        intro.on = 1; intro.t0 = plat_ms(); return 1;
    }
    if (!strcmp(cmd, "usbin")) {               /* usbin FILE.wav | usbin stop */
        if (!strcmp(a, "stop")) { free(hin); hin = 0; hin_n = hin_pos = 0; return 1; }
        if (!hin_load(a)) { printf("usbin: can't read %s (44.1 kHz 16-bit wav)\n", a); return 1; }
        return 1;
    }
    return 0;
}
#else
static int usb_peek(float *o, uint32_t n) { (void)o, (void)n; return 0; }
#endif

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    int mode = eng_p[IN_MODE], got;
    uint32_t q;
    if (n > 256u) n = 256u;
    got = mode != IN_OFF && usb_peek(usb_in, n);
    eng_input(got ? usb_in : 0, n);
    eng_render(lr, n, master_q12);
    if (mode == IN_THRU) {                     /* THRU: as sent at IN LEVEL (the platform's gain goes to as sent) */
        float g = fm_exp2f((float)(eng_p[IN_LEVEL] - 50) * 0.08f) * 4096.0f;
        q = g >= 4096.0f ? 4096u : (uint32_t)g;
    } else if (mode == IN_OFF) {
        q = 0;
    } else {
        q = (uint32_t)eng_p[IN_MON] * 4096u / 100u;
    }
    plat_usb_play_gain(q);
#ifdef PLAT_HOST
    if (got && q) {                            /* (the simulator has no playback of its own: as the FM-1 would) */
        float g = (float)q * (1.0f / 4096.0f) * (float)master_q12 * (1.0f / 4096.0f) * 8300000.0f;
        uint32_t i;
        for (i = 0; i < 2u * n; i++)
            lr[i] += (int32_t)(usb_in[i] * g);
    }
#endif
}
void app_panic(void) { eng_panic(); }
void app_overload(void) { eng_shed(); }

/* ------------------------------------------------------------------- UI --- */
static struct {
    int page, sec_page[NSEC];
    char msg[2][24];
    uint32_t msg_until;
    uint32_t keys, btn;
    uint32_t sel_t;                    /* SEL went down; 0 = up */
    uint8_t sel_used;                  /* something else was used while SEL was held: it was SHIFT, not a tap */
    uint8_t row2, sel_hint;            /* the knobs locked on the lower row; the let-go hint shown */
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
    int shown_load;                    /* LOAD in the footer: a new reading twice a second, not every frame */
} ui;
static viz_lag_t lag;                  /* the screen's timings: a turn to its picture, a frame's drawing */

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

static void param_change(int id, int d)
{
    int v, lo = PI[id].lo, hi = PI[id].hi;
    char t[16];
    if (id < 0)
        return;
    if (id == DL_TIME && eng_p[DL_SYNC] > 0) {  /* the delay synced: TIME frees it, at the time it had */
        float sec = 60.0f / eng_bpm() * eng_div_beats(eng_p[DL_SYNC]);
        int tv = (int)(fm_log2f(sec * 100.0f) / 0.062f + 0.5f);
        eng_p[DL_TIME] = (int16_t)(tv < 0 ? 0 : tv > 100 ? 100 : tv);
        eng_p[DL_SYNC] = 0;
        d = 0;
        edited = 1;
        ui.big_id = id;
        ui.big_until = plat_ms() + 900u;
        ui.redraw = 1;
        app_say("DELAY SYNC", "OFF");
        return;
    }
    v = eng_p[id] + d;
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    if (v == eng_p[id])
        return;
    eng_p[id] = (int16_t)v;
    if (id < NPATCH) edited = 1;
    else set_dirty = 1;
    ui.big_id = id;
    ui.big_until = plat_ms() + 900u;
    viz_lag_input(&lag);               /* the turn: timed to its picture (SEL held: the footer shows it) */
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
        if (id < 0 || id >= NPATCH || id == V_VOLUME || id == LEVEL1 || id == V_VOICES || id == AR_MODE)
            continue;
        lo = PI[id].lo; hi = PI[id].hi;
        if (PI[id].kind == K_OCT || PI[id].kind == K_SEMI) { lo = lo / 2; hi = hi / 2; }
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
        p->p[i] = (uint8_t)(eng_p[i] - PI[i].lo);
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
}

/* the four knobs turn the lower row while SEL is held, and while it is locked there (SEL held
 * 0.6 s on its own and let go; the same again unlocks it). The lock is not saved. */
static int knob_row2(void) { return ui.row2 || ui.sel_t != 0; }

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
        int sec = k == B_HOME ? SEC_OSC : k == B_EDIT ? SEC_MIX : k == B_GLO ? SEC_FILT : k == B_ENV ? SEC_ENV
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
    if (intro.on) {                            /* the opening picture: the first key, button or knob ends it */
        int k2, hit = ((keys & ~ui.keys) | (btn ^ ui.btn)) != 0;
        for (k2 = 0; k2 < (int)NE; k2++) if (plat_enc(k2)) hit = 1;   /* (that first turn changes nothing; a key plays) */
        if (hit) { intro.on = 0; ui.redraw = 1; }
    }
    /* SEL: held, it is SHIFT; tapped alone, the SUB / VOICE / MATRIX pages */
    if ((btn >> B_SEL & 1u) && !(ui.btn >> B_SEL & 1u)) {
        ui.sel_t = now ? now : 1u;
        ui.sel_used = 0;
        ui.redraw = 1;
    } else if (!(btn >> B_SEL & 1u) && (ui.btn >> B_SEL & 1u)) {
        if (!ui.sel_used && !ui.saving) {
            if (now - ui.sel_t < 400u)
                section_press(SEC_VOICE);
            else if (now - ui.sel_t >= 600u) {   /* held on its own and let go: the knobs lock on the lower row, or come back */
                ui.row2 = (uint8_t)!ui.row2;
                if (ui.row2) app_say("LOWER ROW", "LOCKED"); else app_say("TOP ROW", "BACK");
            }
        }
        ui.sel_t = 0;
        ui.redraw = 1;
        lag.lag_max = lag.draw_max = 0;        /* the screen's timings start again: hold SEL to read them */
    }
    if (ui.sel_t && !ui.sel_used && !ui.saving && now - ui.sel_t >= 600u && !ui.sel_hint) {
        ui.sel_hint = 1;                       /* held long enough: say what letting go does */
        app_say("LET GO TO", ui.row2 ? "UNLOCK" : "LOCK");
    }
    if (!ui.sel_t || ui.sel_used) ui.sel_hint = 0;
    shift = ui.sel_t != 0;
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
        if (ui.saving) {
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
            if (shift) param_change(ENC_SELECT_S, accel(ENC_SELECT_S, e));
            else goto_page(ui.page + (e > 0 ? 1 : -1));
            break;
        case EN_ALGO:
            if (shift) param_change(ENC_ALGO_S, accel(ENC_ALGO_S, e));
            else param_change(ENC_ALGO, accel(ENC_ALGO, e));
            break;
        case EN_PRESET:
            if (shift) param_change(ENC_PRESET_S, accel(ENC_PRESET_S, e));
            else preset_step(e);
            break;
        default: {
            int kk = (int)(k - EN_K1) + (knob_row2() ? 4 : 0);
            if (ui.page == PG_MATRIX && kk == 0) {
                char t[4];
                mslot = ((mslot + (e > 0 ? 1 : -1)) % NMOD + NMOD) % NMOD;
                int_text(mslot + 1, t);
                app_say("SLOT", t);
            } else {
                int id = page_param(ui.page, kk);
                param_change(id, accel(id, e));
            }
        }
        }
    }
    if (btn != ui.btn)                 /* (a key's notes show in the footer and the pictures: they redraw themselves) */
        ui.redraw = 1;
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

void app_input_only(void) { input(); }

/* ---------------------------------------------------------------- screen --- */
/* The look (0.3): each synth wears its own panel. The top half is a display window, the bottom
 * half the knob panel under it. PRISM: a graphite panel under a lit ice-blue graphic display,
 * dark pixels on light. NEBULA: an aluminium panel with red LED meters under a deep blue display,
 * light pixels on dark. Colour keeps one meaning on both: the display's ink is what the sound
 * does, the meter colour is values, the alert colour is load. */
#if FLAV_PRISM
#define P_BG RGB(24, 27, 33)                   /* graphite */
#define P_RULE RGB(48, 54, 64)                 /* meter tracks */
#define P_LBL RGB(138, 150, 166)               /* silkscreen */
#define P_VAL RGB(242, 246, 250)               /* values */
#define P_VAL2 RGB(150, 160, 172)              /* values of the row not in use */
#define P_OFF RGB(84, 92, 104)                 /* labels of the row not in use, the footer */
#define P_LED RGB(64, 170, 245)                /* meters */
#define P_ALERT RGB(255, 140, 60)
#define D_BG RGB(170, 220, 244)                /* the lit display */
#define D_INK RGB(10, 35, 66)
#define D_DIM RGB(84, 134, 170)
#define D_FAINT RGB(142, 196, 226)
#define D_EDGE D_BG                            /* no bezel: the light is the edge */
#define PANEL_RULES 0
#define P_PRINT P_RULE
#define LED_DOTS 0
#else
#define P_BG RGB(198, 201, 206)                /* aluminium */
#define P_RULE RGB(160, 164, 170)              /* unlit LEDs */
#define P_PRINT RGB(128, 132, 138)             /* printed rules */
#define P_LBL RGB(70, 73, 80)                  /* print */
#define P_VAL RGB(20, 21, 24)
#define P_VAL2 RGB(96, 100, 108)
#define P_OFF RGB(128, 132, 139)
#define P_LED RGB(226, 36, 28)                 /* red LEDs */
#define P_ALERT RGB(226, 36, 28)
#define D_BG RGB(26, 58, 160)                  /* the blue display */
#define D_INK RGB(236, 243, 255)
#define D_DIM RGB(128, 156, 226)
#define D_FAINT RGB(46, 82, 186)
#define D_EDGE RGB(40, 42, 47)                 /* a dark bezel: the display sits in the metal */
#define PANEL_RULES 1
#define LED_DOTS 1
#endif
#define WX 6                                   /* the display window: x 6..233, screen rows 4..117 */
#define WW 228
#define TX 14                                  /* text inside it starts here */

/* the display window: band 0 holds its top (rows 4..59), band 1 its bottom (rows 0..57) */
static void window(int bottom)
{
    int32_t top = bottom ? 0 : 4, h = bottom ? 58 : 56, ye = bottom ? top + h - 1 : top, yc = bottom ? ye - 1 : ye + 1;
    cv_rect(WX, top, WW, h, D_EDGE);
    cv_rect(WX + 1, bottom ? top : top + 1, WW - 2, h - 1, D_BG);
    cv_rect(WX, ye, 2, 1, P_BG);               /* the corners cut by two pixels */
    cv_rect(WX + WW - 2, ye, 2, 1, P_BG);
    cv_rect(WX, yc, 1, 1, P_BG);
    cv_rect(WX + WW - 1, yc, 1, 1, P_BG);
}

/* a meter: a value's place in its range, from the middle when it goes both ways */
static float live_value(int id);
static void meter(int32_t x, int32_t y, int32_t w, int id, int lcd, float live)
{
    int lo = PI[id].lo, hi = PI[id].hi, v = eng_p[id], bip = lo < 0 && hi > 0 && PI[id].kind != K_OCT;
    uint16_t on = lcd ? D_INK : P_LED, off = lcd ? D_FAINT : P_RULE;
    int32_t f, h = lcd ? 4 : 2;
    if (hi <= lo) return;
#if LED_DOTS
    if (!lcd) {                                /* a row of LEDs, 3 x 3, every 5 px */
        int n = (int)((w + 2) / 5), i, m = n / 2, lit0, lit1;
        if (bip) {
            int32_t k = (int32_t)v * m / (v < 0 ? -lo : hi);
            lit0 = k < 0 ? m + (int)k : m;
            lit1 = k < 0 ? m : m + (int)k;
        } else {
            lit0 = 0;
            lit1 = (int)((int32_t)(v - lo) * (n - 1) / (hi - lo));
        }
        for (i = 0; i < n; i++)
            cv_rect(x + i * 5, y - 1, 3, 3, i >= lit0 && i <= lit1 ? on : off);
        if (live > -999.0f) {          /* where the modulation has it now: a dark dot over the row */
            float fl = (live - (float)lo) / (float)(hi - lo);
            int k = (int)(viz_clampf(fl, 0.0f, 1.0f) * (float)(n - 1) + 0.5f);
            cv_rect(x + k * 5, y - 1, 3, 3, P_VAL);
        }
        return;
    }
#endif
    cv_rect(x, y, w, h, off);
    if (bip) {
        int32_t m = x + w / 2;
        f = (int32_t)v * (w / 2) / (v < 0 ? -lo : hi);
        if (f >= 0) cv_rect(m, y, f ? f : 1, h, on);
        else cv_rect(m + f, y, -f, h, on);
    } else {
        f = (int32_t)(v - lo) * w / (hi - lo);
        cv_rect(x, y, f ? f : 1, h, on);
    }
    if (live > -999.0f) {              /* where the modulation has it now: a bright tick across the bar */
        float fl = (live - (float)lo) / (float)(hi - lo);
        cv_rect(x + (int32_t)(viz_clampf(fl, 0.0f, 1.0f) * (float)(w - 1)), y - 2, 1, h + 4, lcd ? D_INK : P_VAL);
    }
}

static void cell(int32_t x, int id, int lit)
{
    char t[16];
    const felucca_font_t *f = &FONT_B;
    if (id < 0) {
        cv_text(x + 4, 4, &FONT_XS, "-", P_OFF);
        return;
    }
    cv_text(x + 4, 2, &FONT_XS, short_name(id), lit ? P_LBL : P_OFF);
    value_text(id, t);
    if (text_w(f, t) > 54) f = &FONT_XS;
    cv_text(x + 4, 20, f, t, lit ? P_VAL : P_VAL2);
    if (lit) meter(x + 4, 41, 52, id, 0, live_value(id));
}

/* text in a box of ink, the display's highlight; returns the x after it */
static int32_t inverse(int32_t x, int32_t y, const felucca_font_t *f, const char *s)
{
    int32_t w = text_w(f, s);
    cv_rect(x, y - 1, w + 8, f->h + 2, D_INK);
    cv_text(x + 4, y, f, s, D_BG);
    return x + w + 8;
}


/* a section's first page: the pictures number the pages inside it from there */
static int first_page(int sec)
{
    int j;
    for (j = 0; PAGES[j].sec != sec; j++)
        ;
    return j;
}

/* ------------------------------------------------------------ the pictures --- */
/* 0.4: the pictures move. A look at the engine once a frame (eng_watch: what the render stored anyway, so the audio
 * pays nothing); the picture band redrawn up to 30 times a second while something moves, the other bands only when
 * what they show changes (a turn redraws the picture and its knob row, not the whole screen) */
static void note_name(int note, char *b)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[6];
    if (note < 0) note = 0;
    text_cpy(b, N[note % 12]);
    int_text(note / 12 - 1, o);
    text_cat(b, o);
}

#define PIC_W 210                              /* the pictures' width: the meters sit at the window's right */
static eng_watch_t W;
static viz_meter_t m_out[2], m_in;
static viz_hist_t h_in;
static uint32_t anim_n;                        /* frames looked at: the pictures' clock */
static float scroll;                           /* the oscillator picture's drift while notes play */

static const eng_wv_t *focus_voice(void) { return W.focus >= 0 ? &W.v[W.focus] : 0; }
static float dmod(int dst) { return W.focus >= 0 && dst > 0 ? W.d[dst] : 0.0f; }

/* a parameter's value with the modulation on it now (the knobs' second marker): -1000 when nothing moves it */
static float live_value(int id)
{
    const eng_wv_t *v = focus_voice();
    float x;
    if (!v) return -1000.0f;
    switch (id) {
#if !FLAV_PRISM
    case O1_SHAPE: x = dmod(D_O1_SHAPE) * 100.0f; break;
    case O2_SHAPE: x = dmod(D_O2_SHAPE) * 100.0f; break;
    case O1_PW: x = dmod(D_O1_PW) * 50.0f + (float)eng_p[O_PWM] * 0.45f * v->lfo[0]; break;
    case O2_PW: x = dmod(D_O2_PW) * 50.0f + (float)eng_p[O_PWM] * 0.45f * v->lfo[0]; break;
    case MX_O1: x = dmod(D_O1_LEVEL) * 100.0f; break;
    case MX_O2: x = dmod(D_O2_LEVEL) * 100.0f; break;
    case MX_SUB: x = dmod(D_SUB) * 100.0f; break;
    case F1_DRIVE: x = dmod(D_DRIVE) * 100.0f; break;
    case F1_CUT: return v->cut[0];
    case F2_CUT: return v->cut[1];
#else
    case O1_SHAPE: x = dmod(D_O1_SHAPE) * 100.0f; break;
    case O2_SHAPE: x = dmod(D_O2_SHAPE) * 100.0f; break;
    case O3_SHAPE: x = dmod(D_O3_SHAPE) * 100.0f; break;
    case O1_LEVEL: x = dmod(D_O1_LEVEL) * 100.0f; break;
    case O2_LEVEL: x = dmod(D_O2_LEVEL) * 100.0f; break;
    case O3_LEVEL: x = dmod(D_O3_LEVEL) * 100.0f; break;
    case F1_DRIVE: x = dmod(D_DRIVE) * 100.0f; break;
    case F2_DRIVE: x = dmod(D_DRIVE) * 100.0f; break;
    case F1_CUT: return v->cut[0];
    case F2_CUT: return v->cut[1];
#endif
    case F1_RES: x = dmod(D_F1_RES) * 100.0f; break;
    case F2_RES: x = dmod(D_F2_RES) * 100.0f; break;
    case MX_NOISE: x = dmod(D_NOISE) * 100.0f; break;
    case MX_RING: x = dmod(D_RING) * 100.0f; break;
    case O1_FM: x = dmod(D_FM) * 100.0f; break;
    case F_BAL: x = dmod(D_BAL) * 100.0f; break;
    default: return -1000.0f;
    }
    if (x > -0.5f && x < 0.5f) return -1000.0f;
    return (float)eng_p[id] + x;
}

/* the meters at the window's right: the output (left, right), USB IN when it is on */
static void draw_meters(void)
{
    viz_vmeter(219, 4, 3, 51, &m_out[0], W.out[0] >= 0.99f);
    viz_vmeter(223, 4, 3, 51, &m_out[1], W.out[1] >= 0.99f);
    if (eng_p[IN_MODE]) {
        viz_vmeter(228, 4, 3, 51, &m_in, 0);
        cv_rect(227, 4, 1, 51, D_FAINT);
    }
}

typedef struct { int osc; float sh, pw, off; } wctx_t;
static float wave_at(void *c, float t)
{
    const wctx_t *w = (const wctx_t *)c;
    return eng_wave(w->osc, w->sh, w->pw, t * 2.0f + w->off);
}
static void draw_wave(int osc)
{
    wctx_t w;
    const eng_wv_t *v = focus_voice();
#if !FLAV_PRISM
    int b = osc ? O2_SHAPE : O1_SHAPE;
    float lf = v ? v->lfo[0] * (float)eng_p[O_PWM] * 0.01f * 0.45f : 0.0f;
    w.sh = (float)eng_p[b] * 0.01f + dmod(osc ? D_O2_SHAPE : D_O1_SHAPE);
    w.pw = (float)eng_p[b + 1] * 0.01f + dmod(osc ? D_O2_PW : D_O1_PW) * 0.5f + lf;
#else
    int b = osc == 0 ? O1_SHAPE : osc == 1 ? O2_SHAPE : O3_SHAPE;
    w.sh = (float)eng_p[b] * 0.01f + dmod(D_O1_SHAPE + 3 * osc);
    w.pw = 0.0f;
    (void)v;
#endif
    w.osc = osc;
    w.off = scroll;
    cv_rect(8, 30, PIC_W, 1, D_FAINT);
    if (w.sh != (float)eng_p[b] * 0.01f || (FLAV_PRISM == 0 && w.pw != (float)eng_p[b + 1] * 0.01f)) {
        wctx_t g = w;                  /* modulated: the knob's own wave faint under the moving one */
        int32_t i;
        g.sh = (float)eng_p[b] * 0.01f;
#if !FLAV_PRISM
        g.pw = (float)eng_p[b + 1] * 0.01f;
#endif
        for (i = 0; i <= PIC_W; i += 3)
            cv_rect(8 + i, 30 - (int32_t)(wave_at(&g, (float)i / (float)PIC_W) * 23.0f), 1, 1, D_DIM);
    }
    viz_curve(8, 30, PIC_W, 23, 2, wave_at, &w, D_INK, 1);
}

static void env_shape(int e, viz_env_t *E)
{
    int b = E1_ATK + e * (E2_ATK - E1_ATK), brk = eng_p[b + 5], loop = eng_p[b + 7];
    int32_t a = 4 + eng_p[b] / 3, d = eng_p[b + 1] / 3, r = eng_p[b + 3] / 3, dl = eng_p[b + 4] / 4;
    int32_t sl = brk >= 0 ? eng_p[b + 6] / 4 : 0;
    int32_t s = 52 - eng_p[b + 2] * 46 / 100, k = brk >= 0 ? 52 - brk * 46 / 100 : s, x = 10;
    if (loop == 2) k = 52;
    E->ytop = 6; E->ybot = 52; E->n = 0;
#define PT(X, Y, ST) do { E->x[E->n] = (X); E->y[E->n] = (Y); E->st[E->n] = (ST); E->n++; } while (0)
    PT(x, 52, VIZ_E_NONE);
    x += dl; PT(x, 52, VIZ_E_DLY);
    x += a; PT(x, 6, VIZ_E_ATK);
    x += d; PT(x, k, VIZ_E_DEC);
    if (brk >= 0) { x += sl; PT(x, s, VIZ_E_SLP); }
    x += 30; PT(x, s, VIZ_E_SUS);
    x += r; PT(x, 52, VIZ_E_REL);
#undef PT
}
static void draw_env(int e)
{
    viz_env_t E;
    int b = E1_ATK + e * (E2_ATK - E1_ATK), loop = eng_p[b + 7], i;
    env_shape(e, &E);
    viz_env_line(&E, D_INK);
    if (loop) {                        /* the loop goes back to the attack */
        cv_line(E.x[1], 55, E.x[E.n - 2], 55, D_DIM);
        cv_text(E.x[1] + 2, 40, &FONT_XS, LOOP_NAME[loop % 3], D_DIM);
    }
    for (i = 0; i < NVOICE; i++) {     /* where each voice is on it: the newest ringed */
        const eng_wv_t *v = &W.v[i];
        int32_t x, y;
        if (!v->on || i == W.focus || !viz_env_where(&E, v->stage[e], v->env[e], &x, &y)) continue;
        viz_dot(x, y, 1, D_DIM);
    }
    if (W.focus >= 0) {
        const eng_wv_t *v = &W.v[W.focus];
        int32_t x, y;
        if (viz_env_where(&E, v->stage[e], v->env[e], &x, &y)) viz_mark(x, y, D_INK);
    }
}

/* ENV MORE: the three envelopes' curves, each with its level now */
static void draw_env_more(void)
{
    int e;
    const eng_wv_t *v = focus_voice();
    for (e = 0; e < 3; e++) {
        int32_t x0 = 10 + e * 70, i, px = 0, py = 0, lv;
        float c = (float)eng_p[E1_CURVE + e] * 0.01f, k = fm_exp2f(c * 2.5f);
        char t[8];
        text_cpy(t, "ENV ");
        int_text(e + 1, t + 4);
        cv_text(x0, 2, &FONT_XS, t, D_DIM);
        for (i = 0; i <= 40; i += 2) {             /* the attack's curve: bowed by CURVE */
            float f = fm_powf((float)i / 40.0f + 1e-4f, k);
            int32_t X = x0 + i, Y = 52 - (int32_t)(f * 36.0f);
            if (i) cv_line(px, py, X, Y, D_INK);
            px = X; py = Y;
        }
        lv = v ? (int32_t)(v->env[e] * 36.0f) : 0;   /* its level now: a bar beside it */
        cv_rect(x0 + 48, 16, 6, 36, D_FAINT);
        if (lv > 0) cv_rect(x0 + 48, 52 - lv, 6, lv, D_INK);
    }
}

typedef struct { int shape; uint32_t seed; } lctx_t;
static float lfo_at(void *c, float t)
{
    const lctx_t *l = (const lctx_t *)c;
    float p = t * 2.0f, ph = p - (float)(int)p;
    int cyc = (int)p;
    uint32_t h0 = l->seed + (uint32_t)cyc * 2654435761u, h1 = h0 + 2654435761u;
    float a = (float)(h0 >> 16 & 1023u) / 512.0f - 1.0f, b = (float)(h1 >> 16 & 1023u) / 512.0f - 1.0f;
    switch (l->shape) {
    case 0: return fm_sin_turns(ph);
    case 1: return 4.0f * fm_fabsf(ph - 0.5f) - 1.0f;
    case 2: return 2.0f * ph - 1.0f;
    case 3: return 1.0f - 2.0f * ph;
    case 4: return ph < 0.5f ? 1.0f : -1.0f;
    case 5: return a;
    case 6: return a + (b - a) * ph * ph * (3.0f - 2.0f * ph);
    default: return ph < 0.25f ? 1.0f : -1.0f;
    }
}
static void draw_lfo(int l)
{
    int b = L1_SHAPE + l * (L2_SHAPE - L1_SHAPE);
    const eng_wv_t *v = focus_voice();
    lctx_t c;
    float ph, val;
    int32_t x, y, k;
    c.shape = eng_p[b]; c.seed = 12345u;
    cv_rect(8, 30, PIC_W, 1, D_FAINT);
    viz_curve(8, 30, PIC_W, 22, 2, lfo_at, &c, D_INK, 0);
    /* where it is now: a voice's own LFO, else the free one; the value as it reaches the matrix */
    ph = v ? v->lph[l] : W.glph[l];
    ph -= (float)(int)ph;
    val = v ? v->lfo[l] : lfo_at(&c, ph * 0.5f);
    if (eng_p[b + 7] && v) val = val * 2.0f - 1.0f;            /* unipolar: shown on the same scale */
    for (k = 0; k < 2; k++) {
        x = 8 + (int32_t)((ph + (float)k) * 0.5f * (float)PIC_W);
        y = 30 - (int32_t)(viz_clampf(val, -1.0f, 1.0f) * 22.0f);
        if (k == 0) viz_mark(x, y, D_INK);
        else viz_dot(x, y, 1, D_DIM);
    }
}

/* the filters: the knob's curve faint, the curve as it runs (the newest voice's cutoff with its envelope, key and
 * modulation) over it */
static void draw_resp_live(int cls, float slope, int cut_id, int res_id, int which, int32_t x0, int32_t w)
{
    const eng_wv_t *v = focus_voice();
    float knob = (float)eng_p[cut_id] / 127.0f, q0 = (float)eng_p[res_id] * 0.01f;
    float cut = v ? v->cut[which] / 127.0f : knob, q = viz_clampf(q0 + dmod(which ? D_F2_RES : D_F1_RES), 0.0f, 1.0f);
    if (v && fm_fabsf(cut - knob) > 0.01f) viz_resp(cls, slope, knob, q0, x0, w, 24, 1);
    viz_resp(cls, slope, cut, q, x0, w, 24, 0);
}
#if !FLAV_PRISM
static void draw_filter(int which)
{
    if (which == 0) {
        static const uint8_t C[NFT] = {VIZ_F_FLAT, VIZ_F_LP, VIZ_F_HP, VIZ_F_BP, VIZ_F_NOTCH, VIZ_F_LP, VIZ_F_HP,
                                       VIZ_F_PEAK, VIZ_F_FLAT};
        draw_resp_live(C[eng_p[F1_TYPE] % NFT], 1.0f, F1_CUT, F1_RES, 0, 8, PIC_W);
    } else {
        draw_resp_live(VIZ_F_LP, (float)eng_p[F2_POLES] * 0.5f, F2_CUT, F2_RES, 1, 8, PIC_W);
        cv_text(TX, 38, &FONT_XS, eng_p[F2_ROUTE] ? "2-POLE + 4-POLE: PARALLEL" : "2-POLE > 4-POLE: SERIES", D_DIM);
    }
}
#else
static const uint8_t FCLS[NFT] = {VIZ_F_FLAT, VIZ_F_LP, VIZ_F_LP, VIZ_F_LP, VIZ_F_LP, VIZ_F_LP, VIZ_F_LP, VIZ_F_HP,
                                  VIZ_F_HP, VIZ_F_HP, VIZ_F_BP, VIZ_F_BP, VIZ_F_NOTCH, VIZ_F_PEAK, VIZ_F_LP, VIZ_F_COMB,
                                  VIZ_F_COMB, VIZ_F_VOWEL, VIZ_F_PHASER, VIZ_F_FLAT, VIZ_F_LP};
static const float FSLOPE[NFT] = {0, 0.5f, 1, 1.5f, 2, 2, 2, 0.5f, 1, 2, 1, 2, 1, 1, 1, 1, -1, 1, 1, 0, 1};
static void draw_filter(int which)
{
    int t = eng_p[which ? F2_TYPE : F1_TYPE] % NFT;
    draw_resp_live(FCLS[t], FSLOPE[t], which ? F2_CUT : F1_CUT, which ? F2_RES : F1_RES, which, 8, PIC_W);
    if (t == FT_LOFI) cv_text(90, 28, &FONT_XS, "STEPS", D_DIM);
}
static void draw_route(void)
{
    static const char *const R[3] = {"OSCS > F1 > F2 > OUT", "OSCS > F1 + F2 > OUT", "OSC 1+2 > F1   3+NOISE > F2"};
    int r = eng_p[F_ROUTE] % 3, t1 = eng_p[F1_TYPE] % NFT, t2 = eng_p[F2_TYPE] % NFT;
    const eng_wv_t *v = focus_voice();
    float bal = viz_clampf((float)eng_p[F_BAL] * 0.01f + dmod(D_BAL), 0.0f, 1.0f);
    float c1 = v ? v->cut[0] / 127.0f : (float)eng_p[F1_CUT] / 127.0f, c2 = v ? v->cut[1] / 127.0f : (float)eng_p[F2_CUT] / 127.0f;
    cv_text(TX, 2, &FONT_XS, R[r], D_INK);
    cv_text(TX, 14, &FONT_XS, "F1", D_DIM);
    cv_text(116, 14, &FONT_XS, "F2", D_DIM);
    {   /* each filter small, its ink by how much of it the balance lets through */
        uint16_t i1 = viz_pal.ink, i2 = viz_pal.ink;
        viz_pal.ink = bal > 0.8f && r == 0 ? D_DIM : D_INK;
        viz_resp(FCLS[t1], FSLOPE[t1], c1, (float)eng_p[F1_RES] * 0.01f, 10, 96, 36, 0);
        viz_pal.ink = bal < 0.2f ? D_DIM : D_INK;
        viz_resp(FCLS[t2], FSLOPE[t2], c2, (float)eng_p[F2_RES] * 0.01f, 112, 96, 36, 0);
        viz_pal.ink = i1; (void)i2;
    }
    cv_rect(10, 54, 198, 1, D_FAINT);  /* the balance: F1 at the left, F2 at the right */
    viz_dot(10 + (int32_t)(bal * 198.0f), 54, 1, D_INK);
}
#endif

/* the mixer: a fader a source, its level as the modulation leaves it, the knob's place a tick */
static void draw_mixer(void)
{
#if !FLAV_PRISM
    static const int16_t ID[5] = {MX_O1, MX_O2, MX_SUB, MX_NOISE, MX_RING};
    static const int8_t DS[5] = {D_O1_LEVEL, D_O2_LEVEL, D_SUB, D_NOISE, D_RING};
    static const char *const NM[5] = {"OSC 1", "OSC 2", "SUB", "NOISE", "RING"};
#else
    static const int16_t ID[5] = {O1_LEVEL, O2_LEVEL, O3_LEVEL, MX_NOISE, MX_RING};
    static const int8_t DS[5] = {D_O1_LEVEL, D_O2_LEVEL, D_O3_LEVEL, D_NOISE, D_RING};
    static const char *const NM[5] = {"OSC 1", "OSC 2", "OSC 3", "NOISE", "RING"};
#endif
    const eng_wv_t *v = focus_voice();
    float amp = v ? viz_clampf(v->env[0], 0.0f, 1.0f) : 0.0f;
    int i;
    for (i = 0; i < 5; i++) {
        int32_t x = 12 + i * 41, h = 38, k = (int32_t)((float)eng_p[ID[i]] * 0.01f * (float)h);
        float lv = viz_clampf((float)eng_p[ID[i]] * 0.01f + dmod(DS[i]), 0.0f, 1.0f);
        int32_t f = (int32_t)(lv * (float)h), g = (int32_t)(lv * amp * (float)h);
        cv_rect(x, 4, 18, h, D_FAINT);
        if (f > 0) cv_rect(x, 4 + h - f, 18, f, D_DIM);   /* its level */
        if (g > 0) cv_rect(x, 4 + h - g, 18, g, D_INK);   /* as loud as the newest note is now */
        cv_rect(x - 2, 4 + h - k, 22, 1, D_INK);          /* the knob */
        cv_text(x + 9 - text_w(&FONT_XS, NM[i]) / 2, 45, &FONT_XS, NM[i], D_DIM);
    }
}

/* USB IN: the input's level over the last few seconds, the gate's threshold a dotted line; on PITCH the note it
 * holds, on SAMPLE the recording itself with each voice's place in it */
static uint8_t smp_pk[106];
static uint32_t smp_pk_ver = 0xFFFFFFFFu, smp_pk_len;
static void draw_sample(void)
{
    char t[24], u[8];
    int i, k, n = 106;
    uint32_t len = W.smp_state == 2 ? W.smp_w : W.smp_len, cap = W.smp_cap;
    float secs = (float)len * (W.smp_q ? 4.0f : 2.0f) / 44100.0f;
    if (W.smp_ver != smp_pk_ver || len != smp_pk_len) {   /* a new recording (or more of one): its picture again */
        eng_sample_peaks(smp_pk, n, len);
        smp_pk_ver = W.smp_ver; smp_pk_len = len;
    }
    if (W.smp_state == 2) {                    /* recording: the buffer filling left to right */
        int32_t w = (int32_t)((uint64_t)len * (uint64_t)PIC_W / cap);
        cv_rect(8, 52, PIC_W, 2, D_FAINT);
        cv_rect(8, 52, w, 2, D_INK);
        for (k = 0; k < n; k++) {
            int32_t x = 8 + (int32_t)((uint64_t)len * (uint64_t)k / n * PIC_W / cap), h = smp_pk[k] * 18 / 255 + 1;
            cv_rect(x, 31 - h, 2, 2 * h, D_INK);
        }
        text_cpy(t, "RECORDING ");
    } else if (len < 2u) {
        cv_text(TX, 24, &FONT_XS, eng_p[IN_REC] ? "ARMED: PLAY OR SING TO START"
                                                : "HOLD SEL AND TURN K1: RECORD", D_DIM);
        return;
    } else {
        for (k = 0; k < n; k++) {
            int32_t x = 8 + k * PIC_W / n, h = smp_pk[k] * 18 / 255 + 1;
            cv_rect(x, 31 - h, 2, 2 * h, D_INK);
        }
        {   /* START, a dotted line; each sounding voice's place, a ringed dot riding the middle */
            int32_t sx = 8 + eng_p[IN_START] * PIC_W / 100, y;
            for (y = 12; y < 50; y += 3) cv_rect(sx, y, 1, 2, D_DIM);
        }
        for (i = 0; i < NVOICE; i++)
            if (W.v[i].on && W.v[i].spos < 1.0f)
                viz_mark(8 + (int32_t)(W.v[i].spos * (float)PIC_W), 31, D_INK);
        text_cpy(t, eng_p[IN_REC] ? "ARMED  " : "");
    }
    int_text((int)secs, u); text_cat(t, u); text_cat(t, ".");
    int_text((int)(secs * 10.0f) % 10, u); text_cat(t, u);
    text_cat(t, W.smp_q ? " S LO-FI" : " S CLEAN");
    cv_text(214 - text_w(&FONT_XS, t), 2, &FONT_XS, t, D_DIM);
}
static void draw_usb_in(void)
{
    int mode = eng_p[IN_MODE];
    cv_text(TX, 2, &FONT_XS, INMODE_NAME[mode % IN_NMODE], D_INK);
    if (mode == IN_SAMPLE) { draw_sample(); return; }
    viz_hist_draw(&h_in, 8, 54, 40, D_DIM);
    if (eng_p[IN_GATE] > 0) {
        float g = (-66.0f + (float)eng_p[IN_GATE] * 0.5f + 48.0f) / 48.0f;
        int32_t y = 54 - (int32_t)(viz_clampf(g, 0.0f, 1.0f) * 40.0f), x;
        for (x = 8; x < 8 + PIC_W; x += 4) cv_rect(x, y, 2, 1, D_INK);
        cv_text(170, y - 10 < 12 ? y + 2 : y - 10, &FONT_XS, "GATE", D_DIM);
    }
    if (!mode) cv_text(TX, 24, &FONT_XS, "OFF: TURN MODE TO USE THE COMPUTER'S AUDIO", D_DIM);
    else if (PAGES[ui.page].p[0] == IN_RAMT && mode != IN_RING && mode != IN_PITCH)
    {
        cv_text(TX, 24, &FONT_XS, "THESE PLAY WHEN USB IN IS", D_DIM);
        cv_text(TX, 35, &FONT_XS, "RING/FM, PITCH OR SAMPLE", D_DIM);
    }
    if (mode == IN_PITCH) {                    /* the note it hears, and how far off it is: a needle on a scale */
        char t[6];
        int32_t x0 = 150, w = 58;
        if (W.fol_ok) {
            float nt = W.fol_note + 12.0f * (float)eng_p[IN_POCT];
            int nn = (int)(nt + 0.5f);
            float off = nt - (float)nn;
            note_name(nn, t);
            cv_rect(x0 - 4, 12, w + 8, 36, D_BG);
            cv_text(x0 + w / 2 - text_w(&FONT_B, t) / 2, 14, &FONT_B, t, D_INK);
            cv_rect(x0, 40, w, 1, D_DIM);
            cv_rect(x0 + w / 2, 37, 1, 7, D_DIM);
            viz_dot(x0 + w / 2 + (int32_t)(off * (float)w), 40, 2, D_INK);
        } else {
            cv_text(214 - text_w(&FONT_XS, "ONE NOTE AT A TIME"), 2, &FONT_XS, "ONE NOTE AT A TIME", D_DIM);
        }
    }
}

/* the voices: a column each, as loud as its amp envelope, its note under it; the newest underlined */
static void draw_voices(void)
{
    int i;
    for (i = 0; i < NVOICE; i++) {
        const eng_wv_t *v = &W.v[i];
        int32_t x = 10 + i * 26, h = v->on ? (int32_t)(viz_clampf(v->env[0], 0.0f, 1.0f) * 36.0f) : 0;
        char t[6];
        cv_rect(x, 4, 18, 36, i < eng_p[V_VOICES] ? D_FAINT : D_BG);
        if (h > 0) cv_rect(x, 40 - h, 18, h, v->gate ? D_INK : D_DIM);
        if (v->on) {
            note_name(v->note, t);
            cv_text(x + 9 - text_w(&FONT_XS, t) / 2, 43, &FONT_XS, t, v->gate ? D_INK : D_DIM);
        }
        if (i == W.focus) cv_rect(x, 55, 18, 2, D_INK);
    }
}

/* unison: the stacked voices spread by their detune, as tall as they are loud, the width a line under them */
static void draw_unison(void)
{
    int n = eng_p[U_STACK], i;
    float det = (float)eng_p[U_DET] * 0.01f;
    int32_t cx = 8 + PIC_W / 2;
    cv_rect(cx, 4, 1, 44, D_FAINT);
    for (i = 0; i < n; i++) {          /* where the engine puts them: evenly, alternate ones on the other side */
        float f = n > 1 ? 2.0f * (float)i / (float)(n - 1) - 1.0f : 0.0f;
        int32_t x;
        if (i & 1) f = -f;
        x = cx + (int32_t)(f * det * 95.0f);
        cv_rect(x, 12, 1, 36, D_FAINT);
    }
    if (eng_p[V_MODE] == VM_UNISON)
        for (i = 0; i < NVOICE; i++) {
            const eng_wv_t *v = &W.v[i];
            int32_t x, h;
            if (!v->on) continue;
            x = cx + (int32_t)(viz_clampf(v->det * (1.0f / 0.5f), -1.0f, 1.0f) * 95.0f);
            h = (int32_t)(viz_clampf(v->env[0], 0.0f, 1.0f) * 36.0f);
            cv_rect(x - 1, 48 - h, 3, h, v->gate ? D_INK : D_DIM);
        }
    else cv_text(TX, 2, &FONT_XS, "VOICE MODE UNISON TO STACK", D_DIM);
    {
        int32_t w = (int32_t)((float)eng_p[U_WIDTH] * 0.01f * 95.0f);
        cv_rect(cx - w, 53, 2 * w + 1, 2, D_DIM);
    }
}

static void draw_matrix(void)
{
    int i;
    for (i = 0; i < 4; i++) {
        int s = (mslot / 4) * 4 + i, b = M1_SRC + 3 * s, y = 3 + i * 13;
        char t[8];
        uint16_t c = s == mslot ? D_INK : D_DIM;
        if (s == mslot) cv_rect(8, y - 1, PIC_W, 13, D_FAINT);   /* the slot the knobs are on */
        int_text(s + 1, t);
        cv_text(TX, y, &FONT_XS, t, c);
        cv_text(30, y, &FONT_XS, SRC_NAME[eng_p[b] % NSRC], c);
        cv_text(110, y, &FONT_XS, DST_NAME[eng_p[b + 1] % NDST], c);
        sint_text(eng_p[b + 2], t);
        cv_text(214 - text_w(&FONT_XS, t), y, &FONT_XS, t, c);
        if (eng_p[b] && eng_p[b + 1] && eng_p[b + 2]) {   /* what flows down it now: a dot riding the arrow */
            float f = viz_clampf(W.src[eng_p[b] % NSRC] * (float)eng_p[b + 2] * 0.01f, -1.0f, 1.0f);
            cv_rect(84, y + 4, 22, 1, s == mslot ? D_DIM : D_FAINT);
            cv_rect(95, y + 2, 1, 5, D_DIM);
            viz_dot(95 + (int32_t)(f * 10.0f), y + 4, 1, c);
        } else {
            cv_text(98, y, &FONT_XS, ">", D_DIM);
        }
    }
}


static void draw_seq(void)
{
    int i, pos = eng_seq_pos(), len = eng_p[SQ_LEN];
    for (i = 0; i < 16; i++) {
        int32_t x = 10 + (i % 8) * 26, y = 3 + (i / 8) * 27;
        int on = i < len, cur = on && i == pos, rec = ui.rec && i == ui.rec_pos;
        char t[6];
        if (!on) { cv_rect(x + 11, y + 11, 2, 2, D_FAINT); continue; }   /* past the end */
        cv_rect(x, y, 23, 24, cur ? D_INK : rec ? D_DIM : D_FAINT);
        if (eng_seq[i]) {
            note_name(eng_seq[i], t);
            cv_text(x + 12 - text_w(&FONT_XS, t) / 2, y + 4, &FONT_XS, t, cur || rec ? D_BG : D_INK);
        }
    }
}

/* the arp: the notes it has, the one sounding lit */
static void draw_arp(void)
{
    int i;
    cv_text(TX, 2, &FONT_XS, eng_p[AR_MODE] ? ARP_NAME[eng_p[AR_MODE] % 7] : "ARP OFF", D_INK);
    if (!W.narp) { cv_text(TX, 26, &FONT_XS, eng_p[AR_MODE] ? "HOLD SOME KEYS" : "ARP: TAP ARP TO START", D_DIM); return; }
    for (i = 0; i < W.narp && i < 16; i++) {
        int32_t x = 10 + (i % 8) * 26, y = 16 + (i / 8) * 20;
        int cur = W.arp[i] == W.arp_note;
        char t[6];
        cv_rect(x, y, 23, 17, cur ? D_INK : D_FAINT);
        note_name(W.arp[i], t);
        cv_text(x + 12 - text_w(&FONT_XS, t) / 2, y + 3, &FONT_XS, t, cur ? D_BG : D_INK);
    }
}

/* distortion: its curve and a sine through it */
typedef struct { int type; float drive, bias; } dctx_t;
static float dist_at(void *c, float x)
{
    const dctx_t *d = (const dctx_t *)c;
    float g = 1.0f + d->drive * 9.0f, y = x * g + d->bias;
    switch (d->type) {
    case 1: return fm_tanhf(y);
    case 2: return viz_clampf(y, -1.0f, 1.0f);
    case 3: return fm_sinf(y * 1.5708f);
    case 4: { float q = 2.0f + (1.0f - d->drive) * 14.0f; return (float)(int)(x * q + (x < 0 ? -0.5f : 0.5f)) / q; }
    case 5: return x;
    default: return x;
    }
}
typedef struct { dctx_t d; float off; } dsine_t;
static float dist_sine(void *c, float t)
{
    const dsine_t *s = (const dsine_t *)c;
    float x = fm_sin_turns(t * 2.0f + s->off);
    if (s->d.type == 5) {              /* RATE: the sine held in steps */
        float q = 4.0f + (1.0f - s->d.drive) * 28.0f, tt = (float)(int)((t * 2.0f + s->off) * q) / q;
        return fm_sin_turns(tt);
    }
    return dist_at((void *)&s->d, x);
}
static void draw_dist(void)
{
    dsine_t s;
    float lv = viz_clampf(m_out[0].v > m_out[1].v ? m_out[0].v : m_out[1].v, 0.0f, 1.0f);
    s.d.type = eng_p[DS_TYPE] % 6;
    s.d.drive = (float)eng_p[DS_DRIVE] * 0.01f;
    s.d.bias = (float)eng_p[DS_BIAS] * 0.005f;
    s.off = scroll;
    if (!s.d.type) { cv_text(TX, 24, &FONT_B, "OFF", D_DIM); return; }
    viz_transfer(dist_at, &s.d, lv, 10, 4, 48);
    viz_curve(66, 28, 146, 22, 2, dist_sine, &s, D_INK, 1);
}

/* the master: its EQ's tilt, the output's two meters across */
static void draw_master(void)
{
    int32_t i, px = 0, py = 0, w;
    float lo = (float)eng_p[MS_LOW] * 0.01f, hi = (float)eng_p[MS_HIGH] * 0.01f;
    cv_rect(8, 20, PIC_W, 1, D_FAINT);
    for (i = 0; i <= PIC_W; i += 2) {
        float x = (float)i / (float)PIC_W, s = 1.0f / (1.0f + fm_expf(-(x - 0.5f) * 10.0f));
        int32_t X = 8 + i, Y = 20 - (int32_t)((lo * (1.0f - s) + hi * s) * 12.0f);
        if (i) cv_line(px, py, X, Y, D_INK);
        px = X; py = Y;
    }
    cv_text(TX, 36, &FONT_XS, "L", D_DIM);
    cv_text(TX, 46, &FONT_XS, "R", D_DIM);
    for (i = 0; i < 2; i++) {
        w = (int32_t)(m_out[i].v * 186.0f);
        cv_rect(26, 37 + i * 10, 186, 6, D_FAINT);
        if (w > 0) cv_rect(26, 37 + i * 10, w, 6, D_INK);
        cv_rect(26 + (int32_t)(m_out[i].hold * 185.0f), 37 + i * 10, 1, 6, D_DIM);
    }
}

static void draw_big(void)
{
    char t[16];
    int id = ui.big_id;
    value_text(id, t);
    cv_text(TX, 2, &FONT_XS, PI[id].name, D_DIM);
    cv_text(TX, 15, &FONT_L, t, D_INK);
    meter(TX, 49, 196, id, 1, -1000.0f);
}

/* the turned control's name and value, small, over a picture that shows it */
static void draw_tag(void)
{
    char t[24];
    int32_t x;
    if (ui.big_id < 0) return;
    text_cpy(t, PI[ui.big_id].name);
    text_cat(t, " ");
    value_text(ui.big_id, text_end(t));
    x = TX - 4;
    inverse(x, 3, &FONT_XS, t);
}

/* the page's picture: 1 when it is one that moves (drawn again while anything sounds or runs) */
static int pic_kind(int pg)
{
    const page_t *P = &PAGES[pg];
    if (pg == PG_MATRIX || pg == PG_SEQ) return 1;
    if (P->sec == SEC_OSC || P->sec == SEC_ENV || P->sec == SEC_LFO || P->sec == SEC_FILT) return 1;
    if (P->sec == SEC_MIX || P->sec == SEC_ARP) return 1;
    if (P->sec == SEC_VOICE) return 1;
    if (P->sec == SEC_FX) return 1;
    return 0;
}

static void draw_picture(void)
{
    int pg = ui.page, sec = PAGES[pg].sec, n = pg - first_page(sec);
    const char *t = PAGES[pg].title;
    if (sec == SEC_OSC) draw_wave(n);
    else if (sec == SEC_ENV) { if (n < 3) draw_env(n); else draw_env_more(); }
    else if (sec == SEC_LFO) draw_lfo(n);
#if FLAV_PRISM
    else if (sec == SEC_FILT && n == 2) draw_route();
#endif
    else if (sec == SEC_FILT) draw_filter(n);
    else if (pg == PG_MATRIX) draw_matrix();
    else if (pg == PG_SEQ) draw_seq();
    else if (sec == SEC_ARP) draw_arp();
    else if (sec == SEC_MIX && t[0] == 'M') draw_mixer();
    else if (sec == SEC_MIX) draw_usb_in();       /* USB IN, and PRISM's VOCODER: the input is what it works on */
    else if (sec == SEC_VOICE && t[0] == 'V') draw_voices();
    else if (sec == SEC_VOICE) draw_unison();
    else if (t[0] == 'D' && t[1] == 'I') draw_dist();
    else if (t[0] == 'C') viz_ribbons(W.chph, (float)eng_p[CH_DEPTH] * 0.01f, eng_p[CH_MODE] == 1 ? 3 : 2, 8, PIC_W, 30, 20);
    else if (t[0] == 'D') viz_echoes(W.dl, 32, W.dl_sec / 0.743f, (float)eng_p[DL_FB] * 0.01f, 8, PIC_W - 2, 54, 40);
    else if (t[0] == 'R') viz_rings((float)eng_p[RV_SIZE] * 0.01f, W.rv * 4.0f, anim_n, 8 + PIC_W / 2, 29, 24);
    else draw_master();
}

/* -------------------------------------------------------------- the bands --- */
enum { DB_HEAD = 1, DB_PIC = 2, DB_ROW1 = 4, DB_ROW2 = 8, DB_ALL = 15 };

static __attribute__((noinline)) void band_head(void)
{
    char t[24], c[4];
    uint32_t now = plat_ms();
    int pg = ui.page, shift = ui.sel_t != 0, k;
    const page_t *P = &PAGES[pg];
    cv_begin(240, 60, P_BG);
    window(0);
    if (ui.saving) {
        int32_t x;
        slot_code(NFACT + ui.save_slot, c);
        x = cv_text(TX, 10, &FONT_B, "SAVE TO", D_DIM);
        x = inverse(x + 8, 10, &FONT_B, c);
        if (user_used(ui.save_slot))
            cv_text(x + 8, 13, &FONT_XS, "REPLACES", D_DIM);
        for (k = 0; k < 11; k++) {
            char ch[2] = {ui.save_name[k], 0};
            int32_t xx = TX + k * 19;
            cv_rect(xx, 54, 15, 2, k == ui.save_cur ? D_INK : D_FAINT);
            cv_text(xx + 2, 34, &FONT_B, ch, k == ui.save_cur ? D_INK : D_DIM);
        }
    } else {
        int32_t x;
        slot_code(cur_slot, c);
        x = inverse(TX - 4, 10, &FONT_B, c);
        x = cv_text(x + 6, 10, &FONT_B, cur_name, D_INK);
        if (edited) cv_text(x + 4, 10, &FONT_B, "*", D_DIM);
        if (set.octave) {
            text_cpy(t, "OCT ");
            sint_text(set.octave, t + 4);
            cv_text(226 - text_w(&FONT_XS, t), 13, &FONT_XS, t, D_DIM);
        }
        if (now < ui.msg_until) {
            x = cv_text(TX, 34, &FONT_B, ui.msg[0], D_DIM);
            cv_text(x + 8, 34, &FONT_B, ui.msg[1], D_INK);
        } else {
            int n = 0, i = 0, j;
            int32_t xr = 226;
            cv_text(TX, 34, &FONT_B, P->title, D_INK);
            for (j = 0; j < NPAGE; j++)
                if (PAGES[j].sec == P->sec) { if (j == pg) i = n; n++; }
            for (j = 0; n > 1 && j < n; j++)
                cv_rect(xr - (n - j) * 9 + 3, 40, 6, 6, j == i ? D_INK : D_FAINT);
            if (n > 1) xr -= n * 9 + 2;
            if (shift || ui.row2) {           /* which row the knobs turn, when it is not the first */
                const char *w = ui.row2 ? "LOWER ROW" : "SHIFT";
                int32_t tw = text_w(&FONT_XS, w) + 8;
                inverse(xr - tw, 36, &FONT_XS, w);
            }
        }
    }
    cv_blit(0, 0);
}

static __attribute__((noinline)) void band_pic(void)
{
    uint32_t now = plat_ms();
    int pg = ui.page, j, here = 0;
    cv_begin(240, 60, P_BG);
    window(1);
    if (ui.saving) {
        cv_text(TX, 6, &FONT_XS, "PRESET: SLOT   K1: LETTER   K2: CHANGE", D_DIM);
        cv_text(TX, 24, &FONT_XS, "SAVE: STORE   ANY OTHER BUTTON: LEAVE", D_DIM);
    } else {
        for (j = 0; j < 8; j++)
            if (page_param(pg, j) == ui.big_id) here = 1;
        if (now < ui.big_until && ui.big_id >= 0 && !here && pg != PG_MATRIX && pg != PG_SEQ) {
            draw_big();                /* a control from another page (SEL + PRESET, ALGO): its value big */
        } else if (pic_kind(pg)) {
            draw_picture();            /* the page's own: its picture moves as the knob turns, the value small on it */
            if (now < ui.big_until && here && pg != PG_MATRIX && pg != PG_SEQ) draw_tag();
        } else {
            if (!here) ui.big_id = page_param(pg, 0);
            if (ui.big_id >= 0) draw_big();
        }
        draw_meters();
    }
    cv_blit(0, 60);
}

static __attribute__((noinline)) void band_row(int k)
{
    char t[24];
    int pg = ui.page, row2 = knob_row2(), i;
    const page_t *P = &PAGES[pg];
    cv_begin(240, 60, P_BG);
    for (i = 0; i < 4; i++) {
        int id = page_param(pg, k * 4 + i), lit = k ? row2 : !row2;
#if PANEL_RULES
        if (i) cv_rect(i * 60, 3, 1, k ? 40 : 54, P_PRINT);   /* printed rules between the knobs */
#endif
        if (pg == PG_MATRIX && k == 0 && i == 0) {
            cv_text(4, 2, &FONT_XS, "SLOT", lit ? P_LBL : P_OFF);
            int_text(mslot + 1, t);
            cv_text(4, 20, &FONT_B, t, lit ? P_VAL : P_VAL2);
            continue;
        }
        strip_num = P->sec == SEC_OSC;
        cell(i * 60, id, lit);
        strip_num = 0;
    }
    if (k == 1) {                      /* the footer: load, voices, arp, sequencer, tempo; SEL held: the screen's own */
        int32_t x;
        text_cpy(t, "LOAD ");
        int_text(ui.shown_load, t + 5);
        text_cat(t, "%");
        x = cv_text(4, 45, &FONT_XS, t, ui.last_load > 80 ? P_ALERT : P_OFF);
        if (ui.sel_t) {                /* how long the screen takes: a frame's drawing, a turn to its picture */
            text_cpy(t, "DRAW ");
            int_text((int32_t)((lag.draw_max + 500u) / 1000u), t + 5);
            text_cat(t, "MS  TURN ");
            int_text((int32_t)((lag.lag_max + 500u) / 1000u + 5u), text_end(t));
            text_cat(t, "MS");
            cv_text(236 - text_w(&FONT_XS, t), 45, &FONT_XS, t, P_LBL);
        } else {
            text_cpy(t, "V");
            int_text(eng_voices(), t + 1);
            x = cv_text(x + 10, 45, &FONT_XS, t, P_OFF);
            if (eng_arp_on()) x = cv_text(x + 10, 45, &FONT_XS, "ARP", P_LED);
            if (eng_seq_playing()) x = cv_text(x + 10, 45, &FONT_XS, "SEQ", P_LED);
            if (ui.rec) x = cv_text(x + 10, 45, &FONT_XS, "REC", P_VAL);
            int_text((int32_t)(eng_bpm() + 0.5f), t);
            text_cat(t, eng_ext_clock() ? " BPM EXT" : " BPM");
            cv_text(236 - text_w(&FONT_XS, t), 45, &FONT_XS, t, P_OFF);
        }
    }
    cv_blit(0, 120 + k * 60);
}

/* what each band shows, boiled down: a band is drawn again when its sum changes (or the picture moves) */
static uint32_t mix32(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t sum_head(void)
{
    uint32_t h = 2166136261u, now = plat_ms();
    int k;
    h = mix32(h, (uint32_t)cur_slot); h = mix32(h, edited); h = mix32(h, (uint32_t)set.octave);
    h = mix32(h, (uint32_t)ui.page); h = mix32(h, ui.sel_t != 0); h = mix32(h, ui.row2);
    h = mix32(h, ui.saving); h = mix32(h, (uint32_t)ui.save_slot); h = mix32(h, (uint32_t)ui.save_cur);
    for (k = 0; k < 11; k++) h = mix32(h, (uint8_t)ui.save_name[k]);
    for (k = 0; cur_name[k]; k++) h = mix32(h, (uint8_t)cur_name[k]);
    h = mix32(h, now < ui.msg_until);
    if (now < ui.msg_until) { for (k = 0; ui.msg[0][k]; k++) h = mix32(h, (uint8_t)ui.msg[0][k]); for (k = 0; ui.msg[1][k]; k++) h = mix32(h, (uint8_t)ui.msg[1][k]); }
    return h;
}
static uint32_t sum_pic(void)
{
    uint32_t h = 2166136261u, now = plat_ms();
    int k, pg = ui.page;
    h = mix32(h, (uint32_t)pg); h = mix32(h, ui.saving); h = mix32(h, now < ui.big_until); h = mix32(h, (uint32_t)ui.big_id);
    if (ui.big_id >= 0) h = mix32(h, (uint32_t)eng_p[ui.big_id]);
    for (k = 0; k < 8; k++) { int id = page_param(pg, k); h = mix32(h, id >= 0 ? (uint32_t)eng_p[id] : 0xFFFFu); }
    if (pg == PG_MATRIX) for (k = 0; k < 12; k++) h = mix32(h, (uint32_t)eng_p[M1_SRC + 3 * ((mslot / 4) * 4) + k]);
    if (pg == PG_SEQ) { for (k = 0; k < 16; k++) h = mix32(h, eng_seq[k]); h = mix32(h, (uint32_t)eng_seq_pos()); h = mix32(h, ui.rec); h = mix32(h, (uint32_t)ui.rec_pos); }
    h = mix32(h, (uint32_t)mslot); h = mix32(h, (uint32_t)eng_p[IN_MODE]);
    return h;
}
static uint32_t sum_row(int k)
{
    uint32_t h = 2166136261u;
    int i, pg = ui.page;
    h = mix32(h, (uint32_t)pg); h = mix32(h, (uint32_t)knob_row2()); h = mix32(h, (uint32_t)mslot);
    for (i = 0; i < 4; i++) { int id = page_param(pg, k * 4 + i); h = mix32(h, id >= 0 ? (uint32_t)eng_p[id] : 0xFFFFu); }
    if (k == 1) {
        h = mix32(h, (uint32_t)ui.shown_load); h = mix32(h, (uint32_t)eng_voices()); h = mix32(h, eng_arp_on());
        h = mix32(h, eng_seq_playing()); h = mix32(h, ui.rec); h = mix32(h, (uint32_t)(eng_bpm() + 0.5f));
        h = mix32(h, eng_ext_clock()); h = mix32(h, ui.sel_t != 0);
        if (ui.sel_t) { h = mix32(h, lag.draw_max / 1000u); h = mix32(h, lag.lag_max / 1000u); }
    }
    return h;
}
/* a row with a knob the modulation moves: drawn again as it moves */
static int row_moving(int k)
{
    int i;
    for (i = 0; i < 4; i++) {
        int id = page_param(ui.page, k * 4 + i);
        if (id >= 0 && live_value(id) > -999.0f) return 1;
    }
    return 0;
}
/* the picture moves: something sounds, an effect rings on, a free LFO runs, the input comes in */
static int pic_moving(void)
{
    const char *t = PAGES[ui.page].title;
    int sec = PAGES[ui.page].sec, i;
    if (ui.saving) return 0;
    if (W.nv || m_out[0].v > 0.0f || m_out[1].v > 0.0f || m_out[0].hold > 0.0f || m_in.v > 0.0f) return 1;
    if (sec == SEC_LFO) return 1;
    if (sec == SEC_FX && t[0] == 'C' && eng_p[CH_MIX]) return 1;
    if (sec == SEC_FX && t[0] == 'R' && W.rv > 0.0005f) return 1;
    if (sec == SEC_FX && t[0] == 'D' && t[1] == 'E') for (i = 0; i < 32; i++) if (W.dl[i] > 0.004f) return 1;
    if (sec == SEC_MIX && eng_p[IN_MODE]) return 1;
    return 0;
}

static uint32_t drawn[4];

/* the look once a frame: the engine, the meters, the input's history; the oscillator picture drifts while notes play */
static __attribute__((noinline)) void viz_look(void)
{
    eng_watch(&W);
    viz_meter_feed(&m_out[0], W.out[0]);
    viz_meter_feed(&m_out[1], W.out[1]);
    viz_meter_feed(&m_in, W.in);
    viz_hist_push(&h_in, viz_db01(W.in));
    if (W.nv) { scroll += 0.004f; if (scroll >= 1.0f) scroll -= 1.0f; }
    anim_n++;
}

/* draw what needs it: the picture first (a turn shows there soonest), then the knobs, the header */
static __attribute__((noinline)) void draw(int mask)
{
    uint32_t t0 = plat_ticks24(), s;
    if (ui.redraw) mask = DB_ALL;
    s = sum_pic(); if (s != drawn[1]) mask |= DB_PIC;
    s = sum_row(0); if (s != drawn[2]) mask |= DB_ROW1;
    s = sum_row(1); if (s != drawn[3]) mask |= DB_ROW2;
    s = sum_head(); if (s != drawn[0]) mask |= DB_HEAD;
    if (!mask) return;
    if (mask & DB_PIC) { band_pic(); drawn[1] = sum_pic(); viz_lag_shown(&lag); }
    if (mask & DB_ROW1) { band_row(0); drawn[2] = sum_row(0); viz_lag_shown(&lag); }
    if (mask & DB_ROW2) { band_row(1); drawn[3] = sum_row(1); }
    if (mask & DB_HEAD) { band_head(); drawn[0] = sum_head(); }
    ui.redraw = 0;
    ui.last_draw = plat_ms();
    viz_lag_frame(&lag, t0);
}

#include "viz/intro.c"

void app_ui_init(void)
{
    int i;
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    for (i = 0; i < NSEC; i++) {
        int j;
        for (j = 0; PAGES[j].sec != i; j++)
            ;
        ui.sec_page[i] = j;
    }
    for (i = 0; i < NKEYS; i++)
        ui.held_note[i] = -1;
    for (i = 0; i < NPAGE; i++) {
        if (PAGES[i].sec == SEC_VOICE && PAGES[i].p[4] == MAC1) PG_MATRIX = i;
        if (PAGES[i].sec == SEC_SEQ) PG_SEQ = i;
    }
    ui.big_id = -1;
    ui.limit = NVOICE;
    ui.redraw = 1;
    viz_pal.bg = D_BG; viz_pal.ink = D_INK; viz_pal.dim = D_DIM; viz_pal.faint = D_FAINT;
#ifndef PLAT_HOST
    intro.on = 1;                              /* (the simulator's tests start on the first page: "intro" shows it) */
#endif
    intro.t0 = plat_ms();
}

/* the load guard: over 80 % for a while, one voice fewer; under 50 % for two seconds, one back */
static void load_guard(void)
{
    static uint32_t t;
    uint32_t now = plat_ms();
    int pct = (int)plat_cpu_pct();
    if (now - t < 100u) return;
    t = now;
    ui.last_load = pct;
    if (pct > 80) {
        if (++ui.load_hi_t >= 3 && ui.limit > 2) { ui.limit--; eng_limit(ui.limit); ui.load_hi_t = 0; }
        ui.load_lo_t = 0;
    } else if (pct < 50) {
        if (++ui.load_lo_t >= 20 && ui.limit < NVOICE) { ui.limit++; eng_limit(ui.limit); ui.load_lo_t = 0; }
        ui.load_hi_t = 0;
    } else {
        ui.load_hi_t = ui.load_lo_t = 0;
    }
}

/* nothing sounding, no key held, the sequencer stopped: a flash write here is not heard */
static int quiet_now(void)
{
    int k;
    if (eng_voices() || eng_seq_playing() || eng_arp_held())
        return 0;
    for (k = 0; k < NKEYS; k++)
        if (ui.held_note[k] >= 0)
            return 0;
    return 1;
}

/* ---- the SAMPLE take, kept in the flash's data area so it comes back after power-off (and over an install: the
 * package writes below 0x93000 only). A header sector, then the frames. It is written a sector at a time, only while
 * quiet_now() (an erase or a write stops the sound for a moment), a second after the take ends; the header goes last,
 * so a save cut short (power off, a new take) leaves the old header erased and nothing half-kept is loaded. */
#define SMPF_HDR 0x97000u
#define SMPF_DAT 0x98000u
#define SMPF_MAGIC 0x31504D53u                 /* "SMP1" */
typedef struct { uint32_t magic, len, crc; int32_t pk; uint8_t q, flav, rsv[2]; } smpf_t;
static struct { uint32_t saved, ver, t; int step; } sf = {0, 0, 0, -1};
static uint32_t smpf_crc(const uint8_t *p, uint32_t n)   /* FNV-1a */
{
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *p++) * 16777619u;
    return h;
}
static void smpf_load(void)
{
    const smpf_t *h = (const smpf_t *)plat_data(SMPF_HDR);
    uint32_t cap, len, ver;
    uint8_t q;
    int32_t pk;
    int busy;
    int16_t *b = eng_sample_buf(&cap, &len, &q, &pk, &ver, &busy);
    const uint8_t *d;
    sf.saved = sf.ver = ver; sf.t = 0; sf.step = -1;
    if (!h || h->magic != SMPF_MAGIC || h->flav != FLAV_PRISM || h->len < 2u || h->len > cap) return;
    d = plat_data(SMPF_DAT);
    if (!d || !plat_data(SMPF_DAT + h->len * 2u - 1u) || smpf_crc(d, h->len * 2u) != h->crc) return;
    memcpy(b, d, h->len * 2u);
    eng_sample_set(h->len, h->q, h->pk);
    eng_sample_buf(&cap, &len, &q, &pk, &ver, &busy);
    sf.saved = sf.ver = ver;
}
static void smpf_tick(uint32_t now)
{
    uint32_t cap, len, ver, ns, k;
    uint8_t q;
    int32_t pk;
    int busy;
    int16_t *b = eng_sample_buf(&cap, &len, &q, &pk, &ver, &busy);
    if (busy) { sf.step = -1; sf.ver = ver; sf.t = now; return; }   /* armed or recording: start over after */
    if (ver != sf.ver) { sf.ver = ver; sf.t = now; sf.step = -1; }
    if (ver == sf.saved || len < 2u || now - sf.t < 1000u || !quiet_now()) return;
    ns = (len * 2u + 4095u) / 4096u;
    if (sf.step < 0) { plat_data_erase(SMPF_HDR); sf.step = 0; return; }   /* the old take is no longer valid */
    k = (uint32_t)sf.step / 2u;
    if (k < ns) {
        if (!(sf.step & 1)) plat_data_erase(SMPF_DAT + k * 4096u);
        else {
            uint32_t n = len * 2u - k * 4096u;
            plat_data_write(SMPF_DAT + k * 4096u, (const uint8_t *)b + k * 4096u, n > 4096u ? 4096u : n);
        }
        sf.step++;
        return;
    }
    {
        smpf_t h;
        memset(&h, 0, sizeof h);
        h.magic = SMPF_MAGIC; h.len = len; h.pk = pk; h.q = q; h.flav = FLAV_PRISM;
        h.crc = smpf_crc((const uint8_t *)b, len * 2u);
        plat_data_write(SMPF_HDR, &h, sizeof h);
    }
    sf.saved = ver; sf.step = -1;
}

/* USB IN on PITCH: the input plays the synth. The followed pitch is played as a note (the nearest, OCTAVE up or
 * down) once it holds for two looks; a new note before the old one ends, so MONO and LEGATO glide. On SAMPLE: a
 * finished recording turns RECORD off. */
static int in_fol = -1;                 /* the note the voice in PITCH mode is playing, -1 none */
static void in_play(void)
{
    static int cand = -1, cand_n;
    int fol = in_fol;
    float nt, lv;
    int want = -1;
    if (eng_p[IN_MODE] == IN_PITCH && eng_follow(&nt, &lv)) {
        want = (int)(nt + 12.0f * (float)eng_p[IN_POCT] + 0.5f);
        if (want < 0) want = 0;
        if (want > 127) want = 127;
        if (fol >= 0 && want != fol) {         /* a little stickiness: a pitch on the edge stays on its note */
            float off = nt + 12.0f * (float)eng_p[IN_POCT] - (float)fol;
            if (off > -0.7f && off < 0.7f) want = fol;
        }
    } else lv = 0.0f;
    if (want == fol) { cand = -1; cand_n = 0; }
    else {
        if (want != cand) { cand = want; cand_n = 0; }
        if (++cand_n >= (want < 0 ? 3 : 2)) {   /* (an end needs a moment longer: a breath between syllables) */
            if (want >= 0) eng_key(want, 40 + (int)(viz_clampf(lv, 0.0f, 1.0f) * 87.0f));
            if (fol >= 0) eng_key(fol, 0);
            fol = want; cand = -1; cand_n = 0;
        }
    }
    in_fol = fol;
    if (eng_p[IN_REC] && eng_sample_done()) eng_p[IN_REC] = 0;
}

/* Rack's browser posts a one-based factory slot. The normal UI thread
 * consumes it, preserving the native load routine and its audio locking. */
static volatile unsigned rack_factory_request;

void app_frame(void)
{
    unsigned request = rack_factory_request;
    if (request != 0x5241434bu) {
        rack_factory_request = 0x5241434bu;
        if (request && request <= NFACT) load_slot((int)request - 1);
    }
    uint32_t now = plat_ms();
    static uint32_t save_t, look_t, full_t;
    static int want;
    input();
    load_guard();
    ann_tick(now);
    in_play();
    if (ui.msg_until && now >= ui.msg_until) ui.msg_until = 0;
    if (ui.big_until && now >= ui.big_until) ui.big_until = 0;
    if (intro.on) {                            /* the opening picture, then the first page in full */
        if (now - intro.t0 >= INTRO_MS) { intro.on = 0; ui.redraw = 1; }
        else {
            if (now - ui.last_draw >= INTRO_FRAME_MS) { intro_draw(now - intro.t0); ui.last_draw = now; }
            return;
        }
    }
    if (now - look_t >= 33u) {         /* a look at the engine 30 times a second; the picture drawn again if it moves */
        look_t = now;
        viz_look();
        if (pic_moving()) want |= DB_PIC;
        if ((anim_n & 1u) && row_moving(knob_row2())) want |= knob_row2() ? DB_ROW2 : DB_ROW1;   /* 15 a second */
    }
    if (now - full_t > 2000u) { full_t = now; ui.redraw = 1; }
    {
        static uint32_t load_t;
        if (now - load_t >= 500u) { load_t = now; ui.shown_load = (int)plat_cpu_pct(); }
    }
    if (now - ui.last_draw >= 33u) {   /* at most 30 frames a second: MIDI clock from a computer changes something
                                        * every few ms, and the loop has USB to serve. Only the bands that changed */
        draw(want);
        want = 0;
    }
    /* the player's settings save themselves a few seconds after they change, once nothing is sounding: writing
     * the flash stops the audio for a moment (0.3.1: the drop and the flicker a few seconds after a sound
     * change). Playing on puts it off; a sound saved with SAVE stores them at once. */
    if (set_dirty) {
        if (!save_t) save_t = now;
        else if (now - save_t > 4000u && quiet_now()) { settings_save(); save_t = 0; }
    } else {
        save_t = 0;
    }
    if (!set_dirty || save_t == 0) smpf_tick(now);   /* the SAMPLE take into the flash, never in the same frame as the settings */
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
    else if (!strcmp(what, "recording"))   /* RECORD still armed or taking */
        *got = eng_p[IN_REC];
    else if (!strcmp(what, "smplen")) {    /* the sample, in milliseconds */
        eng_watch_t w;
        eng_watch(&w);
        *got = (int)((uint64_t)w.smp_len * 1000u * (w.smp_q ? 4u : 2u) / 44100u);
    } else if (!strcmp(what, "smpkept")) { /* the take as it stands is the one kept in the flash */
        uint32_t c, l, v;
        uint8_t q;
        int32_t k;
        int bz;
        eng_sample_buf(&c, &l, &q, &k, &v, &bz);
        *got = sf.saved == v && l >= 2u;
    } else if (!strcmp(what, "smpstep"))  /* the save under way: -1 none, else erase/write steps done */
        *got = sf.step;
    else if (!strcmp(what, "follow"))
        *got = in_fol;
    else if (!strcmp(what, "edited"))
        *got = edited;
    else if (!strcmp(what, "unsaved"))     /* the settings wait to be stored */
        *got = set_dirty;
    else if (!strcmp(what, "drawus"))      /* the screen: the longest frame, the longest turn to its picture */
        *got = (int)lag.draw_max;
    else if (!strcmp(what, "lagus"))
        *got = (int)lag.lag_max;
    else if (!strcmp(what, "frames"))
        *got = (int)lag.frames;
    else if (!strcmp(what, "seqlen"))
        *got = eng_p[SQ_LEN];
    else if (!strcmp(what, "playing"))
        *got = eng_seq_playing();
    else if (!strcmp(what, "octave"))
        *got = set.octave;
    else if (!strcmp(what, "bpm"))
        *got = (int)(eng_bpm() + 0.5f);
    else if (!strcmp(what, "ext"))
        *got = eng_ext_clock();
    else if (!strncmp(what, "p", 1) && what[1] >= '0' && what[1] <= '9')   /* pN: parameter N's value */
        *got = eng_p[atoi(what + 1) % NPARAM];
    else
        return 0;
    return 1;
}
#endif
