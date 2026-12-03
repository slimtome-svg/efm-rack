/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * PRISM's factory sounds: the defaults, then these changes (id, value pairs, ending -1).
 * F01-F17 as in 0.2; 0.3 adds F18-F65, grouped. Included by app.c. */
#define NFACT 82
#define NFACT_02 17                     /* how many 0.2 had: the user slots came after them */

static const int16_t F_SAW[] = {F1_CUT, 96, F1_RES, 20, F1_ENV, 30, E2_DEC, 60, E2_SUS, 20, RV_MIX, 15, V_VOLUME, 86,
                                -1};
static const int16_t F_TRIPLE[] = {O2_LEVEL, 70, O2_FINE, 9, O3_LEVEL, 60, O3_FINE, -11, O3_OCT, -1, F1_CUT, 92,
                                   E1_ATK, 20, E1_REL, 70, CH_MIX, 30, RV_MIX, 25, V_SPREAD, 60, V_VOLUME, 83, -1};
static const int16_t F_VOWEL[] = {F1_TYPE, FT_VOWEL, F1_CUT, 40, F1_RES, 60, F1_KEY, 0, F1_ENV, 0, M1_SRC, S_LFO1,
                                  M1_DST, D_F1_CUT, M1_AMT, 35, L1_SHAPE, 1, L1_RATE, 30, O2_LEVEL, 60, O2_FINE, 10,
                                  E1_ATK, 70, E1_REL, 85, CH_MIX, 35, CH_MODE, 1, RV_MIX, 40, RV_SIZE, 80, V_VOLUME, 74, -1};
static const int16_t F_COMB[] = {F1_TYPE, FT_COMBP, F1_CUT, 47, F1_KEY, 100, F1_RES, 88, F1_DRIVE, 25, F1_ENV, 0,
                                 O1_LEVEL, 20, O1_WAVE, 1, O1_SHAPE, 70, M1_SRC, S_ENV3, M1_DST, D_NOISE, M1_AMT, 100,
                                 E3_DEC, 35, E3_SUS, 0, E1_DEC, 70, E1_SUS, 0, E1_REL, 60, F2_TYPE, FT_LP12, F2_CUT, 105,
                                 F2_ENV, 0, RV_MIX, 20, V_VOLUME, 96, -1};
static const int16_t F_PHASE[] = {F1_TYPE, FT_PHASER, F1_CUT, 60, F1_RES, 60, F1_KEY, 0, F1_ENV, 0, M1_SRC, S_LFO1,
                                  M1_DST, D_F1_CUT, M1_AMT, 40, L1_RATE, 25, L1_SHAPE, 1, O2_LEVEL, 60, O2_FINE, 8,
                                  E1_ATK, 70, E1_REL, 85, F2_TYPE, FT_LP12, F2_CUT, 100, F2_ENV, 0, RV_MIX, 35,
                                  V_VOLUME, 76, -1};
static const int16_t F_SPLIT[] = {F_ROUTE, 2, F_BAL, 50, O2_LEVEL, 60, O2_WAVE, 1, O2_FINE, 5, F1_TYPE, FT_LP24,
                                  F1_CUT, 45, F1_RES, 35, F1_ENV, 55, E2_DEC, 50, E2_SUS, 10, O3_WAVE, 3, O3_OCT, -1,
                                  O3_LEVEL, 80, F2_TYPE, FT_LP12, F2_CUT, 60, F2_ENV, 0, V_MODE, 2, V_GLIDE, 6,
                                  E1_REL, 25, V_VOLUME, 84, -1};
static const int16_t F_DIODE[] = {F1_TYPE, FT_DIODE, V_MODE, 2, V_GLIDE, 18, F1_CUT, 30, F1_RES, 75, F1_ENV, 60,
                                  F1_KEY, 60, E2_DEC, 55, E2_SUS, 0, DS_TYPE, 1, DS_DRIVE, 30, DL_MIX, 20, DL_SYNC, 9,
                                  DL_FB, 35, V_VOLUME, 69, -1};
static const int16_t F_SCREAM[] = {O1_LEVEL, 0, O2_LEVEL, 85, O2_SYNC, 1, O2_OCT, 1, M1_SRC, S_ENV3, M1_DST, D_O2_PITCH,
                                   M1_AMT, 30, E3_DEC, 75, E3_SUS, 15, M2_SRC, S_MODW, M2_DST, D_O2_PITCH, M2_AMT, 25,
                                   V_MODE, 2, V_GLIDE, 12, F1_CUT, 105, DS_TYPE, 1, DS_DRIVE, 25, DL_MIX, 22,
                                   DL_SYNC, 10, V_VOLUME, 74, -1};
static const int16_t F_FMKEYS[] = {O1_WAVE, 3, O1_FM, 30, O3_WAVE, 3, O3_OCT, 1, O3_LEVEL, 0, M1_SRC, S_ENV2,
                                   M1_DST, D_FM,
                                   M1_AMT, 40, E1_DEC, 85, E1_SUS, 20, E1_REL, 70, F1_TYPE, FT_LP12, F1_CUT, 120,
                                   F1_ENV, 0, CH_MIX, 25, RV_MIX, 30, V_VOLUME, 90, -1};
static const int16_t F_LOFI[] = {F1_TYPE, FT_LOFI, F1_CUT, 70, F1_RES, 50, F1_KEY, 0, F1_ENV, 0, O1_WAVE, 2,
                                 O2_LEVEL, 50,
                                 O2_WAVE, 3, O2_OCT, 1, E1_DEC, 75, E1_SUS, 30, E1_REL, 60, F2_TYPE, FT_LP12, F2_CUT, 95,
                                 F2_ENV, 0, CH_MIX, 25, RV_MIX, 25, V_VOLUME, 93, -1};
static const int16_t F_FOLD[] = {F1_TYPE, FT_FOLD, F1_RES, 40, F1_CUT, 70, F1_ENV, 30, O1_WAVE, 3, O1_OCT, -1,
                                 M1_SRC, S_ENV2, M1_DST, D_F1_RES, M1_AMT, 45, E2_DEC, 55, E2_SUS, 10, V_MODE, 2,
                                 E1_REL, 25, V_VOLUME, 76, -1};
