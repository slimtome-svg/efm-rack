/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * NEBULA's factory sounds: the defaults, then these changes (id, value pairs, ending -1).
 * F01-F16 as in 0.2; 0.3 adds F17-F64, grouped. Included by app.c. */
#define NFACT 81
#define NFACT_02 16                     /* how many 0.2 had: the user slots came after them */

static const int16_t F_BRASS[] = {MX_O2, 70, O2_FINE, 8, O1_FINE, -6, F2_CUT, 55, F2_RES, 20, F2_ENV, 55, E2_ATK, 45,
                                  E2_DEC, 75, E2_SUS, 45, E1_ATK, 30, E1_REL, 60, CH_MIX, 25, CH_MODE, 1, RV_MIX, 18,
                                  V_VOLUME, 85, -1};
static const int16_t F_PAD[] = {MX_O2, 70, O2_FINE, 10, O1_FINE, -10, E1_ATK, 85, E1_REL, 90, F2_CUT, 70, F2_RES, 10,
                                F2_ENV, 20, E2_ATK, 90, E2_DEC, 95, E2_SUS, 60, L1_RATE, 30, M1_SRC, S_LFO1,
                                M1_DST, D_F2_CUT, M1_AMT, 10, CH_MIX, 40, CH_MODE, 1, RV_MIX, 40, RV_SIZE, 80,
                                V_SPREAD, 50, V_VOLUME, 87, -1};
static const int16_t F_SYNC[] = {V_MODE, 2, V_GLIDE, 15, O1_SYNC, 1, O1_OCT, 1, MX_O2, 0, E3_ATK, 0, E3_DEC, 70,
                                 E3_SUS, 20,
                                 M1_SRC, S_ENV3, M1_DST, D_O1_PITCH, M1_AMT, 35, M2_SRC, S_MODW, M2_DST, D_O1_PITCH,
                                 M2_AMT, 25, F2_CUT, 105, F2_RES, 10, DL_MIX, 25, DL_SYNC, 9, DS_TYPE, 1, DS_DRIVE, 20,
                                 V_VOLUME, 78, -1};
static const int16_t F_UNI[] = {V_MODE, 3, U_STACK, 4, U_DET, 35, U_WIDTH, 60, O1_OCT, -1, MX_SUB, 50, F2_CUT, 45,
                                F2_RES, 30, F2_ENV, 50, E2_DEC, 50, E2_SUS, 15, E1_REL, 25, V_GLIDE, 6, V_VOLUME, 79, -1};
static const int16_t F_PWM[] = {O1_SHAPE, 100, O2_SHAPE, 100, O2_FINE, 12, MX_O2, 70, O_PWM, 70, L1_SHAPE, 1,
                                L1_RATE, 45,
                                E1_ATK, 75, E1_REL, 85, F2_CUT, 85, F2_RES, 0, F2_ENV, 10, CH_MIX, 35, CH_MODE, 1,
                                RV_MIX, 35, V_VOLUME, 78, -1};
static const int16_t F_BELL[] = {O1_SHAPE, 0, O1_FM, 15, O2_SHAPE, 0, O2_OCT, 1, O2_SEMI, 7, MX_O2, 0, E1_ATK, 0,
                                 E1_DEC, 88, E1_SUS, 0, E1_REL, 85, M1_SRC, S_ENV2, M1_DST, D_FM, M1_AMT, 40,
                                 F2_CUT, 127, F2_RES, 0, F2_ENV, 0, F2_KEY, 0, RV_MIX, 40, RV_SIZE, 85, DL_MIX, 15,
                                 V_VOLUME, 84, -1};
static const int16_t F_RING[] = {V_MODE, 1, MX_O1, 40, MX_RING, 70, O2_SEMI, 5, O2_FINE, 3, O2_SHAPE, 33, F2_CUT, 100,
                                 F2_RES, 25, L1_RATE, 85, L1_FADE, 40, M1_SRC, S_LFO1, M1_DST, D_PITCH, M1_AMT, 1,
                                 DL_MIX, 25, V_VOLUME, 97, -1};
static const int16_t F_TWO[] = {F2_ROUTE, 1, F_BAL, 50, F1_TYPE, FT_BP, F1_CUT, 70, F1_RES, 60, F2_CUT, 60, F2_RES, 30,
                                M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 35, L1_SHAPE, 6, L1_RATE, 35, MX_O2, 60,
                                O2_FINE, 9, E1_ATK, 40, E1_REL, 70, CH_MIX, 30, RV_MIX, 30, V_VOLUME, 96, -1};
static const int16_t F_LOOP[] = {E2_LOOP, 1, E2_ATK, 0, E2_DEC, 76, E2_SUS, 0, F2_CUT, 40, F2_ENV, 70, F2_RES, 45,
                                 E1_ATK, 20, E1_REL, 70, MX_O2, 50, O2_OCT, -1, DL_MIX, 30, DL_SYNC, 9, RV_MIX, 25,
                                 V_VOLUME, 85, -1};
static const int16_t F_ACID[] = {V_MODE, 2, V_GLIDE, 18, F2_CUT, 30, F2_RES, 80, F2_ENV, 60, F2_KEY, 60, E2_DEC, 55,
                                 E2_SUS, 0, F1_DRIVE, 20, DS_TYPE, 1, DS_DRIVE, 35, DL_MIX, 20, DL_SYNC, 9, DL_FB, 35,
                                 V_VOLUME, 88, -1};
