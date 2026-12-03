/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * NEBULA and PRISM: analog-style poly synths for the FM-1. The sound's parameters, shared by the engine and the UI.
 * flavor.h says which synth this build is (FLAV_PRISM 0: NEBULA, 1: PRISM).
 * X(id, screen name, min, max, default, kind): one int16 each, in the order the patch stores them. */
#pragma once
#include <stdint.h>
#include "../flavor.h"

/* how a value is shown (the UI) */
enum {
    K_NUM, K_PCT, K_BIP, K_OCT, K_SEMI, K_CENT, K_ONOFF, K_SUBW, K_SUBOCT, K_NOISE, K_VMODE, K_PORTA, K_FTYPE,
    K_CUT, K_TIME, K_LSHAPE, K_LRATE, K_SYNC, K_LMODE, K_POL, K_SRC, K_DST, K_DIST, K_DTIME, K_ARP, K_DIV, K_BPM,
    K_SQKEYS, K_CLOCK, K_PAN, K_W200, K_SHAPE, K_PW, K_OSYNC, K_RESET, K_BREAK, K_LOOP, K_ROUTE, K_POLES, K_WAVE,
    K_CHMODE, K_TRK, K_INMODE, K_DB, K_LOWCUT, K_HICUT, K_BANDS, K_MS, K_SHIFT, K_REC, K_QUAL
};