static const int16_t F_STEREO[] = {F_ROUTE, 1, F_BAL, 50, F1_PAN, -80, F2_PAN, 80, F2_TYPE, FT_BP12, F2_CUT, 80,
                                   F2_RES, 40,
                                   M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 30, M2_SRC, S_LFO2, M2_DST, D_F2_CUT,
                                   M2_AMT, 30, L1_RATE, 30, L2_RATE, 22, O2_LEVEL, 60, O2_FINE, 10, O3_LEVEL, 50,
                                   O3_FINE, -8, O3_OCT, 1, E1_ATK, 80, E1_REL, 90, RV_MIX, 40, RV_SIZE, 85,
                                   V_VOLUME, 78, -1};
static const int16_t F_HOLLOW[] = {O1_SHAPE, 60, O2_LEVEL, 50, O2_SHAPE, 40, O2_FINE, 6, M1_SRC, S_LFO1,
                                   M1_DST, D_O1_SHAPE,
                                   M1_AMT, 30, L1_RATE, 40, V_MODE, 2, V_GLIDE, 10, F1_CUT, 100, F1_RES, 25, DL_MIX, 25,
                                   DL_SYNC, 9, M2_SRC, S_LFO2, M2_DST, D_PITCH, M2_AMT, 1, L2_RATE, 85, L2_FADE, 40,
                                   V_VOLUME, 87, -1};
static const int16_t F_RBELL[] = {O1_WAVE, 3, O2_WAVE, 3, O2_OCT, 1, O2_SEMI, 7, O2_FINE, 3, O1_LEVEL, 30, MX_RING, 80,
                                  E1_ATK, 0, E1_DEC, 85, E1_SUS, 0, E1_REL, 85, F1_TYPE, FT_LP12, F1_CUT, 120, F1_ENV, 0,
                                  RV_MIX, 40, RV_SIZE, 85, DL_MIX, 15, V_VOLUME, 89, -1};
static const int16_t F_ARP[] = {F1_TYPE, FT_LP18, F1_CUT, 66, F1_RES, 45, F1_ENV, 55, E2_DEC, 50, E2_SUS, 0, E1_DEC, 66,
                                E1_SUS, 0, E1_REL, 45, O2_LEVEL, 40, O2_WAVE, 1, O2_OCT, 1, AR_MODE, 1, AR_RATE, 12,
                                AR_OCT, 2, AR_GATE, 75, DL_MIX, 30, DL_SYNC, 9, DL_FB, 45, RV_MIX, 20, V_VOLUME, 98, -1};
static const int16_t F_PBRASS[] = {O1_WAVE, 1, M1_SRC, S_LFO1, M1_DST, D_O1_SHAPE, M1_AMT, 40, L1_RATE, 40, L1_POL, 1,
                                   O2_WAVE, 1, O2_LEVEL, 60, O2_FINE, 8, M2_SRC, S_LFO1, M2_DST, D_O2_SHAPE, M2_AMT, -40,
                                   F1_CUT, 60, F1_ENV, 55, E2_ATK, 45, E2_DEC, 75, E2_SUS, 40, E1_ATK, 30, E1_REL, 60,
                                   CH_MIX, 30, CH_MODE, 1, RV_MIX, 20, V_VOLUME, 77, -1};
static const int16_t F_VOCODER[] = {IN_MODE, IN_VOCODER, IN_LOW, 20, IN_GATE, 20, O1_WAVE, 0, O2_WAVE, 1, O2_LEVEL, 55,
                                    O2_FINE, 9, O3_WAVE, 0, O3_LEVEL, 40, O3_OCT, -1, O3_FINE, -7, MX_NOISE, 8,
                                    F1_TYPE, FT_LP12, F1_CUT, 120, F1_RES, 0, F1_ENV, 0, F1_KEY, 0, E1_ATK, 4,
                                    E1_REL, 45, CH_MIX, 30, CH_MODE, 1, RV_MIX, 18, V_VOLUME, 85, -1};

/* BASS */
static const int16_t N18[] = {O1_OCT, -1, O3_WAVE, 3, O3_OCT, -1, O3_LEVEL, 60, F1_CUT, 40, F1_RES, 20, F1_ENV, 45,
                              F1_KEY, 40, E2_DEC, 72, E2_SUS, 20, E1_REL, 40, V_MODE, 2, V_GLIDE, 5, V_VOLUME, 88, -1};
static const int16_t N19[] = {O1_WAVE, 1, O1_SHAPE, 40, O1_OCT, -1, O2_WAVE, 1, O2_SHAPE, 20, O2_LEVEL, 50, O2_FINE, 6,
                              O2_OCT, -1, F1_TYPE, FT_LP18, F1_CUT, 45, F1_RES, 35, F1_ENV, 50, E2_DEC, 65, E2_SUS, 10,
                              E1_REL, 35, V_MODE, 1, V_VOLUME, 84, -1};
static const int16_t N20[] = {O1_OCT, -1, F1_TYPE, FT_LPSOFT, F1_CUT, 35, F1_RES, 65, F1_ENV, 55, F1_KEY, 60,
                              E2_DEC, 60, E2_SUS, 0, E2_VEL, 80, V_MODE, 2, V_GLIDE, 12, DS_TYPE, 1, DS_DRIVE, 20,
                              V_PUNCH, 30, V_VOLUME, 87, -1};
static const int16_t N21[] = {O1_OCT, -1, O2_WAVE, 1, O2_OCT, -1, O2_FINE, 10, O2_LEVEL, 60, F1_TYPE, FT_FOLD,
                              F1_CUT, 55, F1_RES, 35, F1_ENV, 25, L1_SYNC, 10, L1_SHAPE, 1, M1_SRC, S_LFO1,
                              M1_DST, D_F1_CUT, M1_AMT, 20, M2_SRC, S_MODW, M2_DST, D_F1_RES, M2_AMT, 40, E2_DEC, 65,
                              E2_SUS, 20, E1_REL, 30, V_MODE, 1, V_VOLUME, 81, -1};
static const int16_t N22[] = {O1_WAVE, 3, O1_OCT, -1, O1_FM, 40, O3_WAVE, 3, O3_OCT, 0, M1_SRC, S_ENV2, M1_DST, D_FM,
                              M1_AMT, 45, E2_DEC, 60, E2_SUS, 0, F1_TYPE, FT_LP12, F1_CUT, 90, F1_ENV, 0, E1_REL, 30,
                              V_MODE, 1, V_VOLUME, 86, -1};