static const int16_t F_KEYS[] = {O1_SHAPE, 33, MX_O2, 50, O2_SHAPE, 0, O2_OCT, 1, E1_ATK, 0, E1_DEC, 80, E1_SUS, 30,
                                 E1_REL, 65, F2_CUT, 80, F2_ENV, 25, CH_MIX, 30, RV_MIX, 30, V_PUNCH, 30, V_VOLUME, 95, -1};
static const int16_t F_SWEEP[] = {V_MODE, 3, U_STACK, 8, U_DET, 50, U_WIDTH, 100, E1_ATK, 95, E1_REL, 100, F2_CUT, 30,
                                  F2_ENV, 80, E2_ATK, 110, E2_DEC, 120, E2_SUS, 100, F2_RES, 25, RV_MIX, 50, RV_SIZE, 95,
                                  V_VOLUME, 73, -1};
static const int16_t F_WIND[] = {MX_O1, 0, MX_NOISE, 100, NOISE_TYPE, 1, F1_TYPE, FT_BP, F1_CUT, 70, F1_RES, 50,
                                 M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 40, L1_SHAPE, 6, L1_RATE, 30, F2_CUT, 110,
                                 E1_ATK, 80, E1_REL, 95, RV_MIX, 50, V_VOLUME, 100, -1};
static const int16_t F_SUB[] = {O1_SHAPE, 33, MX_SUB, 80, SUB_WAVE, 0, V_MODE, 2, V_GLIDE, 8, F2_CUT, 55, F2_KEY, 100,
                                F2_ENV, 15, E1_REL, 25, MS_LOW, 30, V_VOLUME, 85, -1};
static const int16_t F_ARP[] = {O1_SHAPE, 80, MX_O2, 40, O2_OCT, 1, E1_DEC, 72, E1_SUS, 10, E1_REL, 55, F2_CUT, 74,
                                F2_RES, 40, F2_ENV, 55, E2_DEC, 50, E2_SUS, 0, AR_MODE, 1, AR_RATE, 12, AR_OCT, 2,
                                AR_GATE, 75, DL_MIX, 30, DL_SYNC, 9, DL_FB, 45, RV_MIX, 20, V_VOLUME, 100, -1};
static const int16_t F_SOFT[] = {O1_SYNC, 2, O1_OCT, 1, MX_O2, 50, M1_SRC, S_MODW, M1_DST, D_O1_PITCH, M1_AMT, 30,
                                 M2_SRC, S_LFO2, M2_DST, D_O1_PITCH, M2_AMT, 8, L2_RATE, 20, E1_ATK, 50, E1_REL, 75,
                                 F2_CUT, 90, CH_MIX, 35, RV_MIX, 35, V_VOLUME, 86, -1};

/* BASS */
static const int16_t N17[] = {O1_OCT, -1, MX_O2, 70, O2_SHAPE, 100, O2_OCT, -1, O2_FINE, 6, F2_CUT, 40, F2_RES, 25,
                              F2_ENV, 50, E2_DEC, 60, E2_SUS, 10, E1_REL, 30, V_MODE, 1, V_VOLUME, 86, -1};
static const int16_t N18[] = {O1_SHAPE, 100, O1_PW, 40, O1_OCT, -1, MX_SUB, 60, SUB_WAVE, 3, F2_CUT, 50, F2_RES, 30,
                              F2_ENV, 40, E2_DEC, 55, E2_SUS, 0, V_MODE, 2, V_GLIDE, 6, E1_REL, 25, V_VOLUME, 85, -1};
static const int16_t N19[] = {O1_OCT, -1, MX_O1, 100, F2_CUT, 45, F2_RES, 40, F2_ENV, 60, E2_DEC, 50, E2_SUS, 0,
                              E1_DEC, 70, E1_SUS, 60, E1_REL, 25, V_MODE, 1, V_PUNCH, 40, DS_TYPE, 1, DS_DRIVE, 30,
                              V_VOLUME, 78, -1};
static const int16_t N20[] = {O1_OCT, -1, MX_O2, 60, O2_OCT, -1, O2_FINE, 9, F1_DRIVE, 60, F1_CUT, 100, F2_CUT, 45,
                              F2_RES, 35, F2_ENV, 45, E2_DEC, 60, E2_SUS, 15, DS_TYPE, 1, DS_DRIVE, 40, M1_SRC, S_MODW,
                              M1_DST, D_F2_CUT, M1_AMT, 40, E1_REL, 30, V_MODE, 1, V_VOLUME, 68, -1};
static const int16_t N21[] = {O1_SYNC, 1, O1_OCT, -1, O2_OCT, -1, MX_O2, 30, M1_SRC, S_ENV3, M1_DST, D_O1_PITCH,
                              M1_AMT, 25, E3_DEC, 60, E3_SUS, 0, F2_CUT, 60, F2_RES, 20, F2_ENV, 35, E2_DEC, 60,
                              E2_SUS, 10, E1_REL, 30, V_MODE, 1, V_VOLUME, 90, -1};
static const int16_t N22[] = {O1_SHAPE, 100, O2_SHAPE, 100, O1_OCT, -1, O2_OCT, -1, O2_FINE, 7, MX_O2, 70, O_PWM, 50,
                              L1_SHAPE, 1, L1_RATE, 50, F2_CUT, 50, F2_RES, 20, F2_ENV, 40, E2_DEC, 60, E2_SUS, 20,
                              E1_REL, 30, V_MODE, 2, V_VOLUME, 83, -1};
