/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * PROTECTOR's song: eight parts, each a sound (a model and its knobs) and a pattern of up to 32 steps in each of four
 * sections, a chord progression, the master effects and the live controls. The UI owns it and writes it; the engine
 * reads it once a block. What is saved is exactly this struct. */
#pragma once
#include <stdint.h>

#define NPART 8
#define NSTEP 32
#define NSECT 4
#define NCHORD 8
#define NARR 64                        /* the song's recorded bars */
#define NLOCK 224                      /* the parameter locks a song holds */
enum { PT_KICK, PT_SNARE, PT_HATS, PT_PERC, PT_BASS, PT_LEAD, PT_PAD, PT_FX };
#define PART_IS_DRUM(p) ((p) < PT_BASS)

/* the models (a part's voice): drums, then the synth voices, then the noise voices */
enum {
    M_KICK, M_SNARE, M_CLAP, M_HATS, M_STRK, M_BONK, M_ANVIL, M_RASP, M_CLANG,
    M_ACID, M_SCREAM, M_SUPER, M_GRIM, M_VOWL, M_DRONE, M_BYTE, M_ZAP, NMODEL
};
#define MODEL_SUSTAINS(m) ((m) >= M_ACID && (m) <= M_BYTE)

/* a part's sound and play settings, 0..127 unless said; X(id, name, lo, hi, def) */
#define PART_PARAMS(X) \
    X(PP_MODEL, "MODEL", 0, NMODEL - 1, 0) \
    X(PP_COLOR, "COLOR", 0, 127, 64) \
    X(PP_SHAPE, "SHAPE", 0, 127, 64) \
    X(PP_SWEEP, "SWEEP", 0, 127, 40) \
    X(PP_CONTOUR, "CONTOUR", 0, 127, 40) \
    X(PP_PITCH, "PITCH", 0, 127, 64) /* 64: as written; a semitone a step */ \
    X(PP_DECAY, "DECAY", 0, 127, 90) \
    X(PP_ATTACK, "ATTACK", 0, 127, 0) \
    X(PP_CUT, "CUTOFF", 0, 127, 127) \
    X(PP_RES, "RESO", 0, 127, 0) \
    X(PP_ENV, "ENV AMT", 0, 127, 0) \
    X(PP_DRIVE, "DRIVE", 0, 127, 0) \
    X(PP_LEVEL, "LEVEL", 0, 127, 100) \
    X(PP_PAN, "PAN", 0, 127, 64) \
    X(PP_VERB, "VERB", 0, 127, 20) \
    X(PP_ECHO, "ECHO SEND", 0, 127, 0) \
    X(PP_GLIDE, "GLIDE", 0, 127, 20) \
    X(PP_OCT, "OCTAVE", 0, 4, 2) /* 2: as written */ \
    X(PP_BCOLOR, "B COLOR", 0, 127, 64) \
    X(PP_BSHAPE, "B SHAPE", 0, 127, 64) \
    X(PP_BSWEEP, "B SWEEP", 0, 127, 40) \
    X(PP_BCONTOUR, "B CONTOUR", 0, 127, 40) \
    X(PP_BPITCH, "B PITCH", 0, 127, 64) \
    X(PP_BDECAY, "B DECAY", 0, 127, 90) \
    X(PP_LEN, "LENGTH", 1, 32, 16) \
    X(PP_DIR, "PLAY ORDER", 0, 4, 0) \
    X(PP_RATE, "RATE", 0, 8, 4) \
    X(PP_MUTATE, "MUTATE", 0, 127, 0) \
    X(PP_HEADS, "PLAYHEADS", 1, 3, 1) \
    X(PP_GATE, "GATE", 1, 127, 60) /* a note's length: 1..127, 64 = one step, 127 = 8 steps */ \
    X(PP_SHIFT, "NUDGE", 0, 31, 0) /* the pattern turned round by steps */ \
    X(PP_SPD2, "HEAD2 SPEED", 0, 8, 5) /* playhead 2's speed against RATE (HEAD_NUM/HEAD_DEN); 5: the same */ \
    X(PP_SPD3, "HEAD3 SPEED", 0, 8, 5) /* playhead 3's */ \
    X(PP_CRUSH, "CRUSH", 0, 127, 0) \
    X(PP_M1, "TONE", 0, 127, 64) /* the perform macros: 64 leaves the sound as edited */ \
    X(PP_M2, "GRIT", 0, 127, 64) \
    X(PP_M3, "DECAY", 0, 127, 64) \
    X(PP_M4, "SPACE", 0, 127, 64)