static const int16_t N23[] = {O1_LEVEL, 0, O1_OCT, -1, O2_LEVEL, 80, O2_SYNC, 1, O2_OCT, -1, M1_SRC, S_ENV3,
                              M1_DST, D_O2_PITCH, M1_AMT, 20, E3_DEC, 65, E3_SUS, 0, F1_CUT, 55, F1_RES, 25, F1_ENV, 40,
                              E2_DEC, 65, E2_SUS, 10, E1_REL, 30, V_MODE, 1, V_VOLUME, 93, -1};
static const int16_t N24[] = {O1_OCT, -1, O2_OCT, -1, O2_FINE, 8, O2_LEVEL, 70, F1_CUT, 35, F1_RES, 55, F1_ENV, 0,
                              L1_SYNC, 10, L1_POL, 1, M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 40, M2_SRC, S_MODW,
                              M2_DST, D_L1RATE, M2_AMT, 50, DS_TYPE, 1, DS_DRIVE, 25, E1_REL, 30, V_MODE, 2,
                              V_VOLUME, 76, -1};
static const int16_t N25[] = {V_MODE, 3, U_STACK, 4, U_DET, 30, U_WIDTH, 50, O1_OCT, -1, O2_OCT, -1, O2_FINE, 15,
                              O2_LEVEL, 70, F1_CUT, 50, F1_RES, 20, F1_ENV, 15, L1_RATE, 40, L1_MODE, 0, M1_SRC, S_LFO1,
                              M1_DST, D_F1_CUT, M1_AMT, 10, E1_REL, 35, V_GLIDE, 4, V_VOLUME, 84, -1};
/* LEAD */
static const int16_t N26[] = {O1_WAVE, 1, O2_WAVE, 1, O2_LEVEL, 40, O2_OCT, 1, O2_FINE, 4, V_MODE, 2, V_GLIDE, 10,
                              L1_RATE, 95, L1_FADE, 50, M1_SRC, S_LFO1, M1_DST, D_PITCH, M1_AMT, 1, M2_SRC, S_MODW,
                              M2_DST, D_PITCH, M2_AMT, 1, F1_TYPE, FT_LP12, F1_CUT, 90, F1_RES, 20, F1_ENV, 20,
                              DL_MIX, 25, V_VOLUME, 78, -1};
static const int16_t N27[] = {O2_LEVEL, 75, O2_FINE, 10, O3_WAVE, 0, O3_LEVEL, 65, O3_FINE, -9, V_MODE, 2, V_GLIDE, 8,
                              F1_CUT, 85, F1_RES, 25, F1_ENV, 25, DS_TYPE, 1, DS_DRIVE, 20, CH_MIX, 20, DL_MIX, 20,
                              V_VOLUME, 78, -1};
static const int16_t N28[] = {O2_WAVE, 1, O2_OCT, 1, O2_LEVEL, 35, V_MODE, 2, V_GLIDE, 30, F1_TYPE, FT_LPBP, F1_CUT, 80,
                              F1_RES, 40, M1_SRC, S_MODW, M1_DST, D_F1_CUT, M1_AMT, 30, RV_MIX, 20, DL_MIX, 25,
                              V_VOLUME, 80, -1};
static const int16_t N29[] = {O1_WAVE, 3, O1_SHAPE, 20, O2_WAVE, 2, O2_OCT, 1, O2_LEVEL, 25, V_MODE, 2, V_GLIDE, 12,
                              L1_RATE, 92, L1_FADE, 60, M1_SRC, S_LFO1, M1_DST, D_PITCH, M1_AMT, 1, F1_TYPE, FT_LP12,
                              F1_CUT, 110, F1_ENV, 0, DL_MIX, 30, RV_MIX, 25, V_VOLUME, 81, -1};
static const int16_t N30[] = {O2_WAVE, 1, O2_FINE, 7, O2_LEVEL, 60, F1_TYPE, FT_BP12, F1_CUT, 75, F1_RES, 40,
                              F1_ENV, 30, DS_TYPE, 2, DS_DRIVE, 45, DS_TONE, 70, V_MODE, 2, DL_MIX, 20, DL_SYNC, 0,
                              DL_TIME, 60, V_VOLUME, 70, -1};
static const int16_t N31[] = {O1_WAVE, 2, MX_NOISE, 15, NOISE_TYPE, 1, F1_TYPE, FT_BP12, F1_CUT, 62, F1_KEY, 100,
                              F1_RES, 15, F1_ENV, 10, E1_ATK, 25, E1_REL, 60, L1_RATE, 90, L1_FADE, 60, M1_SRC, S_LFO1,
                              M1_DST, D_PITCH, M1_AMT, 1, M2_SRC, S_PRESS, M2_DST, D_NOISE, M2_AMT, 30, V_MODE, 2,
                              V_GLIDE, 8, RV_MIX, 25, V_VOLUME, 89, -1};
static const int16_t N32[] = {V_MODE, 3, U_STACK, 4, U_DET, 25, U_WIDTH, 80, O2_OCT, 1, O2_LEVEL, 30, F1_TYPE, FT_LP18,
                              F1_CUT, 90, F1_RES, 20, F1_ENV, 30, V_GLIDE, 6, DL_MIX, 25, RV_MIX, 20, V_VOLUME, 80, -1};
/* PAD */
static const int16_t N33[] = {O1_WAVE, 3, O1_SHAPE, 40, O2_WAVE, 2, O2_OCT, 1, O2_LEVEL, 50, O2_FINE, 5, O3_WAVE, 3,
                              O3_OCT, 2, O3_LEVEL, 25, F1_TYPE, FT_PEAK, F1_CUT, 95, F1_RES, 40, F1_ENV, 0, E1_ATK, 85,
                              E1_REL, 95, CH_MIX, 30, CH_MODE, 1, RV_MIX, 50, RV_SIZE, 85, V_VOLUME, 76, -1};
static const int16_t N34[] = {O2_LEVEL, 70, O2_FINE, 12, O3_WAVE, 0, O3_LEVEL, 60, O3_FINE, -10, F1_TYPE, FT_LP12,
                              F1_CUT, 85, F1_RES, 10, F1_ENV, 15, E1_ATK, 80, E1_REL, 90, E2_ATK, 80, E2_DEC, 95,
                              E2_SUS, 70, CH_MIX, 45, CH_MODE, 1, RV_MIX, 35, V_SPREAD, 60, V_VOLUME, 81, -1};