static const int16_t N23[] = {O1_SHAPE, 0, O1_OCT, -1, MX_SUB, 70, SUB_WAVE, 0, M1_SRC, S_ENV3, M1_DST, D_PITCH,
                              M1_AMT, 25, E3_DEC, 40, E3_SUS, 0, F2_CUT, 70, F2_ENV, 10, E1_DEC, 85, E1_SUS, 30,
                              E1_REL, 40, V_MODE, 1, V_PUNCH, 50, DS_TYPE, 1, DS_DRIVE, 25, V_VOLUME, 80, -1};
static const int16_t N24[] = {O1_SHAPE, 100, V_MODE, 2, V_GLIDE, 20, F2_POLES, 3, F2_CUT, 25, F2_RES, 85, F2_ENV, 70,
                              F2_KEY, 60, E2_DEC, 50, E2_SUS, 0, E2_VEL, 80, DS_TYPE, 2, DS_DRIVE, 30, DL_MIX, 20,
                              DL_SYNC, 0, DL_TIME, 55, DL_FB, 30, V_VOLUME, 88, -1};
/* LEAD */
static const int16_t N25[] = {MX_O2, 70, O2_FINE, 8, V_MODE, 2, V_GLIDE, 8, F2_CUT, 85, F2_RES, 25, F2_ENV, 25,
                              E2_DEC, 70, E2_SUS, 40, L1_RATE, 95, L1_FADE, 50, M1_SRC, S_LFO1, M1_DST, D_PITCH,
                              M1_AMT, 1, M2_SRC, S_MODW, M2_DST, D_PITCH, M2_AMT, 1, DL_MIX, 25, V_VOLUME, 87, -1};
static const int16_t N26[] = {O1_SHAPE, 100, O1_PW, 30, MX_O2, 50, O2_OCT, 1, O2_FINE, 4, V_MODE, 2, V_GLIDE, 15,
                              F2_CUT, 80, F2_RES, 30, F2_ENV, 30, E2_DEC, 80, E2_SUS, 50, CH_MIX, 20, DL_MIX, 25,
                              DL_SYNC, 0, DL_TIME, 62, RV_MIX, 15, V_VOLUME, 84, -1};
static const int16_t N27[] = {O1_SHAPE, 0, MX_NOISE, 10, NOISE_TYPE, 1, V_MODE, 2, V_GLIDE, 12, F2_CUT, 100, F2_ENV, 0,
                              E1_ATK, 25, E1_REL, 50, L1_RATE, 90, L1_FADE, 60, M1_SRC, S_LFO1, M1_DST, D_PITCH,
                              M1_AMT, 1, RV_MIX, 30, DL_MIX, 20, V_VOLUME, 83, -1};
static const int16_t N28[] = {O1_SYNC, 1, O1_OCT, 1, MX_O2, 20, L2_SHAPE, 1, L2_RATE, 40, M1_SRC, S_LFO2,
                              M1_DST, D_O1_PITCH, M1_AMT, 30, M2_SRC, S_MODW, M2_DST, D_O1_PITCH, M2_AMT, 30, V_MODE, 2,
                              V_GLIDE, 10, F2_CUT, 100, DS_TYPE, 1, DS_DRIVE, 30, DL_MIX, 25, V_VOLUME, 71, -1};
static const int16_t N29[] = {O1_SHAPE, 33, O1_FM, 30, O2_SHAPE, 0, O2_OCT, 1, M1_SRC, S_MODW, M1_DST, D_FM, M1_AMT, 40,
                              V_MODE, 2, V_GLIDE, 10, F2_CUT, 95, F2_ENV, 20, DL_MIX, 25, RV_MIX, 15, V_VOLUME, 88, -1};
static const int16_t N30[] = {V_MODE, 3, U_STACK, 4, U_DET, 30, U_WIDTH, 80, F2_CUT, 90, F2_RES, 20, F2_ENV, 25,
                              E2_DEC, 70, E2_SUS, 50, V_GLIDE, 8, DL_MIX, 20, RV_MIX, 15, V_VOLUME, 82, -1};
static const int16_t N31[] = {MX_O2, 70, O2_SHAPE, 100, O2_FINE, 12, F1_TYPE, FT_BP, F1_CUT, 80, F1_RES, 70,
                              F1_DRIVE, 50, F2_CUT, 110, DS_TYPE, 2, DS_DRIVE, 55, DS_TONE, 70, V_MODE, 2, V_GLIDE, 10,
                              M1_SRC, S_MODW, M1_DST, D_F1_CUT, M1_AMT, 40, DL_MIX, 20, DL_SYNC, 0, DL_TIME, 70,
                              V_VOLUME, 67, -1};
/* PAD */
static const int16_t N32[] = {O1_SHAPE, 0, O1_FM, 20, O2_SHAPE, 33, O2_OCT, 1, MX_O2, 40, E1_ATK, 70, E1_REL, 95,
                              F2_CUT, 95, F2_ENV, 10, CH_MIX, 40, CH_MODE, 1, RV_MIX, 45, RV_SIZE, 85, V_SPREAD, 50,
                              V_VOLUME, 76, -1};