#define PX_ENUM(id, nm, lo, hi, def) id,
enum { PART_PARAMS(PX_ENUM) NPP };

enum { DIR_FWD, DIR_BACK, DIR_PING, DIR_RAND, DIR_DRUNK };
/* RATE: how fast the part's steps go, against 16ths */
#define RATE_NUM {1, 1, 1, 2, 1, 3, 2, 3, 4}
#define RATE_DEN {4, 3, 2, 3, 1, 2, 1, 1, 1}
/* HEAD2 / HEAD3 SPEED: how fast playheads 2 and 3 step, against the part's RATE (0.3.3) */
#define HEAD_NUM {1, 1, 1, 2, 3, 1, 4, 3, 2}
#define HEAD_DEN {4, 3, 2, 3, 4, 1, 3, 2, 1}
#define HEAD_SAME 5

/* a step: flags and a note (synth parts: scale steps from the chord's root; drums: a variation) */
#define SF_VEL 3u                      /* 0 off, 1 ghost, 2 hit, 3 accent */
#define SF_SLIDE 4u                    /* synths: glide into the next; hats: open */
#define SF_TIE 8u                      /* held to the next step */
#define SF_RAT_SH 4                    /* ratchet: 1..4 hits in the step */
#define SF_RAT (3u << SF_RAT_SH)
#define SF_CHANCE 64u                  /* plays half the time */
typedef struct { uint8_t f; int8_t n; } step_t;

/* the song-wide settings, 0..127 unless said; X(id, name, lo, hi, def) */
#define SONG_PARAMS(X) \
    X(SG_BPM, "TEMPO", 50, 220, 124) \
    X(SG_SWING, "SWING", 0, 100, 0) \
    X(SG_KEY, "KEY", 0, 11, 9) \
    X(SG_SCALE, "SCALE", 0, 7, 0) \
    X(SG_GENRE, "GENRE", 0, 22, 0) \
    X(SG_CHORDS, "CHORDS", 1, 8, 4) /* how many of the progression play: 1, 1-2, .. all */ \
    X(SG_CBARS, "CHORD BARS", 1, 4, 1) \
    X(SG_LENGTH, "LENGTH", 0, 127, 127) /* every part's decay at once: 127 long, 0 plucky */ \
    X(SG_MORPH, "MORPH", 0, 127, 0) /* the drums from their A to their B side */ \
    X(SG_REVERB, "REVERB", 0, 127, 50) \
    X(SG_DELAY, "DELAY", 0, 127, 30) \
    X(SG_ECHO, "ECHO", 0, 127, 50) /* the delay's feedback and dirt */ \
    X(SG_GLITCH, "GLITCH", 0, 127, 0) \
    X(SG_FILTER, "FILTER", 0, 127, 64) /* LP left, open in the middle, HP right */ \
    X(SG_PUMP, "PUMP", 0, 127, 0) \
    X(SG_RUMBLE, "RUMBLE", 0, 127, 0) \
    X(SG_DRIVE, "DRIVE", 0, 127, 0) \
    X(SG_COMB, "COMB", 0, 127, 0) \
    X(SG_COMBFB, "COMB RING", 0, 127, 80) \
    X(SG_PHASER, "PHASER", 0, 127, 0) \
    X(SG_PHRATE, "PHASE RATE", 0, 127, 30) \
    X(SG_FLANGER, "FLANGER", 0, 127, 0) \
    X(SG_FLRATE, "FLANGE RATE", 0, 127, 20) \
    X(SG_CRUSH, "CRUSH", 0, 127, 0) \
    X(SG_DTIME, "DELAY TIME", 0, 7, 4) /* 1/16, 1/8T, 1/8, 3/16, 1/4T, 1/4, 3/8, 1/2 */ \
    X(SG_SIZE, "VERB SIZE", 0, 127, 90) \
    X(SG_DAMP, "VERB TONE", 0, 127, 60) \
    X(SG_CHOP, "CHOP ORDER", 0, 127, 0) \
    X(SG_DENS, "DENSITY", 0, 127, 64) \
    X(SG_FXDENS, "FX DENSITY", 0, 127, 0) \
    X(SG_SPEED, "SPEED", 0, 2, 1) /* half, normal, double */ \
    X(SG_SLICE, "SLICE", 0, 2, 1) /* 1, 2 or 4 steps */ \
    X(SG_CHSEED, "CHOP SEED", 0, 127, 1) \
    X(SG_WAND, "WANDER", 0, 127, 0) \
    X(SG_WSPEED, "WANDER SPEED", 0, 127, 40) \
    X(SG_W1, "DOT 1", 0, 127, 80) \
    X(SG_W2, "DOT 2", 0, 127, 80) \
    X(SG_W3, "DOT 3", 0, 127, 60) \
    X(SG_W4, "DOT 4", 0, 127, 60) \
    X(SG_MASTER, "LEVEL", 0, 127, 100) \
    X(SG_SCENE, "SCENE", 0, 127, 0) /* the scene morph: 0 the song's sound (A), 127 its scene B */ \
    X(SG_RSV2, "RSV", 0, 127, 0)