static const int16_t N35[] = {O2_WAVE, 1, O2_FINE, 8, O2_LEVEL, 60, O2_SHAPE, 30, F1_CUT, 45, F1_RES, 30, F1_ENV, 25,
                              F2_TYPE, FT_PHASER, F2_CUT, 60, F2_RES, 40, E2_ATK, 95, E2_DEC, 110, E2_SUS, 40,
                              E1_ATK, 90, E1_REL, 100, L1_RATE, 30, L1_MODE, 0, M1_SRC, S_LFO1, M1_DST, D_F1_CUT,
                              M1_AMT, 10, RV_MIX, 50, RV_SIZE, 90, CH_MIX, 30, V_VOLUME, 80, -1};
static const int16_t N36[] = {O1_LEVEL, 30, MX_NOISE, 60, NOISE_TONE, 60, F1_TYPE, FT_BP24, F1_CUT, 85, F1_RES, 50,
                              F1_ENV, 0, L1_RATE, 35, L1_MODE, 0, M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 20,
                              F2_TYPE, FT_HP12, F2_CUT, 50, F2_ENV, 0, E1_ATK, 95, E1_REL, 105, RV_MIX, 60, RV_SIZE, 95,
                              V_VOLUME, 97, -1};
static const int16_t N37[] = {F_ROUTE, 1, F_BAL, 50, F1_TYPE, FT_LP12, F1_CUT, 60, F1_RES, 40, F2_TYPE, FT_HP12,
                              F2_CUT, 75, F2_RES, 30, F1_PAN, -50, F2_PAN, 50, L1_RATE, 35, L1_MODE, 0, M1_SRC, S_LFO1,
                              M1_DST, D_BAL, M1_AMT, 50, O2_FINE, 10, O2_LEVEL, 70, E1_ATK, 80, E1_REL, 90, CH_MIX, 30,
                              RV_MIX, 40, V_VOLUME, 89, -1};
static const int16_t N38[] = {F1_TYPE, FT_NOTCH, F1_CUT, 70, F1_RES, 50, F1_ENV, 0, F1_KEY, 0, L1_SHAPE, 1, L1_RATE, 40,
                              L1_MODE, 0, M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 35, F2_TYPE, FT_LP12, F2_CUT, 95,
                              F2_ENV, 0, O2_FINE, 9, O2_LEVEL, 70, O3_FINE, -6, O3_LEVEL, 50, E1_ATK, 75, E1_REL, 90,
                              CH_MIX, 20, CH_MODE, 2, RV_MIX, 40, V_VOLUME, 75, -1};
static const int16_t N39[] = {O1_WAVE, 2, O2_OCT, 1, O2_LEVEL, 40, O2_FINE, 6, O3_WAVE, 3, O3_OCT, 2, O3_LEVEL, 20,
                              F1_TYPE, FT_HP24, F1_CUT, 40, F1_ENV, 0, F2_TYPE, FT_LP6, F2_CUT, 110, F2_ENV, 0,
                              E1_ATK, 95, E1_REL, 110, DL_MIX, 30, DL_SYNC, 7, DL_FB, 55, DL_PING, 80, RV_MIX, 65,
                              RV_SIZE, 100, V_VOLUME, 71, -1};
/* KEYS */
static const int16_t N40[] = {O1_WAVE, 3, O1_FM, 20, O3_WAVE, 3, M1_SRC, S_ENV2, M1_DST, D_FM, M1_AMT, 35, E2_DEC, 70,
                              E2_SUS, 0, E2_VEL, 80, E1_DEC, 95, E1_SUS, 20, E1_REL, 75, F1_TYPE, FT_LP12, F1_CUT, 120,
                              F1_ENV, 0, CH_MIX, 30, V_PUNCH, 20, V_VOLUME, 92, -1};
static const int16_t N41[] = {O1_WAVE, 3, O1_LEVEL, 70, O2_WAVE, 3, O2_OCT, 1, O2_LEVEL, 55, O3_WAVE, 3, O3_OCT, 1,
                              O3_SEMI, 7, O3_LEVEL, 40, E1_REL, 55, F1_TYPE, FT_LP12, F1_CUT, 120, F1_ENV, 0, F1_KEY, 0,
                              CH_MIX, 35, CH_RATE, 60, DS_TYPE, 1, DS_DRIVE, 15, V_DRIFT, 0, V_SLOP, 0, V_VOLUME, 77,
                              -1};
static const int16_t N42[] = {O1_WAVE, 1, O1_SHAPE, 70, O2_WAVE, 1, O2_SHAPE, 50, O2_OCT, 1, O2_LEVEL, 30,
                              F1_TYPE, FT_HP12, F1_CUT, 45, F1_RES, 10, F1_ENV, 0, F2_TYPE, FT_LP12, F2_CUT, 80,
                              F2_ENV, 40, E2_DEC, 60, E2_VEL, 70, E1_DEC, 72, E1_SUS, 0, E1_REL, 50, V_VOLUME, 96, -1};
static const int16_t N43[] = {O1_SHAPE, 30, O2_WAVE, 1, O2_OCT, 1, O2_LEVEL, 45, O2_SHAPE, 60, F_ROUTE, 2, F_BAL, 50,
                              F1_TYPE, FT_HP6, F1_CUT, 50, F1_ENV, 0, F2_TYPE, FT_LP18, F2_CUT, 95, F2_ENV, 25,
                              E2_DEC, 70, E1_DEC, 85, E1_SUS, 0, E1_REL, 70, RV_MIX, 25, V_VOLUME, 89, -1};
static const int16_t N44[] = {O1_WAVE, 3, O1_FM, 25, O3_WAVE, 3, O3_OCT, 2, M1_SRC, S_ENV2, M1_DST, D_FM, M1_AMT, 40,
                              E2_DEC, 55, E2_SUS, 0, E1_DEC, 80, E1_SUS, 0, E1_REL, 75, F1_TYPE, FT_LP12, F1_CUT, 115,
                              F1_ENV, 0, RV_MIX, 30, V_VOLUME, 91, -1};