static const int16_t N33[] = {MX_O2, 70, O2_FINE, 12, E1_ATK, 90, E1_REL, 100, F2_CUT, 30, F2_RES, 30, F2_ENV, 60,
                              E2_ATK, 115, E2_DEC, 120, E2_SUS, 70, RV_MIX, 45, RV_SIZE, 85, CH_MIX, 30, V_SPREAD, 60,
                              V_VOLUME, 99, -1};
static const int16_t N34[] = {O1_SHAPE, 33, MX_O2, 70, O2_OCT, -1, O2_FINE, 6, MX_SUB, 30, E1_ATK, 80, E1_REL, 95,
                              F2_CUT, 45, F2_RES, 10, F2_ENV, 10, RV_MIX, 40, RV_SIZE, 80, CH_MIX, 30, CH_MODE, 1,
                              V_VOLUME, 91, -1};
static const int16_t N35[] = {MX_O1, 40, MX_NOISE, 50, NOISE_TYPE, 1, NOISE_TONE, 80, MX_O2, 40, O2_SHAPE, 0, O2_OCT, 1,
                              F1_TYPE, FT_BP, F1_CUT, 95, F1_RES, 30, E1_ATK, 85, E1_REL, 100, F2_CUT, 110, F2_ENV, 0,
                              L1_SHAPE, 6, L1_RATE, 25, M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 25, RV_MIX, 55,
                              RV_SIZE, 90, V_VOLUME, 96, -1};
static const int16_t N36[] = {E2_LOOP, 2, E2_ATK, 80, E2_DEC, 90, E2_SUS, 0, F2_CUT, 45, F2_ENV, 45, F2_RES, 25,
                              MX_O2, 70, O2_FINE, 9, E1_ATK, 70, E1_REL, 95, L2_RATE, 20, M1_SRC, S_LFO2, M1_DST, D_PAN,
                              M1_AMT, 50, RV_MIX, 40, CH_MIX, 30, DL_MIX, 20, DL_SYNC, 6, V_VOLUME, 87, -1};
static const int16_t N37[] = {MX_O2, 60, O2_FINE, 7, F1_TYPE, FT_BP, F1_CUT, 85, F1_RES, 45, F2_CUT, 90, F2_ENV, 0,
                              E1_ATK, 75, E1_REL, 90, L1_RATE, 30, M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 8,
                              CH_MIX, 50, CH_MODE, 1, RV_MIX, 45, V_VOLUME, 100, -1};
static const int16_t N38[] = {MX_O2, 70, O2_FINE, 14, O1_FINE, -8, V_SPREAD, 80, E1_ATK, 95, E1_REL, 110, F2_CUT, 70,
                              F2_ENV, 15, E2_ATK, 100, E2_DEC, 110, E2_SUS, 50, RV_MIX, 60, RV_SIZE, 100, DL_MIX, 30,
                              DL_SYNC, 0, DL_TIME, 85, DL_FB, 55, V_VOLUME, 82, -1};
/* BRASS */
static const int16_t N39[] = {MX_O2, 70, O2_FINE, 6, F2_CUT, 45, F2_RES, 10, F2_ENV, 45, E2_ATK, 70, E2_DEC, 85,
                              E2_SUS, 55, E1_ATK, 55, E1_REL, 65, CH_MIX, 25, RV_MIX, 25, V_VOLUME, 86, -1};
static const int16_t N40[] = {MX_O2, 70, O2_FINE, 9, O1_FINE, -5, F2_CUT, 40, F2_RES, 15, F2_ENV, 65, E2_ATK, 20,
                              E2_DEC, 60, E2_SUS, 20, E1_ATK, 5, E1_DEC, 70, E1_SUS, 60, E1_REL, 40, V_PUNCH, 40,
                              RV_MIX, 20, V_VOLUME, 93, -1};
static const int16_t N41[] = {MX_O2, 70, O2_FINE, 10, F2_CUT, 30, F2_ENV, 60, E2_ATK, 100, E2_DEC, 110, E2_SUS, 80,
                              E1_ATK, 90, E1_REL, 70, M1_SRC, S_MODW, M1_DST, D_F2_CUT, M1_AMT, 30, CH_MIX, 30,
                              CH_MODE, 1, RV_MIX, 30, V_VOLUME, 85, -1};
/* STRINGS */
static const int16_t N42[] = {MX_O2, 70, O2_FINE, 10, O1_FINE, -8, E1_ATK, 70, E1_REL, 85, F2_CUT, 80, F2_ENV, 10,
                              F2_RES, 5, CH_MIX, 55, CH_MODE, 1, RV_MIX, 35, V_SPREAD, 60, V_VOLUME, 86, -1};
static const int16_t N43[] = {O2_OCT, 1, MX_O2, 60, O2_FINE, 6, E1_ATK, 60, E1_REL, 80, F2_CUT, 85, F2_ENV, 5,
                              CH_MIX, 60, CH_MODE, 1, CH_DEPTH, 70, RV_MIX, 35, V_VOLUME, 86, -1};
static const int16_t N44[] = {O1_OCT, -1, MX_O2, 70, O2_OCT, -1, O2_FINE, 8, E1_ATK, 75, E1_REL, 85, F2_CUT, 60,
                              F2_ENV, 10, CH_MIX, 50, CH_MODE, 1, RV_MIX, 30, V_VOLUME, 87, -1};