enum { SONG_PARAMS(PX_ENUM) NSG };

/* the scene morph: what SCENE moves from the song's own values (scene A) to scene B's */
static const uint8_t SCENE_PP[] = {PP_COLOR, PP_SHAPE, PP_SWEEP, PP_CONTOUR, PP_PITCH, PP_DECAY, PP_ATTACK, PP_CUT,
                                   PP_RES, PP_ENV, PP_DRIVE, PP_LEVEL, PP_PAN, PP_VERB, PP_ECHO, PP_GLIDE, PP_CRUSH,
                                   PP_M1, PP_M2, PP_M3, PP_M4};
#define NSCP ((int)sizeof SCENE_PP)
static const uint8_t SCENE_SG[] = {SG_REVERB, SG_DELAY, SG_ECHO, SG_GLITCH, SG_FILTER, SG_PUMP, SG_RUMBLE, SG_DRIVE,
                                   SG_COMB, SG_COMBFB, SG_PHASER, SG_PHRATE, SG_FLANGER, SG_FLRATE, SG_CRUSH, SG_SIZE,
                                   SG_DAMP};
#define NSCG ((int)sizeof SCENE_SG)

/* a parameter lock: a part's setting on one step of one section (recorded by turning a knob while the pattern plays,
 * or set holding the step). Packed: set bit, section, part, step, setting, value. */
#define LK_ON 0x80000000u
#define LK_MAKE(se, pa, st, pp, v) (LK_ON | (uint32_t)(se) << 28 | (uint32_t)(pa) << 24 | (uint32_t)(st) << 16 \
                                    | (uint32_t)(pp) << 8 | (uint32_t)(v))
#define LK_SECT(l) ((int)((l) >> 28 & 3u))
#define LK_PART(l) ((int)((l) >> 24 & 7u))
#define LK_STEP(l) ((int)((l) >> 16 & 31u))
#define LK_PP(l) ((int)((l) >> 8 & 63u))
#define LK_VAL(l) ((int)((l) & 127u))
#define LK_KEY(l) ((l) & 0xFFFFFF00u)  /* where it is, without its value */
/* which settings take a lock: the sound's, not the pattern's */
#define PP_LOCKABLE(i) (((i) > PP_MODEL && (i) < PP_LEN) || (i) >= PP_CRUSH)

