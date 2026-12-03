/* SPDX-License-Identifier: GPL-3.0-only
 * WAVE EIGHT: a wavetable synth for the FM-1. The sound's parameters, shared by the engine and the UI.
 * X(id, screen name, min, max, default, kind): one int16 each, in the order the patch stores them. */
#pragma once
/* the USB input's modes (IN_MODE) */
enum { IN_OFF, IN_MIX, IN_FILTER, IN_VOICES, IN_CONTROL };   /* 0.4: CONTROL: taken, not heard (it only plays the synth) */
#include <stdint.h>

/* how a value is shown (the UI) */
enum {
    K_NUM, K_PCT, K_BIP, K_TABLE, K_WARP, K_OCT, K_SEMI, K_CENT, K_ONOFF, K_SUBW, K_SUBOCT, K_NOISE, K_VMODE,
    K_PORTA, K_FTYPE, K_CUT, K_TIME, K_LSHAPE, K_LRATE, K_SYNC, K_LMODE, K_POL, K_SRC, K_DST, K_DIST, K_DTIME,
    K_ARP, K_DIV, K_BPM, K_SQKEYS, K_CLOCK, K_PAN, K_MS, K_W200, K_INMODE, K_REC,
    K_FOLLOW, K_NOTE, K_GRAB, K_GLEN, K_GTRIG
};