/* KEYS */
static const int16_t N45[] = {O1_SHAPE, 0, O1_FM, 25, O2_SHAPE, 0, O2_OCT, 2, M1_SRC, S_ENV2, M1_DST, D_FM, M1_AMT, 30,
                              E2_DEC, 70, E2_SUS, 0, E1_ATK, 0, E1_DEC, 90, E1_SUS, 20, E1_REL, 60, F2_CUT, 100,
                              F2_ENV, 0, CH_MIX, 35, RV_MIX, 25, V_VOLUME, 95, -1};
static const int16_t N46[] = {O1_SHAPE, 0, MX_O2, 60, O2_SHAPE, 0, O2_OCT, 1, MX_SUB, 50, SUB_WAVE, 0, E1_ATK, 0,
                              E1_SUS, 100, E1_REL, 15, F2_CUT, 120, F2_ENV, 0, CH_MIX, 50, CH_MODE, 1, CH_RATE, 60,
                              V_PUNCH, 20, V_VOLUME, 83, -1};
static const int16_t N47[] = {O1_SHAPE, 100, O1_PW, 20, MX_O1, 100, F1_TYPE, FT_HP, F1_CUT, 25, F2_CUT, 90, F2_RES, 30,
                              F2_ENV, 50, E2_DEC, 40, E2_SUS, 0, E1_DEC, 75, E1_SUS, 0, E1_REL, 20, V_PUNCH, 30,
                              V_VOLUME, 92, -1};
static const int16_t N48[] = {MX_O2, 50, O2_FINE, 6, F2_CUT, 55, F2_RES, 20, F2_ENV, 45, E2_DEC, 70, E2_SUS, 20,
                              E1_DEC, 85, E1_SUS, 40, E1_REL, 55, CH_MIX, 30, RV_MIX, 20, V_VOLUME, 96, -1};
static const int16_t N49[] = {O1_SHAPE, 0, O2_SHAPE, 0, O2_SEMI, 7, O2_OCT, 2, MX_O1, 50, MX_RING, 50, E1_ATK, 0,
                              E1_DEC, 95, E1_SUS, 0, E1_REL, 80, F2_CUT, 110, F2_ENV, 0, RV_MIX, 40, DL_MIX, 20,
                              V_VOLUME, 89, -1};
/* PLUCK */
static const int16_t N50[] = {O1_SHAPE, 33, MX_O1, 100, MX_O2, 50, O2_FINE, 5, F2_CUT, 60, F2_ENV, 60, E2_DEC, 60,
                              E2_SUS, 0, E1_DEC, 80, E1_SUS, 0, E1_REL, 55, RV_MIX, 30, V_VOLUME, 94, -1};
static const int16_t N51[] = {MX_O1, 100, MX_O2, 60, O2_FINE, 6, F2_CUT, 55, F2_RES, 45, F2_ENV, 70, E2_DEC, 55,
                              E2_SUS, 0, E1_DEC, 78, E1_SUS, 0, E1_REL, 50, DL_MIX, 35, DL_SYNC, 7, DL_FB, 45,
                              RV_MIX, 20, V_VOLUME, 98, -1};
static const int16_t N52[] = {O1_SHAPE, 33, O2_SHAPE, 0, O2_OCT, 1, MX_O2, 40, F2_CUT, 70, F2_ENV, 30, E2_DEC, 55,
                              E2_SUS, 0, E1_DEC, 85, E1_SUS, 0, E1_REL, 80, RV_MIX, 40, RV_SIZE, 80, V_VOLUME, 90, -1};
static const int16_t N53[] = {O1_SHAPE, 0, O1_FM, 30, O2_SHAPE, 0, O2_OCT, 2, M1_SRC, S_ENV2, M1_DST, D_FM, M1_AMT, 50,
                              E2_DEC, 40, E2_SUS, 0, MX_O1, 100, E1_DEC, 75, E1_SUS, 0, E1_REL, 40, F2_CUT, 110,
                              F2_ENV, 0, RV_MIX, 25, V_VOLUME, 95, -1};
static const int16_t N54[] = {MX_O1, 100, MX_O2, 70, O2_FINE, 8, F2_CUT, 65, F2_RES, 25, F2_ENV, 60, E2_DEC, 60,
                              E2_SUS, 0, E1_DEC, 72, E1_SUS, 0, E1_REL, 35, CH_MIX, 25, DL_MIX, 25, DL_SYNC, 0,
                              DL_TIME, 52, DL_FB, 30, RV_MIX, 25, V_VOLUME, 100, -1};
/* ARP */
static const int16_t N55[] = {MX_O1, 100, MX_O2, 50, O2_FINE, 7, F2_CUT, 65, F2_RES, 40, F2_ENV, 50, E2_DEC, 45,
                              E2_SUS, 0, E1_DEC, 60, E1_SUS, 35, E1_REL, 40, AR_MODE, 1, AR_RATE, 12, AR_OCT, 2,
                              AR_GATE, 60, DL_MIX, 25, RV_MIX, 20, V_VOLUME, 98, -1};
static const int16_t N56[] = {O1_SHAPE, 100, O1_PW, 35, MX_O2, 40, O2_OCT, 1, F2_CUT, 60, F2_RES, 30, F2_ENV, 40,
                              E2_DEC, 50, E2_SUS, 10, E1_DEC, 65, E1_SUS, 20, E1_REL, 45, AR_MODE, 3, AR_RATE, 12,
                              AR_OCT, 3, AR_GATE, 50, DL_MIX, 30, DL_SYNC, 0, DL_TIME, 60, DL_FB, 40, V_VOLUME, 95, -1};