/* a chord of the progression: the scale step its root is on (0..6) and its kind */
#define CH_DEG 7u
#define CH_KIND_SH 3                   /* 0 triad, 1 seventh, 2 sus, 3 power + octave */
#define SONG_TAIL \
    uint8_t chord[NCHORD]; \
    uint8_t chain[NSECT];              /* the sections the song cycles through, 0xFF the end */ \
    uint8_t mutes;                     /* bit p: part p muted */ \
    uint8_t sect;                      /* the section playing */ \
    uint8_t narr;                      /* the bars recorded */ \
    uint8_t slew;                      /* bit p: part p's locks glide (slewed), else they jump (stepped) */ \
    uint16_t arr[NARR];                /* a recorded bar: the section (bits 8..9) and the mutes (0..7) */ \
    uint32_t seed;                     /* the generator's last seed */ \
    step_t st[NSECT][NPART][NSTEP]; \
    uint32_t lock[NLOCK];              /* parameter locks (LK_*), 0 an empty place */ \
    uint8_t scp[NPART][NSCP];          /* scene B: each part's sound (SCENE_PP) */ \
    uint8_t scg[NSCG];                 /* scene B: the effects (SCENE_SG) */
typedef struct {
    uint32_t magic;
    char name[12];
    uint8_t sg[NSG];
    uint8_t pp[NPART][NPP];
    SONG_TAIL
} song_t;
#define SONG_MAGIC 0x33544350u         /* "PCT3" (0.3.3: two playhead speeds per part) */

/* a song saved by 0.1 to 0.3.2 ("PCT2"): two part settings fewer. Only its layout is used, to read it. */
#define SONG_MAGIC_V2 0x32544350u
#define NPP_V2 (NPP - 2)
typedef struct {
    uint32_t magic;
    char name[12];
    uint8_t sg[NSG];
    uint8_t pp[NPART][NPP_V2];
    SONG_TAIL
} song_v2_t;
#define SONG_OFS(t, f) ((uintptr_t)&((t *)0)->f)
/* a PCT2 song read into s (its first sizeof(song_v2_t) bytes) made a PCT3 one, in place: the part settings after
 * NUDGE move up two, the playhead speeds go in as "the same", and the locks on CRUSH and the macros follow them */
static inline void song_from_v2(song_t *s)
{
    uint8_t *b = (uint8_t *)s;
    const uint8_t *src;
    int p, k, i;
    {   /* the tail first (it moves up), then the part settings from the last part back */
        uintptr_t o2 = SONG_OFS(song_v2_t, chord), o3 = SONG_OFS(song_t, chord);
        uintptr_t n = sizeof(song_v2_t) - o2;
        for (i = (int)n - 1; i >= 0; i--) b[o3 + (uintptr_t)i] = b[o2 + (uintptr_t)i];
    }
    src = b + SONG_OFS(song_v2_t, pp);
    for (p = NPART - 1; p >= 0; p--) {
        uint8_t row[NPP];
        for (k = 0; k < NPP; k++) {
            int o = k < PP_SPD2 ? k : k <= PP_SPD3 ? -1 : k - 2;
            row[k] = o < 0 ? (uint8_t)HEAD_SAME : src[p * NPP_V2 + o];
        }
        for (k = 0; k < NPP; k++) s->pp[p][k] = row[k];
    }
    for (i = 0; i < NLOCK; i++) {
        uint32_t l = s->lock[i];
        int pp = (int)(l >> 8 & 63u);
        if (l && pp >= PP_SPD2) s->lock[i] = (l & ~(63u << 8)) | (uint32_t)(pp + 2) << 8;
    }
    s->magic = SONG_MAGIC;
}