#define OSC_PARAMS(X, P, n) \
    X(P##_TABLE, n "TABLE", 0, 17, 0, K_TABLE) \
    X(P##_POS, n "POS", 0, 100, 0, K_PCT) \
    X(P##_WARP, n "WARP", 0, 12, 0, K_WARP) \
    X(P##_WAMT, n "WARP AMT", 0, 100, 0, K_PCT) \
    X(P##_OCT, n "OCT", -3, 3, 0, K_OCT) \
    X(P##_SEMI, n "SEMI", -12, 12, 0, K_SEMI) \
    X(P##_FINE, n "FINE", -100, 100, 0, K_CENT) \
    X(P##_LEVEL, n "LEVEL", 0, 100, 75, K_PCT) \
    X(P##_UNI, n "UNISON", 1, 4, 1, K_NUM) \
    X(P##_DET, n "DETUNE", 0, 100, 25, K_PCT) \
    X(P##_BLEND, n "BLEND", 0, 100, 75, K_PCT) \
    X(P##_WIDTH, n "WIDTH", 0, 100, 70, K_PCT) \
    X(P##_PAN, n "PAN", -100, 100, 0, K_PAN) \
    X(P##_PHASE, n "PHASE", 0, 100, 0, K_PCT) \
    X(P##_RAND, n "RANDOM", 0, 100, 100, K_PCT) \
    X(P##_FILT, n "TO FILT", 0, 1, 1, K_ONOFF)

#define ENV_PARAMS(X, P, n, a, d, s, r) \
    X(P##_ATK, n "ATTACK", 0, 127, a, K_TIME) \
    X(P##_DEC, n "DECAY", 0, 127, d, K_TIME) \
    X(P##_SUS, n "SUSTAIN", 0, 100, s, K_PCT) \
    X(P##_REL, n "RELEASE", 0, 127, r, K_TIME) \
    X(P##_DLY, n "DELAY", 0, 127, 0, K_TIME) \
    X(P##_HOLD, n "HOLD", 0, 127, 0, K_TIME) \
    X(P##_CURVE, n "CURVE", -100, 100, 50, K_BIP) \
    X(P##_VEL, n "VELO", 0, 100, 50, K_PCT)

#define LFO_PARAMS(X, P, n) \
    X(P##_SHAPE, n "SHAPE", 0, 7, 0, K_LSHAPE) \
    X(P##_RATE, n "RATE", 0, 127, 70, K_LRATE) \
    X(P##_SYNC, n "SYNC", 0, 14, 0, K_SYNC) \
    X(P##_MODE, n "MODE", 0, 2, 1, K_LMODE) \
    X(P##_FADE, n "FADE IN", 0, 100, 0, K_PCT) \
    X(P##_PHASE, n "PHASE", 0, 100, 0, K_PCT) \
    X(P##_SMOOTH, n "SMOOTH", 0, 100, 0, K_PCT) \
    X(P##_POL, n "POLARITY", 0, 1, 0, K_POL)

#define MOD_PARAMS(X, P) \
    X(P##_SRC, "SOURCE", 0, 17, 0, K_SRC) \
    X(P##_DST, "DEST", 0, 22, 0, K_DST) \
    X(P##_AMT, "AMOUNT", -100, 100, 0, K_BIP)

#define PARAMS(X) \
    OSC_PARAMS(X, A, "A ") \
    OSC_PARAMS(X, B, "B ") \
    X(SUB_WAVE, "SUB WAVE", 0, 3, 0, K_SUBW) \
    X(SUB_OCT, "SUB OCT", 1, 2, 1, K_SUBOCT) \
    X(SUB_LEVEL, "SUB LVL", 0, 100, 0, K_PCT) \
    X(NOISE_LEVEL, "NOISE LVL", 0, 100, 0, K_PCT) \
    X(NOISE_TYPE, "NOISE", 0, 3, 0, K_NOISE) \
    X(NOISE_TONE, "TONE", 0, 100, 70, K_PCT) \
    X(SUB_FILT, "SUB FILT", 0, 1, 1, K_ONOFF) \
    X(NOISE_FILT, "NOIS FILT", 0, 1, 1, K_ONOFF) \
    X(V_MODE, "MODE", 0, 2, 0, K_VMODE) \
    X(V_VOICES, "VOICES", 1, 8, 8, K_NUM) \
    X(V_GLIDE, "GLIDE", 0, 100, 0, K_PCT) \
    X(V_BEND, "BEND", 0, 24, 2, K_SEMI) \
    X(V_SPREAD, "SPREAD", 0, 100, 0, K_PCT) \
    X(V_DRIFT, "DRIFT", 0, 100, 10, K_PCT) \
    X(V_VOLUME, "VOLUME", 0, 100, 80, K_PCT) \
    X(V_PORTA, "GLIDE ON", 0, 1, 0, K_PORTA) \
    X(F_TYPE, "TYPE", 0, 8, 2, K_FTYPE) \
    X(F_CUT, "CUTOFF", 0, 127, 110, K_CUT) \
    X(F_RES, "RESO", 0, 100, 10, K_PCT) \
    X(F_DRIVE, "DRIVE", 0, 100, 0, K_PCT) \
    X(F_KEY, "KEYTRACK", 0, 100, 50, K_PCT) \
    X(F_ENV, "ENV2 AMT", -100, 100, 0, K_BIP) \
    X(F_VEL, "VELO", 0, 100, 0, K_PCT) \
    X(F_MIX, "MIX", 0, 100, 100, K_PCT) \
    ENV_PARAMS(X, E1, "", 2, 70, 100, 50) \
    ENV_PARAMS(X, E2, "", 2, 70, 0, 50) \
    ENV_PARAMS(X, E3, "", 2, 60, 0, 50) \
    LFO_PARAMS(X, L1, "") \
    LFO_PARAMS(X, L2, "") \
    LFO_PARAMS(X, L3, "") \
    MOD_PARAMS(X, M1) MOD_PARAMS(X, M2) MOD_PARAMS(X, M3) MOD_PARAMS(X, M4) \
    MOD_PARAMS(X, M5) MOD_PARAMS(X, M6) MOD_PARAMS(X, M7) MOD_PARAMS(X, M8) \
    X(MAC1, "MACRO 1", 0, 100, 0, K_PCT) \
    X(MAC2, "MACRO 2", 0, 100, 0, K_PCT) \
    X(MAC3, "MACRO 3", 0, 100, 0, K_PCT) \
    X(MAC4, "MACRO 4", 0, 100, 0, K_PCT) \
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
    /* 0.4: what the computer's audio does to the sound (USB FOLLOW), and how it plays the grab (SAMPLER): last, so \
     * the sounds saved before still load (their new parameters at these defaults) */ \
    X(FL_PITCH, "FOLLOW", 0, 2, 0, K_FOLLOW) \
    X(FL_OCT, "OCTAVE", -2, 2, 0, K_OCT) \
    X(FL_CUT, "TO CUTOFF", -100, 100, 0, K_BIP) \
    X(FL_VOL, "TO VOLUME", -100, 100, 0, K_BIP) \
    X(FL_POS, "TO POS", -100, 100, 0, K_BIP) \
    X(FL_WARP, "TO WARP", -100, 100, 0, K_BIP) \
    X(FL_REL, "RELEASE", 0, 100, 50, K_PCT) \
    X(FL_DRIVE, "TO DRIVE", 0, 100, 0, K_PCT) \
    X(SM_ROOT, "ROOT", 36, 84, 60, K_NOTE) \
    X(SM_LOOP, "LOOP", 0, 1, 0, K_ONOFF) \
    X(SM_REV, "REVERSE", 0, 1, 0, K_ONOFF) \
    X(SM_END, "END", 1, 100, 100, K_PCT) \
    /* the rest are the player's settings, not the sound's (not in a patch) */ \
    X(SQ_BPM, "TEMPO", 40, 240, 120, K_BPM) \
    X(SQ_RATE, "RATE", 1, 14, 12, K_DIV) \
    X(SQ_GATE, "GATE", 5, 100, 50, K_PCT) \
    X(SQ_SWING, "SWING", 0, 75, 0, K_PCT) \
    X(SQ_LEN, "LENGTH", 1, 16, 16, K_NUM) \
    X(SQ_TRANS, "TRANSPOSE", -24, 24, 0, K_SEMI) \
    X(SQ_KEYS, "KEYS", 0, 1, 0, K_SQKEYS) \
    X(SQ_CLOCK, "CLOCK", 0, 1, 0, K_CLOCK) \
    /* USB audio from the computer (the player's settings too) */ \
    X(IN_MODE, "USB IN", 0, 4, 1, K_INMODE) \
    X(IN_LEVEL, "LEVEL", 0, 100, 80, K_PCT) \
    X(IN_DRY, "DRY", 0, 100, 0, K_PCT) \
    X(IN_WIDTH, "WIDTH", 0, 100, 100, K_PCT) \
    X(IN_GATE, "GATE", 0, 100, 0, K_PCT) \
    X(IN_LOW, "LOW CUT", 0, 100, 0, K_PCT) \
    X(IN_FENV, "TO CUTOFF", -100, 100, 0, K_BIP) \
    X(IN_REC, "REC LEVEL", 0, 1, 0, K_REC) \
    /* 0.4: the grab (SAMPLER): not saved, so the settings saved before still load */ \
    X(GR_GO, "GRAB", 0, 1, 0, K_GRAB) \
    X(GR_LEN, "LENGTH", 5, 100, 100, K_GLEN) \
    X(GR_TRIG, "START", 0, 1, 0, K_GTRIG)

#define PX_ENUM(id, name, lo, hi, def, kind) id,
enum { PARAMS(PX_ENUM) NPARAM };
#define NPATCH SQ_BPM                       /* the sound's parameters: 0 .. NPATCH-1 */
#define NGLOBAL (NPARAM - NPATCH)
#define NSAVED (IN_REC + 1 - NPATCH)        /* the player's settings kept in the store (the grab's are not) */

/* the modulation sources and destinations (K_SRC, K_DST) */
enum { S_OFF, S_ENV1, S_ENV2, S_ENV3, S_LFO1, S_LFO2, S_LFO3, S_VEL, S_NOTE, S_MODW, S_PRESS, S_RAND, S_BEND,
       S_MAC1, S_MAC2, S_MAC3, S_MAC4, S_INPUT, NSRC };
enum { D_OFF, D_A_PITCH, D_A_POS, D_A_WARP, D_A_LEVEL, D_A_DET, D_B_PITCH, D_B_POS, D_B_WARP, D_B_LEVEL, D_B_DET,
       D_SUB, D_NOISE, D_CUT, D_RES, D_DRIVE, D_AMP, D_PAN, D_L1RATE, D_L2RATE, D_L3RATE, D_PITCH, D_FMIX, NDST };
/* the oscillators' warps (K_WARP) */
enum { W_OFF, W_SYNC, W_BENDM, W_BENDP, W_PWM, W_MIRROR, W_FLIP, W_QUANT, W_FM, W_RING, W_FOLD, W_INFM, W_INRING, NWARP };
enum { FT_OFF, FT_LP12, FT_LP24, FT_HP12, FT_HP24, FT_BP12, FT_BP24, FT_NOTCH, FT_PEAK, NFT };
#define NTABLE 18
enum { T_GRAB = 16, T_SAMPLE = 17 };   /* 0.4: the grab as a wavetable; the grab itself, played across the keys */