static const int16_t N57[] = {O1_SHAPE, 0, O1_FM, 25, O2_SHAPE, 0, O2_OCT, 1, O2_SEMI, 7, F2_CUT, 100, F2_ENV, 0,
                              E1_DEC, 60, E1_SUS, 0, E1_REL, 45, AR_MODE, 4, AR_RATE, 13, AR_OCT, 2, AR_GATE, 60,
                              RV_MIX, 35, DL_MIX, 25, DL_SYNC, 7, V_VOLUME, 100, -1};
static const int16_t N58[] = {F2_POLES, 3, F2_CUT, 30, F2_RES, 75, F2_ENV, 65, E2_DEC, 45, E2_SUS, 0, AR_MODE, 1,
                              AR_RATE, 13, AR_OCT, 2, AR_GATE, 40, AR_SWING, 20, DS_TYPE, 1, DS_DRIVE, 30, DL_MIX, 20,
                              M1_SRC, S_MODW, M1_DST, D_F2_CUT, M1_AMT, 40, V_VOLUME, 84, -1};
static const int16_t N59[] = {MX_O1, 100, MX_O2, 60, O2_FINE, 8, F2_CUT, 65, F2_RES, 20, F2_ENV, 50, E2_DEC, 50,
                              E2_SUS, 0, E1_DEC, 70, E1_SUS, 0, E1_REL, 40, AR_MODE, 6, AR_RATE, 12, AR_GATE, 40,
                              CH_MIX, 30, DL_MIX, 30, DL_SYNC, 8, RV_MIX, 25, V_VOLUME, 96, -1};
/* FX */
static const int16_t N60[] = {O1_SHAPE, 33, V_MODE, 1, L1_SHAPE, 1, L1_RATE, 75, M1_SRC, S_LFO1, M1_DST, D_PITCH,
                              M1_AMT, 15, F2_CUT, 100, F2_ENV, 0, DL_MIX, 30, RV_MIX, 30, V_VOLUME, 88, -1};
static const int16_t N61[] = {O1_SHAPE, 100, MX_O2, 50, O2_FINE, 20, M1_SRC, S_ENV3, M1_DST, D_PITCH, M1_AMT, 60,
                              E3_DEC, 75, E3_SUS, 0, E1_DEC, 80, E1_SUS, 0, E1_REL, 60, F2_CUT, 110, F2_RES, 40,
                              F2_ENV, 0, DL_MIX, 35, DL_FB, 50, DL_SYNC, 0, DL_TIME, 45, V_MODE, 1, V_VOLUME, 90, -1};
static const int16_t N62[] = {MX_O1, 0, MX_NOISE, 100, NOISE_TYPE, 1, F2_CUT, 60, F2_RES, 20, F2_ENV, 0, F2_KEY, 0,
                              L1_RATE, 25, L1_MODE, 0, M1_SRC, S_LFO1, M1_DST, D_F2_CUT, M1_AMT, 35, M2_SRC, S_LFO1,
                              M2_DST, D_AMP, M2_AMT, 30, E1_ATK, 95, E1_REL, 110, RV_MIX, 50, RV_SIZE, 90, V_SPREAD, 80,
                              V_VOLUME, 94, -1};
/* USB IN */
static const int16_t N63[] = {IN_MODE, IN_FILTER, IN_LOW, 20, IN_LEVEL, 62, MX_O1, 0, F1_TYPE, FT_BP, F1_CUT, 60,
                              F1_KEY, 100, F1_RES, 70, F2_CUT, 110, F2_ENV, 0, E1_ATK, 5, E1_REL, 70, RV_MIX, 30,
                              V_VOLUME, 95, -1};
static const int16_t N64[] = {IN_MODE, IN_THRU, IN_FOLLOW, 60, M1_SRC, S_IN, M1_DST, D_AMP, M1_AMT, -90, MX_O2, 70,
                              O2_FINE, 10, F2_CUT, 80, F2_ENV, 0, E1_ATK, 70, E1_REL, 85, CH_MIX, 30, RV_MIX, 30,
                              V_VOLUME, 85, -1};

static const int16_t N65[] = {IN_MODE, IN_RING, IN_LEVEL, 64, IN_RAMT, 100, IN_FMAMT, 25, IN_LOW, 15, MX_O2, 45, O2_OCT, 1, O2_FINE, 7, F1_CUT, 105,
                              F1_RES, 20, F2_CUT, 120, F2_ENV, 0, E1_ATK, 3, E1_REL, 55, RV_MIX, 25, V_VOLUME, 90, -1};
static const int16_t N66[] = {IN_MODE, IN_PITCH, IN_SNAP, 1, IN_LOW, 20, MX_O2, 60, O2_FINE, 9, MX_SUB, 35, F1_CUT, 95, F1_RES, 20,
                              F2_CUT, 90, F2_ENV, 25, E1_ATK, 12, E1_REL, 50, V_PORTA, 1, V_GLIDE, 12, RV_MIX, 25,
                              V_VOLUME, 85, -1};
static const int16_t N67[] = {IN_MODE, IN_SAMPLE, IN_QUAL, 0, IN_LOOP, 0, IN_START, 0, MX_O1, 0, MX_O2, 0, MX_SUB, 0, MX_NOISE, 0,
                              F1_TYPE, FT_THRU, F2_CUT, 127, F2_RES, 0, F2_ENV, 0, E1_ATK, 0, E1_SUS, 100, E1_REL, 35,
                              RV_MIX, 15, V_VOLUME, 100, -1};