static const int16_t N45[] = {F1_TYPE, FT_VOWEL, F1_CUT, 30, F1_RES, 50, F1_ENV, 60, F1_KEY, 0, E2_DEC, 78, E2_SUS, 30,
                              O2_WAVE, 1, O2_LEVEL, 50, O2_FINE, 6, E1_DEC, 85, E1_SUS, 50, E1_REL, 70, CH_MIX, 30,
                              RV_MIX, 30, V_VOLUME, 83, -1};
/* PLUCK */
static const int16_t N46[] = {O1_WAVE, 2, O1_SHAPE, 30, O2_LEVEL, 30, O2_FINE, 7, F1_TYPE, FT_LP12, F1_CUT, 50,
                              F1_RES, 10, F1_ENV, 55, E2_DEC, 70, E2_SUS, 0, E1_DEC, 80, E1_SUS, 0, E1_REL, 65,
                              RV_MIX, 30, DL_MIX, 20, V_VOLUME, 97, -1};
static const int16_t N47[] = {F1_TYPE, FT_COMBN, F1_CUT, 47, F1_KEY, 100, F1_RES, 85, F1_ENV, 0, F1_DRIVE, 45,
                              O1_WAVE, 3, O1_LEVEL, 80, MX_NOISE, 10, M1_SRC, S_ENV3, M1_DST, D_NOISE, M1_AMT, 100,
                              E3_DEC, 40, E3_SUS, 0, F2_TYPE, FT_LP12, F2_CUT, 100, F2_ENV, 0, E1_DEC, 78, E1_SUS, 0,
                              E1_REL, 62, RV_MIX, 25, V_VOLUME, 95, -1};
static const int16_t N48[] = {O2_FINE, 8, O2_LEVEL, 60, O2_OCT, 1, F1_CUT, 55, F1_RES, 30, F1_ENV, 65, E2_DEC, 66,
                              E2_SUS, 0, F2_TYPE, FT_HP12, F2_CUT, 35, F2_ENV, 0, E1_DEC, 78, E1_SUS, 0, E1_REL, 60,
                              DL_MIX, 30, DL_FB, 40, RV_MIX, 20, V_VOLUME, 95, -1};
static const int16_t N49[] = {O1_WAVE, 2, O2_WAVE, 3, O2_OCT, 1, O2_LEVEL, 35, F1_TYPE, FT_LP12, F1_CUT, 80, F1_ENV, 30,
                              E2_DEC, 75, E2_SUS, 0, E1_DEC, 90, E1_SUS, 0, E1_REL, 85, RV_MIX, 45, RV_SIZE, 80,
                              V_VOLUME, 84, -1};
static const int16_t N50[] = {O2_FINE, 10, O2_LEVEL, 70, O3_WAVE, 0, O3_OCT, 1, O3_LEVEL, 40, O3_FINE, -6,
                              F1_TYPE, FT_LP18, F1_CUT, 60, F1_RES, 25, F1_ENV, 55, E2_DEC, 68, E2_SUS, 0, E1_DEC, 76,
                              E1_SUS, 0, E1_REL, 55, CH_MIX, 20, RV_MIX, 30, V_VOLUME, 98, -1};
/* ARP */
static const int16_t N51[] = {AR_MODE, 3, AR_RATE, 12, AR_OCT, 2, AR_GATE, 60, O1_WAVE, 1, O1_SHAPE, 30,
                              F1_TYPE, FT_LP12, F1_CUT, 70, F1_RES, 35, F1_ENV, 40, E2_DEC, 55, E2_SUS, 0, E1_DEC, 65,
                              E1_SUS, 0, E1_REL, 45, DL_MIX, 30, DL_FB, 40, DL_PING, 80, RV_MIX, 20, V_VOLUME, 92, -1};
static const int16_t N52[] = {AR_MODE, 4, AR_RATE, 12, AR_OCT, 3, O2_WAVE, 1, O2_FINE, 6, O2_LEVEL, 50,
                              F1_TYPE, FT_BP12, F1_CUT, 75, F1_RES, 40, F1_ENV, 0, L1_SHAPE, 5, L1_SYNC, 12,
                              M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 30, E1_DEC, 68, E1_SUS, 0, E1_REL, 40,
                              DL_MIX, 30, DL_SYNC, 11, DL_FB, 40, RV_MIX, 25, V_VOLUME, 98, -1};
static const int16_t N53[] = {AR_MODE, 6, AR_RATE, 10, AR_GATE, 40, AR_SWING, 20, O2_WAVE, 1, O2_FINE, 8, O2_LEVEL, 60,
                              F1_CUT, 65, F1_RES, 30, F1_ENV, 40, E2_DEC, 55, E2_SUS, 0, E1_DEC, 66, E1_SUS, 0,
                              E1_REL, 50, CH_MIX, 25, DL_MIX, 25, RV_MIX, 30, V_VOLUME, 100, -1};
static const int16_t N54[] = {AR_MODE, 1, AR_RATE, 13, AR_OCT, 2, AR_GATE, 50, O1_WAVE, 2, O2_WAVE, 3, O2_OCT, 1,
                              O2_LEVEL, 40, F1_TYPE, FT_LP6, F1_CUT, 95, F1_ENV, 0, E1_DEC, 66, E1_SUS, 0, E1_REL, 50,
                              DL_MIX, 35, DL_SYNC, 11, DL_PING, 90, DL_FB, 45, RV_MIX, 25, V_VOLUME, 95, -1};
static const int16_t N55[] = {AR_MODE, 2, AR_RATE, 12, AR_OCT, 3, AR_GATE, 70, O1_WAVE, 1, O2_FINE, 5, O2_LEVEL, 50,
                              F1_TYPE, FT_LP18, F1_CUT, 60, F1_RES, 45, F1_ENV, 45, E2_DEC, 55, E2_SUS, 0,
                              M1_SRC, S_MODW, M1_DST, D_F1_CUT, M1_AMT, 40, E1_DEC, 64, E1_SUS, 0, E1_REL, 45,
                              DL_MIX, 25, RV_MIX, 20, V_VOLUME, 94, -1};