/* the locks: set (or move) one, read one, clear a part's or a step's (the UI's; the engine only reads) */
static inline int lock_find(const song_t *s, uint32_t key)
{
    int i;
    for (i = 0; i < NLOCK; i++)
        if (s->lock[i] && LK_KEY(s->lock[i]) == key) return i;
    return -1;
}
static inline int lock_set(song_t *s, int se, int pa, int st, int pp, int v)   /* 0 done, -1 full */
{
    uint32_t l = LK_MAKE(se, pa, st, pp, v);
    int i = lock_find(s, LK_KEY(l));
    if (i < 0)
        for (i = 0; i < NLOCK && s->lock[i]; i++)
            ;
    if (i >= NLOCK) return -1;
    s->lock[i] = l;
    return 0;
}
static inline int lock_get(const song_t *s, int se, int pa, int st, int pp)   /* the value, -1 none */
{
    int i = lock_find(s, LK_KEY(LK_MAKE(se, pa, st, pp, 0)));
    return i < 0 ? -1 : LK_VAL(s->lock[i]);
}
static inline int lock_clear(song_t *s, int se, int pa, int st)   /* st -1: the part's whole section; the count */
{
    int i, n = 0;
    for (i = 0; i < NLOCK; i++) {
        uint32_t l = s->lock[i];
        if (l && LK_SECT(l) == se && LK_PART(l) == pa && (st < 0 || LK_STEP(l) == st)) { s->lock[i] = 0; n++; }
    }
    return n;
}
static inline int lock_count(const song_t *s, int se, int pa, int st)
{
    int i, n = 0;
    for (i = 0; i < NLOCK; i++) {
        uint32_t l = s->lock[i];
        if (l && LK_SECT(l) == se && LK_PART(l) == pa && (st < 0 || LK_STEP(l) == st)) n++;
    }
    return n;
}

/* what the player does live, not saved (the main loop writes, the engine reads) */
enum { PI_NONE,
    /* set A on the white keys */
    PI_RPT4, PI_RPT8, PI_RPT16, PI_RPT32, PI_TAPE, PI_FREEZE, PI_REV, PI_HALF,
    PI_LPSW, PI_HPSW, PI_OCTUP, PI_OCTDN, PI_COMB, PI_PHASE, PI_FLANGE, PI_CRUSH,
    /* set B (OCT+) */
    PI_RPT8T, PI_RPT16T, PI_ROLL, PI_RPTDN, PI_SPIN, PI_TGATE, PI_SCATTER, PI_THROW,
    PI_BAND, PI_WOBBLE, PI_DRUMS, PI_NODRUM, PI_WASH, PI_RING, PI_VINYL, PI_BITS, NPI };
typedef struct {
    uint8_t play;                      /* the transport: 1 playing */
    uint8_t mutes;                     /* the parts muted now (the song's, plus the live drops) */
    uint8_t pi;                        /* the punch-in held (PI_*), 0 none */
    uint8_t pi_vel;                    /* its key's velocity, then its pressure: how deep, 0..127 */
    uint8_t shuffle, fill;             /* black keys 9 and 11 held: the drums shuffle, a drum fill */
    uint8_t want_sect;                 /* the section asked for: it starts on the next bar (0xFF none) */
    uint8_t song_mode;                 /* 0 loop, 1 recording the song, 2 playing the recorded song */
    int8_t g_dec, g_pitch, g_crush, g_cut;   /* EDIT held: every part's decay, pitch, crush and cutoff, -64..63 */
    int8_t w_off[8];                   /* the wander dots: their offsets on eight settings, -64..63 */
    uint8_t clock_in;                  /* 1: follow MIDI clock when it comes */
    uint8_t clock_out;                 /* 1: send MIDI clock */
    uint8_t reroll;                    /* bumped: the chop dice roll again */
    uint8_t voices_max;                /* the load guard: the pad's voices (1..4) */
    uint8_t kb_on, kb_part;            /* PLAY mode: the keys play a part (BASS, LEAD or PAD); its own steps rest */
    uint8_t kb_press;                  /* the pressure on the key playing, 0..127: opens that part's filter */
} live_t;