#define ENV_PARAMS(X, P, n, a, d, s, r) \
    X(P##_ATK, n "ATTACK", 0, 127, a, K_TIME) \
    X(P##_DEC, n "DECAY", 0, 127, d, K_TIME) \
    X(P##_SUS, n "SUSTAIN", 0, 100, s, K_PCT) \
    X(P##_REL, n "RELEASE", 0, 127, r, K_TIME) \
    X(P##_DLY, n "DELAY", 0, 127, 0, K_TIME) \
    X(P##_BRK, n "BREAK", -1, 100, -1, K_BREAK) \
    X(P##_SLP, n "SLOPE", 0, 127, 60, K_TIME) \
    X(P##_LOOP, n "LOOP", 0, 2, 0, K_LOOP)

#define LFO_PARAMS(X, P, n) \
    X(P##_SHAPE, n "SHAPE", 0, 7, 0, K_LSHAPE) \
    X(P##_RATE, n "RATE", 0, 127, 70, K_LRATE) \
    X(P##_SYNC, n "SYNC", 0, 14, 0, K_SYNC) \
    X(P##_MODE, n "MODE", 0, 2, 1, K_LMODE) \
    X(P##_FADE, n "FADE IN", 0, 100, 0, K_PCT) \
    X(P##_PHASE, n "PHASE", 0, 100, 0, K_PCT) \
    X(P##_SMOOTH, n "SMOOTH", 0, 100, 0, K_PCT) \
    X(P##_POL, n "POLARITY", 0, 1, 0, K_POL)

#define NMOD 12
#define MOD_PARAMS(X, P) \
    X(P##_SRC, "SOURCE", 0, NSRC_MAX, 0, K_SRC) \
    X(P##_DST, "DEST", 0, NDST_MAX, 0, K_DST) \
    X(P##_AMT, "AMOUNT", -100, 100, 0, K_BIP)

#if !FLAV_PRISM
/* ---------------------------------------------------------------- NEBULA --- */
#define NSRC_MAX 17
#define NDST_MAX 27
#define OSC_PARAMS(X, P, n) \
    X(P##_SHAPE, n "SHAPE", 0, 100, 67, K_SHAPE) \
    X(P##_PW, n "PW", 0, 100, 50, K_PW) \
    X(P##_OCT, n "OCT", -3, 3, 0, K_OCT) \
    X(P##_SEMI, n "SEMI", -12, 12, 0, K_SEMI) \
    X(P##_FINE, n "FINE", -100, 100, 0, K_CENT)
#define SOUND_PARAMS(X) \
    OSC_PARAMS(X, O1, "1 ") \
    X(O1_SYNC, "SYNC", 0, 2, 0, K_OSYNC) \
    X(O1_FM, "FM", 0, 100, 0, K_PCT) \
    X(SUB_OCT, "SUB OCT", 1, 2, 1, K_SUBOCT) \
    OSC_PARAMS(X, O2, "2 ") \
    X(O2_TRK, "KEY TRK", 0, 1, 1, K_TRK) \
    X(O_RESET, "RESET", 0, 1, 0, K_RESET) \
    X(O_PWM, "LFO1>PW", 0, 100, 0, K_PCT) \
    X(MX_O1, "OSC 1", 0, 100, 80, K_PCT) \
    X(MX_O2, "OSC 2", 0, 100, 0, K_PCT) \
    X(MX_SUB, "SUB", 0, 100, 0, K_PCT) \
    X(MX_NOISE, "NOISE", 0, 100, 0, K_PCT) \
    X(MX_RING, "RING", 0, 100, 0, K_PCT) \
    X(NOISE_TYPE, "NOISE", 0, 3, 0, K_NOISE) \
    X(NOISE_TONE, "TONE", 0, 100, 70, K_PCT) \
    X(SUB_WAVE, "SUB WAVE", 0, 3, 3, K_SUBW) \
    X(F1_TYPE, "TYPE", 0, 8, 1, K_FTYPE) \
    X(F1_CUT, "CUTOFF", 0, 127, 127, K_CUT) \
    X(F1_RES, "RESO", 0, 100, 0, K_PCT) \
    X(F1_DRIVE, "DRIVE", 0, 100, 0, K_PCT) \
    X(F1_KEY, "KEYTRACK", 0, 100, 0, K_PCT) \
    X(F1_ENV, "ENV2 AMT", -100, 100, 0, K_BIP) \
    X(F1_VEL, "VELO", 0, 100, 0, K_PCT) \
    X(F1_FM, "FM OSC2", 0, 100, 0, K_PCT) \
    X(F2_CUT, "CUTOFF", 0, 127, 100, K_CUT) \
    X(F2_RES, "RESO", 0, 100, 15, K_PCT) \
    X(F2_POLES, "POLES", 1, 4, 4, K_POLES) \
    X(F2_ROUTE, "ROUTE", 0, 1, 0, K_ROUTE) \
    X(F2_KEY, "KEYTRACK", 0, 100, 50, K_PCT) \
    X(F2_ENV, "ENV2 AMT", -100, 100, 30, K_BIP) \
    X(F2_VEL, "VELO", 0, 100, 0, K_PCT) \
    X(F_BAL, "BALANCE", 0, 100, 100, K_PCT)
enum { S_OFF, S_ENV1, S_ENV2, S_ENV3, S_LFO1, S_LFO2, S_LFO3, S_VEL, S_NOTE, S_MODW, S_PRESS, S_RAND, S_BEND,
       S_MAC1, S_MAC2, S_MAC3, S_MAC4, S_IN, NSRC };
enum { D_OFF, D_O1_PITCH, D_O1_SHAPE, D_O1_PW, D_O1_LEVEL, D_O2_PITCH, D_O2_SHAPE, D_O2_PW, D_O2_LEVEL, D_FM,
       D_SUB, D_NOISE, D_RING, D_F1_CUT, D_F1_RES, D_F2_CUT, D_F2_RES, D_CUT, D_BAL, D_DRIVE, D_AMP, D_PAN,
       D_L1RATE, D_L2RATE, D_L3RATE, D_PITCH, D_ENVSPD, NDST };
enum { FT_THRU, FT_LP, FT_HP, FT_BP, FT_NOTCH, FT_LPBP, FT_HPBP, FT_PEAK, FT_ALL, NFT };
#define NFT1 NFT
#define MAIN_CUT F2_CUT                    /* the ALGO knob, CC 74 and CC 71: the 4-pole */
#define MAIN_RES F2_RES
#else
/* ----------------------------------------------------------------- PRISM --- */
#define NSRC_MAX 17
#define NDST_MAX 27
#define OSC_PARAMS(X, P, n, lvl, w) \
    X(P##_WAVE, n "WAVE", 0, 3, w, K_WAVE) \
    X(P##_SHAPE, n "SHAPE", 0, 100, 0, K_PCT) \
    X(P##_OCT, n "OCT", -3, 3, 0, K_OCT) \
    X(P##_SEMI, n "SEMI", -12, 12, 0, K_SEMI) \
    X(P##_FINE, n "FINE", -100, 100, 0, K_CENT) \
    X(P##_LEVEL, n "LEVEL", 0, 100, lvl, K_PCT)
#define SOUND_PARAMS(X) \
    OSC_PARAMS(X, O1, "1 ", 80, 0) \
    X(O1_FM, "FM OSC3", 0, 100, 0, K_PCT) \
    X(O_RESET, "RESET", 0, 1, 0, K_RESET) \
    OSC_PARAMS(X, O2, "2 ", 0, 0) \
    X(O2_SYNC, "SYNC", 0, 1, 0, K_OSYNC) \
    X(O2_TRK, "KEY TRK", 0, 1, 1, K_TRK) \
    OSC_PARAMS(X, O3, "3 ", 0, 1) \
    X(O3_SYNC, "SYNC", 0, 1, 0, K_OSYNC) \
    X(O3_TRK, "KEY TRK", 0, 1, 1, K_TRK) \
    X(MX_NOISE, "NOISE", 0, 100, 0, K_PCT) \
    X(MX_RING, "RING 1x2", 0, 100, 0, K_PCT) \
    X(NOISE_TYPE, "NOISE", 0, 3, 0, K_NOISE) \
    X(NOISE_TONE, "TONE", 0, 100, 70, K_PCT) \
    X(F1_TYPE, "TYPE", 0, 20, 4, K_FTYPE) \
    X(F1_CUT, "CUTOFF", 0, 127, 100, K_CUT) \
    X(F1_RES, "RESO", 0, 100, 15, K_PCT) \
    X(F1_DRIVE, "DRIVE", 0, 100, 0, K_PCT) \
    X(F1_KEY, "KEYTRACK", 0, 100, 50, K_PCT) \
    X(F1_ENV, "ENV2 AMT", -100, 100, 30, K_BIP) \
    X(F1_VEL, "VELO", 0, 100, 0, K_PCT) \
    X(F1_PAN, "PAN", -100, 100, 0, K_PAN) \
    X(F2_TYPE, "TYPE", 0, 20, 0, K_FTYPE) \
    X(F2_CUT, "CUTOFF", 0, 127, 100, K_CUT) \
    X(F2_RES, "RESO", 0, 100, 15, K_PCT) \
    X(F2_DRIVE, "DRIVE", 0, 100, 0, K_PCT) \
    X(F2_KEY, "KEYTRACK", 0, 100, 50, K_PCT) \
    X(F2_ENV, "ENV2 AMT", -100, 100, 30, K_BIP) \
    X(F2_VEL, "VELO", 0, 100, 0, K_PCT) \
    X(F2_PAN, "PAN", -100, 100, 0, K_PAN) \
    X(F_ROUTE, "ROUTE", 0, 2, 0, K_ROUTE) \
    X(F_BAL, "BALANCE", 0, 100, 100, K_PCT) \
    X(F_LINK, "LINK", 0, 1, 0, K_ONOFF) \
    X(F_FM, "FM OSC3", 0, 100, 0, K_PCT)
enum { S_OFF, S_ENV1, S_ENV2, S_ENV3, S_LFO1, S_LFO2, S_LFO3, S_VEL, S_NOTE, S_MODW, S_PRESS, S_RAND, S_BEND,
       S_MAC1, S_MAC2, S_MAC3, S_MAC4, S_IN, NSRC };
enum { D_OFF, D_O1_PITCH, D_O1_SHAPE, D_O1_LEVEL, D_O2_PITCH, D_O2_SHAPE, D_O2_LEVEL, D_O3_PITCH, D_O3_SHAPE,
       D_O3_LEVEL, D_FM, D_NOISE, D_RING, D_F1_CUT, D_F1_RES, D_F2_CUT, D_F2_RES, D_CUT, D_BAL, D_DRIVE, D_AMP,
       D_PAN, D_L1RATE, D_L2RATE, D_L3RATE, D_PITCH, D_ENVSPD, NDST };
/* the filter types, both filters */
enum { FT_THRU, FT_LP6, FT_LP12, FT_LP18, FT_LP24, FT_LPSOFT, FT_DIODE, FT_HP6, FT_HP12, FT_HP24, FT_BP12, FT_BP24,
       FT_NOTCH, FT_PEAK, FT_LPBP, FT_COMBP, FT_COMBN, FT_VOWEL, FT_PHASER, FT_LOFI, FT_FOLD, NFT };
#define MAIN_CUT F1_CUT                    /* the ALGO knob, CC 74 and CC 71: filter 1 */
#define MAIN_RES F1_RES
#endif

/* what the USB input does: OFF; THRU straight to the output (as the FM-1 does with no app of its own); FX through
   the effects; FILTER into each playing voice's filters; VOCODER (PRISM) the voice that speaks through the synth;
   0.4: RING the voices' oscillators rung (and FM'd) by it; PITCH it plays the synth, its pitch followed; SAMPLE a
   short recording of it played on the keys */
#if FLAV_PRISM
enum { IN_OFF, IN_THRU, IN_FX, IN_FILTER, IN_VOCODER, IN_RING, IN_PITCH, IN_SAMPLE, IN_NMODE };
#define VOC_PARAMS(X) \
    X(VC_MIX, "VOC MIX", 0, 100, 100, K_PCT) \
    X(VC_SHIFT, "SHIFT", -8, 8, 0, K_SHIFT) \
    X(VC_SIBIL, "SIBILANT", 0, 100, 40, K_PCT) \
    X(VC_RESP, "RESPONSE", 0, 100, 35, K_MS) \
    X(VC_BANDS, "BANDS", 0, 2, 2, K_BANDS) \
    X(VC_NOISE, "NOISE", 0, 100, 25, K_PCT) \
    X(VC_EMPH, "BRIGHT", 0, 100, 30, K_PCT) \
    X(VC_WIDTH, "WIDTH", 0, 100, 0, K_PCT)
#else
enum { IN_OFF, IN_THRU, IN_FX, IN_FILTER, IN_RING, IN_PITCH, IN_SAMPLE, IN_NMODE, IN_VOCODER = 99 };
#define VOC_PARAMS(X)
#endif

#define PARAMS(X) \
    SOUND_PARAMS(X) \
    ENV_PARAMS(X, E1, "", 2, 70, 100, 50) \
    ENV_PARAMS(X, E2, "", 2, 70, 0, 50) \
    ENV_PARAMS(X, E3, "", 2, 60, 0, 50) \
    X(E1_CURVE, "1 CURVE", -100, 100, 50, K_BIP) \
    X(E2_CURVE, "2 CURVE", -100, 100, 50, K_BIP) \
    X(E3_CURVE, "3 CURVE", -100, 100, 50, K_BIP) \
    X(E_KEYT, "KEY>TIME", 0, 100, 0, K_PCT) \
    X(E1_VEL, "1 VELO", 0, 100, 50, K_PCT) \
    X(E2_VEL, "2 VELO", 0, 100, 50, K_PCT) \
    X(E3_VEL, "3 VELO", 0, 100, 50, K_PCT) \
    X(E3_PITCH, "3>PITCH", -100, 100, 0, K_BIP) \
    LFO_PARAMS(X, L1, "") \
    LFO_PARAMS(X, L2, "") \
    LFO_PARAMS(X, L3, "") \
    MOD_PARAMS(X, M1) MOD_PARAMS(X, M2) MOD_PARAMS(X, M3) MOD_PARAMS(X, M4) \
    MOD_PARAMS(X, M5) MOD_PARAMS(X, M6) MOD_PARAMS(X, M7) MOD_PARAMS(X, M8) \
    MOD_PARAMS(X, M9) MOD_PARAMS(X, M10) MOD_PARAMS(X, M11) MOD_PARAMS(X, M12) \
    X(MAC1, "MACRO 1", 0, 100, 0, K_PCT) \
    X(MAC2, "MACRO 2", 0, 100, 0, K_PCT) \
    X(MAC3, "MACRO 3", 0, 100, 0, K_PCT) \
    X(MAC4, "MACRO 4", 0, 100, 0, K_PCT) \
    X(V_MODE, "MODE", 0, 3, 0, K_VMODE) \
    X(V_VOICES, "VOICES", 1, NVOICE, NVOICE, K_NUM) \
    X(V_GLIDE, "GLIDE", 0, 100, 0, K_PCT) \
    X(V_BEND, "BEND", 0, 24, 2, K_SEMI) \
    X(V_SPREAD, "SPREAD", 0, 100, 0, K_PCT) \
    X(V_DRIFT, "DRIFT", 0, 100, 15, K_PCT) \
    X(V_VOLUME, "VOLUME", 0, 100, 80, K_PCT) \
    X(V_PORTA, "GLIDE ON", 0, 1, 0, K_PORTA) \
    X(U_STACK, "STACK", 2, 8, 4, K_NUM) \
    X(U_DET, "UNI DET", 0, 100, 25, K_PCT) \
    X(U_WIDTH, "UNI WIDTH", 0, 100, 70, K_PCT) \
    X(V_SLOP, "SLOP", 0, 100, 10, K_PCT) \
    X(V_PUNCH, "PUNCH", 0, 100, 0, K_PCT) \
    X(V_SAT, "POST DRV", 0, 100, 0, K_PCT) \
    X(DS_TYPE, "TYPE", 0, 5, 0, K_DIST) \
    X(DS_DRIVE, "DRIVE", 0, 100, 30, K_PCT) \
    X(DS_MIX, "MIX", 0, 100, 100, K_PCT) \
    X(DS_TONE, "TONE", 0, 100, 100, K_PCT) \
    X(DS_BIAS, "BIAS", 0, 100, 0, K_PCT) \
    X(DS_OUT, "OUTPUT", 0, 100, 70, K_PCT) \
    X(CH_MIX, "MIX", 0, 100, 0, K_PCT) \
    X(CH_RATE, "RATE", 0, 100, 25, K_PCT) \
    X(CH_DEPTH, "DEPTH", 0, 100, 50, K_PCT) \
    X(CH_FB, "FEEDBACK", 0, 100, 0, K_PCT) \
    X(CH_TIME, "TIME", 0, 100, 40, K_PCT) \
    X(CH_SPREAD, "SPREAD", 0, 100, 100, K_PCT) \
    X(CH_LOW, "LOW CUT", 0, 100, 0, K_PCT) \
    X(CH_MODE, "MODE", 0, 2, 0, K_CHMODE) \
    X(DL_MIX, "MIX", 0, 100, 0, K_PCT) \
    X(DL_TIME, "TIME", 0, 100, 50, K_DTIME) \
    X(DL_FB, "FEEDBACK", 0, 100, 40, K_PCT) \
    X(DL_TONE, "TONE", 0, 100, 70, K_PCT) \
    X(DL_SYNC, "SYNC", 0, 14, 9, K_SYNC) \
    X(DL_PING, "PINGPONG", 0, 100, 60, K_PCT) \
    X(DL_LOW, "LOW CUT", 0, 100, 10, K_PCT) \
    X(DL_DUCK, "DUCK", 0, 100, 0, K_PCT) \
    X(RV_MIX, "MIX", 0, 100, 0, K_PCT) \
    X(RV_SIZE, "SIZE", 0, 100, 60, K_PCT) \
    X(RV_DAMP, "DAMP", 0, 100, 50, K_PCT) \
    X(RV_WIDTH, "WIDTH", 0, 100, 100, K_PCT) \
    X(RV_PRE, "PREDELAY", 0, 100, 10, K_PCT) \
    X(RV_LOW, "LOW CUT", 0, 100, 10, K_PCT) \
    X(MS_LOW, "LOW EQ", -100, 100, 0, K_BIP) \
    X(MS_HIGH, "HIGH EQ", -100, 100, 0, K_BIP) \
    X(MS_WIDTH, "WIDTH", 0, 200, 100, K_W200) \
    X(MS_COMP, "COMP", 0, 100, 0, K_PCT) \
    X(AR_MODE, "ARP", 0, 6, 0, K_ARP) \
    X(AR_RATE, "RATE", 1, 14, 12, K_DIV) \
    X(AR_OCT, "OCTAVES", 1, 4, 1, K_NUM) \
    X(AR_GATE, "GATE", 5, 100, 60, K_PCT) \
    X(AR_SWING, "SWING", 0, 75, 0, K_PCT) \
    X(AR_LATCH, "LATCH", 0, 1, 0, K_ONOFF) \
    X(AR_REP, "REPEAT", 1, 4, 1, K_NUM) \
    /* 0.2: the computer's audio coming in over USB (and PRISM's vocoder): last, so 0.1's sounds still load */ \
    X(IN_MODE, "USB IN", 0, IN_NMODE - 1, IN_THRU, K_INMODE) \
    X(IN_LEVEL, "IN LEVEL", 0, 100, 50, K_DB) \
    X(IN_LOW, "LOW CUT", 0, 100, 0, K_LOWCUT) \
    X(IN_HIGH, "HIGH CUT", 0, 100, 0, K_HICUT) \
    X(IN_GATE, "GATE", 0, 100, 0, K_PCT) \
    X(IN_FOLLOW, "FOLLOW", 0, 100, 50, K_PCT) \
    X(IN_MON, "MONITOR", 0, 100, 0, K_PCT) \
    X(IN_PAN, "IN PAN", -100, 100, 0, K_PAN) \
    VOC_PARAMS(X) \
    /* 0.4: what the input plays (RING, PITCH, SAMPLE): last again, so 0.3's sounds still load */ \
    X(IN_RAMT, "RING", 0, 100, 100, K_PCT) \
    X(IN_FMAMT, "IN FM", 0, 100, 0, K_PCT) \
    X(IN_POCT, "OCTAVE", -2, 2, 0, K_OCT) \
    X(IN_SNAP, "SNAP", 0, 1, 1, K_ONOFF) \
    X(IN_REC, "RECORD", 0, 1, 0, K_REC) \
    X(IN_QUAL, "QUALITY", 0, 1, 0, K_QUAL) \
    X(IN_LOOP, "LOOP", 0, 1, 0, K_ONOFF) \
    X(IN_START, "START", 0, 100, 0, K_PCT) \
    /* the rest are the player's settings, not the sound's (not in a patch) */ \
    X(SQ_BPM, "TEMPO", 40, 240, 120, K_BPM) \
    X(SQ_RATE, "RATE", 1, 14, 12, K_DIV) \
    X(SQ_GATE, "GATE", 5, 100, 50, K_PCT) \
    X(SQ_SWING, "SWING", 0, 75, 0, K_PCT) \
    X(SQ_LEN, "LENGTH", 1, 16, 16, K_NUM) \
    X(SQ_TRANS, "TRANSP", -24, 24, 0, K_SEMI) \
    X(SQ_KEYS, "KEYS", 0, 1, 0, K_SQKEYS) \
    X(SQ_CLOCK, "CLOCK", 0, 1, 0, K_CLOCK)

#define PX_ENUM(id, name, lo, hi, def, kind) id,
enum { PARAMS(PX_ENUM) NPARAM };
#define NPATCH SQ_BPM                       /* the sound's parameters: 0 .. NPATCH-1 */
#define NGLOBAL (NPARAM - NPATCH)

/* the voice modes (K_VMODE) */
enum { VM_POLY, VM_MONO, VM_LEGATO, VM_UNISON };