/* FX */
static const int16_t N56[] = {O1_WAVE, 3, O1_SHAPE, 50, V_MODE, 1, L1_SHAPE, 1, L1_RATE, 75, M1_SRC, S_LFO1,
                              M1_DST, D_PITCH, M1_AMT, 15, F1_TYPE, FT_LP12, F1_CUT, 100, F1_ENV, 0, DL_MIX, 30,
                              RV_MIX, 30, V_VOLUME, 86, -1};
static const int16_t N57[] = {O2_WAVE, 1, O2_LEVEL, 50, O2_FINE, 20, M1_SRC, S_ENV3, M1_DST, D_PITCH, M1_AMT, 60,
                              E3_DEC, 75, E3_SUS, 0, E1_DEC, 80, E1_SUS, 0, E1_REL, 60, F1_TYPE, FT_LP12, F1_CUT, 110,
                              F1_RES, 40, F1_ENV, 0, DL_MIX, 35, DL_FB, 50, DL_SYNC, 0, DL_TIME, 45, V_MODE, 1,
                              V_VOLUME, 88, -1};
static const int16_t N58[] = {O1_LEVEL, 0, MX_NOISE, 100, NOISE_TYPE, 1, F1_TYPE, FT_LP12, F1_CUT, 60, F1_RES, 20,
                              F1_ENV, 0, F1_KEY, 0, L1_RATE, 25, L1_MODE, 0, M1_SRC, S_LFO1, M1_DST, D_F1_CUT,
                              M1_AMT, 35, M2_SRC, S_LFO1, M2_DST, D_AMP, M2_AMT, 30, E1_ATK, 95, E1_REL, 110,
                              RV_MIX, 50, RV_SIZE, 90, V_VOLUME, 92, -1};
static const int16_t N59[] = {O1_WAVE, 1, O1_SHAPE, 30, O2_OCT, -1, O2_LEVEL, 50, F1_TYPE, FT_LOFI, F1_CUT, 60,
                              F1_RES, 60, F1_ENV, 0, F1_KEY, 0, F2_TYPE, FT_LP12, F2_CUT, 90, F2_RES, 30, F2_ENV, 30,
                              E1_DEC, 75, E1_SUS, 40, E1_REL, 50, DS_TYPE, 4, DS_DRIVE, 40, M1_SRC, S_MODW,
                              M1_DST, D_DRIVE, M1_AMT, 50, V_VOLUME, 85, -1};
static const int16_t N60[] = {MX_NOISE, 40, E1_ATK, 110, E1_REL, 80, E3_ATK, 115, E3_SUS, 100, M1_SRC, S_ENV3,
                              M1_DST, D_PITCH, M1_AMT, 25, M2_SRC, S_ENV3, M2_DST, D_F1_CUT, M2_AMT, 50,
                              F1_TYPE, FT_LP12, F1_CUT, 50, F1_RES, 40, F1_ENV, 0, RV_MIX, 50, DL_MIX, 30, DL_SYNC, 0,
                              DL_TIME, 80, V_VOLUME, 94, -1};
/* USB IN */
static const int16_t N61[] = {IN_MODE, IN_VOCODER, IN_LOW, 20, IN_GATE, 20, O2_FINE, 12, O2_LEVEL, 70, O3_WAVE, 0,
                              O3_FINE, -10, O3_OCT, -1, O3_LEVEL, 45, F1_TYPE, FT_LP12, F1_CUT, 115, F1_RES, 0,
                              F1_ENV, 0, F1_KEY, 0, E1_ATK, 25, E1_REL, 70, CH_MIX, 45, CH_MODE, 1, RV_MIX, 40,
                              RV_SIZE, 85, VC_WIDTH, 60, VC_SIBIL, 35, V_VOLUME, 89, -1};
static const int16_t N62[] = {IN_MODE, IN_VOCODER, IN_LOW, 20, IN_GATE, 20, VC_BANDS, 0, VC_SIBIL, 10, VC_NOISE, 0,
                              VC_RESP, 20, O1_WAVE, 1, O2_WAVE, 1, O2_OCT, -1, O2_LEVEL, 50, F1_TYPE, FT_LP12,
                              F1_CUT, 120, F1_ENV, 0, F1_KEY, 0, E1_REL, 30, V_MODE, 1, DS_TYPE, 5, DS_DRIVE, 30,
                              DL_MIX, 15, V_VOLUME, 84, -1};
static const int16_t N63[] = {IN_MODE, IN_VOCODER, IN_LOW, 20, IN_GATE, 20, VC_RESP, 60, VC_SHIFT, -2, VC_WIDTH, 80,
                              O2_FINE, 10, O2_LEVEL, 70, O3_FINE, -8, O3_LEVEL, 50, F1_TYPE, FT_LP12, F1_CUT, 110,
                              F1_ENV, 0, F1_KEY, 0, E1_ATK, 60, E1_REL, 90, CH_MIX, 50, CH_MODE, 1, RV_MIX, 50,
                              RV_SIZE, 90, V_VOLUME, 85, -1};
static const int16_t N64[] = {IN_MODE, IN_FILTER, IN_LOW, 20, IN_LEVEL, 62, O1_LEVEL, 0, F1_TYPE, FT_BP12, F1_CUT, 60,
                              F1_KEY, 100, F1_RES, 70, F1_ENV, 0, F2_TYPE, FT_LP12, F2_CUT, 110, F2_ENV, 0, E1_ATK, 5,
                              E1_REL, 70, RV_MIX, 30, V_VOLUME, 95, -1};
static const int16_t N65[] = {IN_MODE, IN_THRU, IN_FOLLOW, 60, M1_SRC, S_IN, M1_DST, D_AMP, M1_AMT, -90, O2_FINE, 10,
                              O2_LEVEL, 70, F1_TYPE, FT_LP12, F1_CUT, 80, F1_ENV, 0, E1_ATK, 70, E1_REL, 85, CH_MIX, 30,
                              RV_MIX, 30, V_VOLUME, 81, -1};

static const int16_t N66[] = {IN_MODE, IN_RING, IN_LEVEL, 64, IN_RAMT, 100, IN_FMAMT, 25, IN_LOW, 15, O1_WAVE, 1, O2_WAVE, 0, O2_LEVEL, 45, O2_OCT, 1,
                              O2_FINE, 7, F1_TYPE, FT_LP12, F1_CUT, 105, F1_RES, 20, F1_ENV, 0, E1_ATK, 3, E1_REL, 55,
                              CH_MIX, 30, RV_MIX, 25, V_VOLUME, 90, -1};