/* 0.5: DRUMS */
static const int16_t N68[] = {O1_SHAPE, 0, O1_OCT, -2, E3_PITCH, 100, E3_ATK, 0, E3_DEC, 55, E3_SUS, 0, E1_ATK, 0, E1_DEC, 82, E1_SUS, 0, E1_REL, 60, F2_CUT, 70, F2_ENV, 40, F2_KEY, 0, E2_DEC, 60, DS_TYPE, 1, DS_DRIVE, 25, V_PUNCH, 60, V_MODE, 1, V_DRIFT, 0, V_SLOP, 0, V_VOLUME, 81, -1};
static const int16_t N69[] = {O1_SHAPE, 33, MX_O1, 50, O1_OCT, -1, MX_NOISE, 80, NOISE_TONE, 80, E3_PITCH, 50, E3_ATK, 0, E3_DEC, 50, E3_SUS, 0, E1_ATK, 0, E1_DEC, 76, E1_SUS, 0, E1_REL, 70, F1_TYPE, FT_HP, F1_CUT, 60, F2_CUT, 120, F2_ENV, 0, RV_MIX, 20, RV_SIZE, 30, V_PUNCH, 40, V_DRIFT, 0, V_SAT, 50, V_VOLUME, 100, -1};
static const int16_t N70[] = {MX_O1, 0, MX_NOISE, 100, NOISE_TYPE, 2, NOISE_TONE, 100, F1_TYPE, FT_HP, F1_CUT, 115, F1_RES, 30, F2_CUT, 127, F2_ENV, 0, F2_RES, 0, E1_ATK, 0, E1_DEC, 68, E1_SUS, 0, E1_REL, 66, M1_SRC, S_MODW, M1_DST, D_ENVSPD, M1_AMT, -60, MS_WIDTH, 140, V_SAT, 50, V_VOLUME, 100, -1};
static const int16_t N71[] = {O1_SHAPE, 0, O1_OCT, -1, M1_SRC, S_ENV3, M1_DST, D_PITCH, M1_AMT, 30, E3_ATK, 0, E3_DEC, 70, E3_SUS, 0, E1_ATK, 0, E1_DEC, 80, E1_SUS, 0, E1_REL, 70, F2_CUT, 90, F2_ENV, 0, DL_MIX, 20, DL_SYNC, 11, V_DRIFT, 0, V_VOLUME, 96, -1};
static const int16_t N72[] = {O1_SHAPE, 0, O1_OCT, -2, E3_PITCH, 40, E3_ATK, 0, E3_DEC, 62, E3_SUS, 0, E1_ATK, 0, E1_DEC, 100, E1_SUS, 0, E1_REL, 90, DS_TYPE, 1, DS_DRIVE, 40, F2_CUT, 80, F2_ENV, 0, V_MODE, 2, V_GLIDE, 15, V_DRIFT, 0, V_VOLUME, 72, -1};
/* 0.5: LEAD */
static const int16_t N73[] = {V_MODE, 3, U_STACK, 8, U_DET, 45, U_WIDTH, 100, MX_O2, 60, O2_FINE, 8, O2_OCT, 1, F2_CUT, 110, F2_ENV, 10, E1_REL, 60, CH_MIX, 30, RV_MIX, 35, DL_MIX, 20, V_VOLUME, 76, -1};
static const int16_t N74[] = {V_MODE, 3, U_STACK, 6, U_DET, 60, O1_SHAPE, 100, O1_PW, 30, MX_O2, 70, O2_SHAPE, 100, O2_OCT, -1, M1_SRC, S_ENV3, M1_DST, D_PITCH, M1_AMT, -10, E3_ATK, 0, E3_DEC, 75, E3_SUS, 0, V_GLIDE, 20, F2_CUT, 100, F2_ENV, 0, CH_MIX, 50, CH_MODE, 1, RV_MIX, 30, V_VOLUME, 72, -1};
/* 0.5: TEXTURE */
static const int16_t N75[] = {O1_OCT, -1, MX_O2, 60, O2_SHAPE, 100, O2_FINE, 5, MX_SUB, 50, SUB_OCT, 2, SUB_WAVE, 0, F2_CUT, 50, F2_RES, 45, F2_ENV, 0, L1_RATE, 20, M1_SRC, S_LFO1, M1_DST, D_F2_CUT, M1_AMT, 30, L2_RATE, 12, L2_SHAPE, 6, M2_SRC, S_LFO2, M2_DST, D_O2_PW, M2_AMT, 40, E1_ATK, 95, E1_REL, 105, RV_MIX, 50, RV_SIZE, 95, DL_MIX, 25, DL_FB, 60, V_VOLUME, 77, -1};
/* 0.5: PAD */
static const int16_t N76[] = {E1_LOOP, 1, E1_ATK, 0, E1_DEC, 66, E1_SUS, 0, E1_REL, 70, MX_O2, 60, O2_FINE, 10, F2_CUT, 80, F2_ENV, 20, CH_MIX, 30, DL_MIX, 30, DL_SYNC, 10, RV_MIX, 30, V_VOLUME, 99, -1};
/* 0.5: PLUCK */
static const int16_t N77[] = {O1_SHAPE, 100, O1_PW, 30, MX_O2, 40, O2_SHAPE, 33, O2_OCT, 1, F2_CUT, 55, F2_RES, 30, F2_ENV, 60, E2_DEC, 62, E2_SUS, 0, E1_DEC, 75, E1_SUS, 0, E1_REL, 60, DL_MIX, 45, DL_SYNC, 9, DL_FB, 55, DL_PING, 100, RV_MIX, 25, V_VOLUME, 97, -1};
/* 0.5: BELLS */
static const int16_t N78[] = {O1_SHAPE, 0, MX_O1, 30, O2_SHAPE, 0, O2_SEMI, 7, O2_OCT, 1, O2_FINE, 12, MX_RING, 80, E1_ATK, 0, E1_DEC, 100, E1_SUS, 0, E1_REL, 95, F2_CUT, 127, F2_ENV, 0, F2_RES, 0, RV_MIX, 45, RV_SIZE, 85, CH_MIX, 20, V_VOLUME, 84, -1};
/* 0.5: LEAD */
static const int16_t N79[] = {V_MODE, 2, V_GLIDE, 8, O1_SHAPE, 100, O1_PW, 25, DS_TYPE, 4, DS_DRIVE, 50, F2_CUT, 105, F2_ENV, 0, L1_RATE, 90, L1_FADE, 60, M1_SRC, S_LFO1, M1_DST, D_PITCH, M1_AMT, 1, DL_MIX, 25, DL_SYNC, 11, V_VOLUME, 85, -1};
/* 0.5: TEXTURE */
static const int16_t N80[] = {L1_SHAPE, 5, L1_SYNC, 12, M1_SRC, S_LFO1, M1_DST, D_F2_CUT, M1_AMT, 45, F2_CUT, 60, F2_RES, 70, F2_ENV, 0, MX_O2, 50, O2_SHAPE, 100, O2_OCT, 1, E1_REL, 50, DL_MIX, 30, DL_SYNC, 11, RV_MIX, 20, V_VOLUME, 85, -1};
/* 0.5: PAD */
static const int16_t N81[] = {F1_TYPE, FT_NOTCH, F1_CUT, 70, F1_RES, 50, L1_RATE, 35, M1_SRC, S_LFO1, M1_DST, D_F1_CUT, M1_AMT, 40, MX_O2, 60, O2_FINE, 9, E1_ATK, 70, E1_REL, 85, CH_MIX, 30, RV_MIX, 40, V_VOLUME, 84, -1};
static const fact_t FACT[NFACT] = {
    {"BIG BRASS", F_BRASS}, {"WARM PAD", F_PAD}, {"SYNC LEAD", F_SYNC}, {"UNISON BASS", F_UNI},
    {"PWM STRINGS", F_PWM}, {"FM BELL", F_BELL}, {"RING LEAD", F_RING}, {"TWO FILTERS", F_TWO},
    {"LOOP PULSE", F_LOOP}, {"ACID MONO", F_ACID}, {"SOFT KEYS", F_KEYS}, {"DEEP SWEEP", F_SWEEP},
    {"NOISE WIND", F_WIND}, {"SUB BASS", F_SUB}, {"ARP PLUCK", F_ARP}, {"SOFT SYNC", F_SOFT},
    {"FAT BASS", N17}, {"SQUARE BASS", N18}, {"PLUCK BASS", N19},
    {"DRIVE BASS", N20}, {"SYNC BASS", N21}, {"PWM BASS", N22},
    {"BOOM BASS", N23}, {"ACID LINE", N24}, {"SAW LEAD", N25},
    {"SOLO LEAD", N26}, {"WHISTLE", N27}, {"TEAR LEAD", N28},
    {"FM LEAD", N29}, {"UNISON LEAD", N30}, {"SCREAMER", N31},
    {"GLASS PAD", N32}, {"SLOW SWEEP", N33}, {"DARK PAD", N34},
    {"AIR PAD", N35}, {"MOTION PAD", N36}, {"CHOIR PAD", N37},
    {"SPACE PAD", N38}, {"SOFT BRASS", N39}, {"STAB BRASS", N40},
    {"BRASS SWELL", N41}, {"STRINGS", N42}, {"OCT STRINGS", N43},
    {"LOW STRINGS", N44}, {"E PIANO", N45}, {"ORGAN", N46},
    {"CLAV", N47}, {"POLY KEYS", N48}, {"BELL KEYS", N49},
    {"SOFT PLUCK", N50}, {"PING PLUCK", N51}, {"HARP", N52},
    {"MARIMBA", N53}, {"CHORD STAB", N54}, {"ARP UP", N55},
    {"ARP UPDOWN", N56}, {"ARP RANDOM", N57}, {"ARP ACID", N58},
    {"ARP CHORDS", N59}, {"SIREN", N60}, {"LASER", N61},
    {"OCEAN", N62}, {"INPUT TUNED", N63}, {"INPUT DUCK", N64},
    {"RING VOICE", N65}, {"SING SYNTH", N66}, {"SAMPLER", N67},
    {"KICK DRUM", N68}, {"SNARE DRUM", N69}, {"HI HAT", N70},
    {"SYNTH TOM", N71}, {"LONG BOOM", N72}, {"SUPERSAW", N73},
    {"HOOVER", N74}, {"DARK DRONE", N75}, {"TRANCE GATE", N76},
    {"ECHO PLUCK", N77}, {"CHIME", N78}, {"BIT LEAD", N79},
    {"S&H FILTER", N80}, {"NOTCH SWEEP", N81}
};