static const int16_t N67[] = {IN_MODE, IN_PITCH, IN_SNAP, 1, IN_LOW, 20, O1_WAVE, 1, O2_WAVE, 1, O2_LEVEL, 60, O2_FINE, 9, O3_WAVE, 2,
                              O3_OCT, -1, O3_LEVEL, 35, F1_TYPE, FT_LP24, F1_CUT, 90, F1_RES, 25, F1_ENV, 25, E1_ATK, 12,
                              E1_REL, 50, V_PORTA, 1, V_GLIDE, 12, CH_MIX, 25, RV_MIX, 25, V_VOLUME, 85, -1};
static const int16_t N68[] = {IN_MODE, IN_SAMPLE, IN_QUAL, 0, IN_LOOP, 0, IN_START, 0, O1_LEVEL, 0, O2_LEVEL, 0, O3_LEVEL, 0,
                              MX_NOISE, 0, F1_TYPE, FT_THRU, F2_TYPE, FT_THRU, E1_ATK, 0, E1_SUS, 100, E1_REL, 35, RV_MIX, 15,
                              V_VOLUME, 100, -1};
/* 0.5: DRUMS */
static const int16_t N69[] = {O1_WAVE, 3, O1_OCT, -2, E3_PITCH, 100, E3_ATK, 0, E3_DEC, 55, E3_SUS, 0, E1_ATK, 0, E1_DEC, 82, E1_SUS, 0, E1_REL, 60, F1_TYPE, FT_LP12, F1_CUT, 70, F1_ENV, 40, F1_KEY, 0, E2_DEC, 60, DS_TYPE, 1, DS_DRIVE, 25, V_PUNCH, 60, V_MODE, 1, V_DRIFT, 0, V_SLOP, 0, V_VOLUME, 78, -1};
static const int16_t N70[] = {O1_WAVE, 2, O1_LEVEL, 50, O1_OCT, -1, MX_NOISE, 80, NOISE_TONE, 80, E3_PITCH, 50, E3_ATK, 0, E3_DEC, 50, E3_SUS, 0, E1_ATK, 0, E1_DEC, 76, E1_SUS, 0, E1_REL, 70, F1_TYPE, FT_HP12, F1_CUT, 60, F1_ENV, 0, F1_KEY, 0, RV_MIX, 20, RV_SIZE, 30, V_PUNCH, 40, V_DRIFT, 0, V_VOLUME, 100, -1};
static const int16_t N71[] = {O1_LEVEL, 0, MX_NOISE, 100, NOISE_TYPE, 2, NOISE_TONE, 100, F1_TYPE, FT_HP24, F1_CUT, 115, F1_RES, 30, F1_ENV, 0, F1_KEY, 0, E1_ATK, 0, E1_DEC, 68, E1_SUS, 0, E1_REL, 66, M1_SRC, S_MODW, M1_DST, D_ENVSPD, M1_AMT, -60, MS_WIDTH, 140, V_VOLUME, 100, -1};
static const int16_t N72[] = {O1_WAVE, 3, O1_OCT, -1, M1_SRC, S_ENV3, M1_DST, D_PITCH, M1_AMT, 30, E3_ATK, 0, E3_DEC, 70, E3_SUS, 0, E1_ATK, 0, E1_DEC, 80, E1_SUS, 0, E1_REL, 70, F1_CUT, 90, F1_ENV, 0, DL_MIX, 20, DL_SYNC, 11, V_DRIFT, 0, V_VOLUME, 97, -1};
static const int16_t N73[] = {O1_WAVE, 3, O1_OCT, -2, E3_PITCH, 40, E3_ATK, 0, E3_DEC, 62, E3_SUS, 0, E1_ATK, 0, E1_DEC, 100, E1_SUS, 0, E1_REL, 90, DS_TYPE, 1, DS_DRIVE, 40, F1_CUT, 80, F1_ENV, 0, V_MODE, 2, V_GLIDE, 15, V_DRIFT, 0, V_VOLUME, 72, -1};
/* 0.5: LEAD */
static const int16_t N74[] = {V_MODE, 3, U_STACK, 8, U_DET, 45, U_WIDTH, 100, O2_LEVEL, 60, O2_FINE, 8, O2_OCT, 1, F1_CUT, 110, F1_ENV, 10, E1_REL, 60, CH_MIX, 30, RV_MIX, 35, DL_MIX, 20, V_VOLUME, 76, -1};
/* 0.5: BRASS */
static const int16_t N75[] = {O2_LEVEL, 70, O2_FINE, 10, F1_TYPE, FT_LP18, F1_CUT, 50, F1_RES, 10, F1_ENV, 55, E2_ATK, 60, E2_DEC, 85, E2_SUS, 40, E1_ATK, 40, E1_REL, 55, L1_RATE, 90, L1_FADE, 60, M1_SRC, S_LFO1, M1_DST, D_PITCH, M1_AMT, 1, M2_SRC, S_MODW, M2_DST, D_F1_CUT, M2_AMT, 40, CH_MIX, 20, RV_MIX, 25, V_VOLUME, 84, -1};
/* 0.5: STRINGS */
static const int16_t N76[] = {O2_LEVEL, 70, O2_FINE, -12, O3_WAVE, 0, O3_LEVEL, 50, O3_OCT, 1, O3_FINE, 9, F1_TYPE, FT_LP12, F1_CUT, 85, F1_ENV, 10, F1_RES, 5, E1_ATK, 75, E1_REL, 92, CH_MIX, 60, CH_MODE, 1, RV_MIX, 40, RV_SIZE, 80, V_VOLUME, 75, -1};
/* 0.5: BELLS */
static const int16_t N77[] = {O1_WAVE, 3, O1_FM, 55, O3_WAVE, 3, O3_OCT, 1, O3_SEMI, 6, O3_FINE, 14, M1_SRC, S_ENV2, M1_DST, D_FM, M1_AMT, 30, E2_DEC, 85, E2_SUS, 0, E1_ATK, 0, E1_DEC, 100, E1_SUS, 0, E1_REL, 95, F1_TYPE, FT_LP12, F1_CUT, 127, F1_ENV, 0, RV_MIX, 40, RV_SIZE, 85, DL_MIX, 20, V_VOLUME, 75, -1};
/* 0.5: PAD */
static const int16_t N78[] = {O2_LEVEL, 60, O2_FINE, 8, MX_NOISE, 8, F1_TYPE, FT_VOWEL, F1_CUT, 50, F1_RES, 60, F1_ENV, 0, F1_KEY, 20, L1_RATE, 40, L1_SHAPE, 6, M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 25, M2_SRC, S_MODW, M2_DST, D_F1_CUT, M2_AMT, 50, E1_ATK, 75, E1_REL, 85, CH_MIX, 40, CH_MODE, 1, RV_MIX, 45, RV_SIZE, 85, V_VOLUME, 76, -1};
/* 0.5: DRUMS */
static const int16_t N79[] = {O1_WAVE, 1, O1_SHAPE, 50, O2_WAVE, 1, O2_SHAPE, 50, O2_LEVEL, 80, O2_SEMI, 7, O2_FINE, 30, O2_OCT, 1, O1_OCT, 1, F1_TYPE, FT_BP12, F1_CUT, 95, F1_RES, 45, F1_ENV, 0, F1_KEY, 30, E1_ATK, 0, E1_DEC, 76, E1_SUS, 0, E1_REL, 68, V_DRIFT, 0, V_PUNCH, 30, V_VOLUME, 90, -1};
/* 0.5: TEXTURE */
static const int16_t N80[] = {O1_OCT, -1, O2_WAVE, 1, O2_LEVEL, 60, O2_FINE, 5, O3_WAVE, 2, O3_OCT, -2, O3_LEVEL, 50, F1_CUT, 50, F1_RES, 45, F1_ENV, 0, L1_RATE, 20, M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 30, L2_RATE, 12, L2_SHAPE, 6, M2_SRC, S_LFO2, M2_DST, D_O2_SHAPE, M2_AMT, 40, E1_ATK, 95, E1_REL, 105, RV_MIX, 50, RV_SIZE, 95, DL_MIX, 25, DL_FB, 60, V_VOLUME, 77, -1};
/* 0.5: PAD */
static const int16_t N81[] = {E1_LOOP, 1, E1_ATK, 0, E1_DEC, 66, E1_SUS, 0, E1_REL, 70, O2_LEVEL, 60, O2_FINE, 10, F1_CUT, 80, F1_ENV, 20, CH_MIX, 30, DL_MIX, 30, DL_SYNC, 10, RV_MIX, 30, V_VOLUME, 98, -1};
/* 0.5: DRUMS */
static const int16_t N82[] = {O1_LEVEL, 0, MX_NOISE, 100, NOISE_TONE, 85, F1_TYPE, FT_BP12, F1_CUT, 88, F1_RES, 30, F1_ENV, 0, F1_KEY, 0, E1_ATK, 0, E1_DEC, 74, E1_SUS, 0, E1_REL, 72, L1_SHAPE, 3, L1_RATE, 127, L1_MODE, 1, L1_POL, 1, M1_SRC, S_LFO1, M1_DST, D_AMP, M1_AMT, 90, RV_MIX, 25, RV_SIZE, 35, V_DRIFT, 0, V_SAT, 50, V_VOLUME, 100, -1};
static const fact_t FACT[NFACT] = {
    {"BRIGHT SAW", F_SAW}, {"TRIPLE SAW", F_TRIPLE}, {"VOWEL PAD", F_VOWEL}, {"COMB PLUCK", F_COMB},
    {"PHASE PAD", F_PHASE}, {"SPLIT BASS", F_SPLIT}, {"DIODE ACID", F_DIODE}, {"SYNC SCREAM", F_SCREAM},
    {"FM KEYS", F_FMKEYS}, {"LOFI KEYS", F_LOFI}, {"FOLD BASS", F_FOLD}, {"STEREO PAD", F_STEREO},
    {"HOLLOW LEAD", F_HOLLOW}, {"RING BELL", F_RBELL}, {"ARP SEQ", F_ARP}, {"PWM BRASS", F_PBRASS},
    {"VOCODER", F_VOCODER},
    {"ROUND BASS", N18}, {"PULSE BASS", N19}, {"RUBBER BASS", N20},
    {"GROWL BASS", N21}, {"FM BASS", N22}, {"SYNC BASS", N23},
    {"WOBBLE BASS", N24}, {"REESE BASS", N25}, {"SQUARE LEAD", N26},
    {"FAT LEAD", N27}, {"PORTA LEAD", N28}, {"SINE LEAD", N29},
    {"DIRTY LEAD", N30}, {"BREATH LEAD", N31}, {"UNISON LEAD", N32},
    {"GLASS PAD", N33}, {"SLOW STRING", N34}, {"DARK PAD", N35},
    {"AIR PAD", N36}, {"MOTION PAD", N37}, {"NOTCH PAD", N38},
    {"SHIMMER PAD", N39}, {"TINE KEYS", N40}, {"ORGAN", N41},
    {"CLAVI", N42}, {"HARPSI", N43}, {"MALLET", N44},
    {"VOX KEYS", N45}, {"SOFT PLUCK", N46}, {"PING PLUCK", N47},
    {"BRIGHT PLCK", N48}, {"HARP", N49}, {"CHORD STAB", N50},
    {"ARP BOUNCE", N51}, {"ARP RANDOM", N52}, {"ARP CHORDS", N53},
    {"ARP TRIPLET", N54}, {"ARP DOWN", N55}, {"SIREN", N56},
    {"LASER", N57}, {"OCEAN", N58}, {"BIT CRUSH", N59},
    {"RISER", N60}, {"VOC CHOIR", N61}, {"VOC ROBOT", N62},
    {"VOC STRINGS", N63}, {"INPUT TUNED", N64}, {"INPUT DUCK", N65},
    {"RING VOICE", N66}, {"SING SYNTH", N67}, {"SAMPLER", N68},
    {"KICK DRUM", N69}, {"SNARE DRUM", N70}, {"HI HAT", N71},
    {"SYNTH TOM", N72}, {"LONG BOOM", N73}, {"SUPERSAW", N74},
    {"BRASS SECT", N75}, {"STRING ENS", N76}, {"FM BELLS", N77},
    {"AAH CHOIR", N78}, {"COWBELL", N79}, {"DARK DRONE", N80},
    {"TRANCE GATE", N81}, {"HAND CLAP", N82}
};
