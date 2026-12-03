/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * PROTECTOR's UI: the perform pages (a few strong knobs, punch-ins on the white keys, mutes on the black, the robot
 * on the screen) and the edit pages (every setting of a part, its steps on the white keys, locks held on a step or
 * recorded live). Part of the unity build, after the platform (gfx.c and announce.c in scope); the engine is
 * dsp/engine.c, compiled apart; the generator dsp/gen.c is included here. */
#include "fastmath.h"
#include "dsp/engine.h"
#include "dsp/gen.c"
#include "viz/viz.c"
#include "viz/game.c"
#include "factory.h"

/* ------------------------------------------------------------- the tables --- */
typedef struct { const char *name; int16_t lo, hi, def; } pinfo_t;
#define PX_INFO(id, nm, lo, hi, def) {nm, lo, hi, def},
static const pinfo_t PPI[NPP] = {PART_PARAMS(PX_INFO)};
static const pinfo_t SGI[NSG] = {SONG_PARAMS(PX_INFO)};

static const char *const PART_NAME[NPART] = {"KICK", "SNARE", "HATS", "PERC", "BASS", "LEAD", "PAD", "FX"};
static const char PART_LETTER[NPART] = {'K', 'S', 'H', 'P', 'B', 'L', 'D', 'X'};
static const char *const MODEL_NAME[NMODEL] = {"KICK", "SNARE", "CLAP", "HATS", "STRK", "BONK", "ANVIL", "RASP",
                                               "CLANG", "ACID", "SCREAM", "SUPER", "GRIM", "VOWL", "DRONE", "BYTE",
                                               "ZAP"};
static const char *const DIR_NAME[5] = {"FORWARD", "BACKWARD", "PINGPONG", "RANDOM", "DRUNK"};
static const char *const RATE_NAME[9] = {"1/4 X", "1/3 X", "1/2 X", "2/3 X", "1 X", "3/2 X", "2 X", "3 X", "4 X"};
static const char *const SPD_NAME[9] = {"1/4 X", "1/3 X", "1/2 X", "2/3 X", "3/4 X", "SAME", "4/3 X", "3/2 X", "2 X"};
static const char *const KEY_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const SCALE_NAME[8] = {"MINOR", "DORIAN", "PHRYGIAN", "HARM MIN", "MAJOR", "MIXO", "LYDIAN",
                                          "LOCRIAN"};
static const char *const DT_NAME[8] = {"1/16", "1/8T", "1/8", "3/16", "1/4T", "1/4", "3/8", "1/2"};
static const char *const SPEED_NAME[3] = {"HALF", "NORMAL", "DOUBLE"};
static const char *const SLICE_NAME[3] = {"1 STEP", "2 STEPS", "4 STEPS"};
static const char *const VEL_NAME[4] = {"OFF", "GHOST", "HIT", "ACCENT"};
static const char *const ROMAN[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
static const char *const KIND_NAME[4] = {"TRIAD", "7TH", "SUS", "POWER"};
static const char *const PI_NAME[NPI] = {"",
    "REPEAT 1/4", "REPEAT 1/8", "REPEAT 1/16", "REPEAT 1/32", "TAPE STOP", "FREEZE", "REVERSE", "HALF TIME",
    "LOW SWEEP", "HIGH SWEEP", "OCTAVE UP", "OCTAVE DOWN", "COMB", "PHASER", "FLANGER", "CRUSH",
    "REPEAT 1/8T", "REPEAT 1/16T", "ROLL", "REPEAT DOWN", "SPIN", "TRANCE GATE", "SCATTER", "THROW",
    "BAND", "WOBBLE", "DRUMS ONLY", "NO DRUMS", "WASH", "RING", "VINYL", "BITS"};

static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t BLACK[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
static int8_t KEY_W[NKEYS], KEY_B[NKEYS];   /* a key's place among the white or the black keys, -1 */

/* ------------------------------------------------------------ text helpers --- */
static void text_cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static void text_cpy(char *d, const char *s) { *d = 0; text_cat(d, s); }
static char *text_end(char *s) { while (*s) s++; return s; }
static uint32_t text_len(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 11);
    if (v < 0) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
}
static void sint_text(int32_t v, char *b) { if (v > 0) *b++ = '+'; int_text(v, b); }

/* ------------------------------------------------------------ the pages --- */
/* a knob's slot: a song setting, a setting of the part in focus, or one of the specials */
#define S_SG(x) (0x100 | (x))
#define S_PP(x) (0x200 | (x))
#define S_X(x) (0x300 | (x))
#define S_KIND(s) ((s) >> 8)
#define S_ID(s) ((s) & 0xFF)
enum { X_ALL1, X_ALL2, X_ALL3, X_ALL4, X_LOCKMODE, X_STEP, X_SNOTE, X_SVEL, X_SRAT, X_SSLIDE, X_STIE, X_SCHANCE,
       X_SLOCKS, X_CHORD, X_CROOT, X_CKIND, X_SONGMODE, X_CLKIN, X_CLKOUT, NX };
enum { GR_HOME, GR_LFO, GR_ENV, GR_SEQ, GR_ARP, GR_FX, NGR };
typedef struct { const char *title; uint8_t grp, perform, part; uint16_t k[8]; } page_t;
enum { PG_HOME, PG_HOMEFX, PG_MACRO, PG_ALL, PG_SCENE, PG_CHOP, PG_WANDER, PG_SOUND, PG_FILTER, PG_MORE, PG_BSIDE,
       PG_PATTERN, PG_STEPS, PG_SONG, PG_CHORDS, PG_FX1, PG_FX2, NPAGE };
static const page_t PAGES[NPAGE] = {
    {"PERFORM", GR_HOME, 1, 0, {S_SG(SG_REVERB), S_SG(SG_DELAY), S_SG(SG_ECHO), S_SG(SG_GLITCH),
                                S_SG(SG_LENGTH), S_SG(SG_MORPH), S_SG(SG_CHORDS), S_SG(SG_GENRE)}},
    {"PERFORM FX", GR_HOME, 1, 0, {S_SG(SG_FILTER), S_SG(SG_PUMP), S_SG(SG_RUMBLE), S_SG(SG_DRIVE),
                                   S_SG(SG_COMB), S_SG(SG_PHASER), S_SG(SG_FLANGER), S_SG(SG_CRUSH)}},
    {"MACROS", GR_HOME, 1, 1, {S_PP(PP_M1), S_PP(PP_M2), S_PP(PP_M3), S_PP(PP_M4),
                               S_SG(SG_SCENE), S_PP(PP_LEVEL), S_PP(PP_PITCH), S_PP(PP_MUTATE)}},
    {"ALL PARTS", GR_HOME, 1, 0, {S_X(X_ALL1), S_X(X_ALL2), S_X(X_ALL3), S_X(X_ALL4),
                                  S_SG(SG_SCENE), S_SG(SG_LENGTH), S_SG(SG_MORPH), S_SG(SG_FILTER)}},
    {"SCENE", GR_HOME, 1, 0, {S_SG(SG_SCENE), S_SG(SG_MORPH), S_SG(SG_FILTER), S_SG(SG_LENGTH),
                              S_SG(SG_WAND), S_SG(SG_DELAY), S_SG(SG_GLITCH), S_SG(SG_PUMP)}},
    {"CHOP", GR_LFO, 1, 0, {S_SG(SG_CHOP), S_SG(SG_DENS), S_SG(SG_FXDENS), S_SG(SG_SPEED),
                            S_SG(SG_SLICE), S_SG(SG_CHSEED), S_SG(SG_GLITCH), S_SG(SG_SWING)}},
    {"WANDER", GR_LFO, 1, 0, {S_SG(SG_WAND), S_SG(SG_WSPEED), S_SG(SG_W1), S_SG(SG_W2),
                              S_SG(SG_W3), S_SG(SG_W4), S_SG(SG_SCENE), S_SG(SG_MORPH)}},
    {"SOUND", GR_ENV, 0, 1, {S_PP(PP_MODEL), S_PP(PP_COLOR), S_PP(PP_SHAPE), S_PP(PP_SWEEP),
                             S_PP(PP_CONTOUR), S_PP(PP_PITCH), S_PP(PP_DECAY), S_PP(PP_ATTACK)}},
    {"FILTER", GR_ENV, 0, 1, {S_PP(PP_CUT), S_PP(PP_RES), S_PP(PP_ENV), S_PP(PP_DRIVE),
                              S_PP(PP_LEVEL), S_PP(PP_PAN), S_PP(PP_VERB), S_PP(PP_ECHO)}},
    {"MORE", GR_ENV, 0, 1, {S_PP(PP_GLIDE), S_PP(PP_OCT), S_PP(PP_CRUSH), S_PP(PP_GATE),
                            S_PP(PP_M1), S_PP(PP_M2), S_PP(PP_M3), S_PP(PP_M4)}},
    {"B SIDE", GR_ENV, 0, 1, {S_PP(PP_BCOLOR), S_PP(PP_BSHAPE), S_PP(PP_BSWEEP), S_PP(PP_BCONTOUR),
                              S_PP(PP_BPITCH), S_PP(PP_BDECAY), S_SG(SG_MORPH), S_X(X_LOCKMODE)}},
    {"PATTERN", GR_SEQ, 0, 1, {S_PP(PP_LEN), S_PP(PP_DIR), S_PP(PP_RATE), S_PP(PP_HEADS),
                               S_PP(PP_SPD2), S_PP(PP_SPD3), S_PP(PP_SHIFT), S_X(X_LOCKMODE)}},   /* MUTATE: on MACROS; GATE: on MORE */
    {"STEPS", GR_SEQ, 0, 1, {S_X(X_STEP), S_X(X_SNOTE), S_X(X_SVEL), S_X(X_SRAT),
                             S_X(X_SSLIDE), S_X(X_STIE), S_X(X_SCHANCE), S_X(X_SLOCKS)}},
    {"SONG", GR_SEQ, 0, 0, {S_SG(SG_BPM), S_SG(SG_SWING), S_SG(SG_KEY), S_SG(SG_SCALE),
                            S_X(X_CLKIN), S_X(X_CLKOUT), S_SG(SG_MASTER), S_X(X_SONGMODE)}},
    {"CHORDS", GR_ARP, 0, 0, {S_X(X_CHORD), S_X(X_CROOT), S_X(X_CKIND), S_SG(SG_CHORDS),
                              S_SG(SG_CBARS), S_SG(SG_KEY), S_SG(SG_SCALE), S_SG(SG_GENRE)}},
    {"EFFECTS 1", GR_FX, 0, 0, {S_SG(SG_REVERB), S_SG(SG_SIZE), S_SG(SG_DAMP), S_SG(SG_DELAY),
                                S_SG(SG_DTIME), S_SG(SG_ECHO), S_SG(SG_FILTER), S_SG(SG_DRIVE)}},
    {"EFFECTS 2", GR_FX, 0, 0, {S_SG(SG_COMB), S_SG(SG_COMBFB), S_SG(SG_PHASER), S_SG(SG_PHRATE),
                                S_SG(SG_FLANGER), S_SG(SG_FLRATE), S_SG(SG_PUMP), S_SG(SG_RUMBLE)}},
};
static const uint8_t GR_BTN[NGR] = {B_HOME, B_LFO, B_ENV, B_SEQ, B_ARP, B_FX};

/* ------------------------------------------------------------ the store --- */
#define SET_MAGIC 0x31545350u          /* "PST1" */
typedef struct { uint32_t magic; int16_t slot; uint8_t part, clock_in, clock_out, rsv[3]; } settings_t;
static settings_t set;
static uint8_t set_dirty, song_dirty, edited;
static uint32_t cur_saved_h;            /* the song in play as last kept (OBJ_CUR): unchanged, no write */
static uint32_t song_hash(const song_t *s)
{
    const uint8_t *b = (const uint8_t *)s;
    uint32_t h = 2166136261u, i;
    for (i = 0; i < sizeof *s; i++) h = (h ^ b[i]) * 16777619u;
    return h | 1u;
}
#define NUSER 28                       /* 0.3.5: 28 (16 before) */
static uint32_t user_used;             /* bit i: user slot i holds a song */
static uint32_t song_obj(int i) { return i < 16 ? OBJ_SONG0 + (uint32_t)i : OBJ_SONG16 + (uint32_t)(i - 16); }
static char user_name[NUSER][12];
/* the sound library (0.3.3): a part's sound (everything but its pattern settings) with a name, in two banks of
 * 32 (one store object each). A sound goes on any part, as the MODEL knob already lets any model play on any part. */
#define NSNDB 32
#define NSNDK 4                         /* banks: 0.3.5 four (two before), 128 sounds */
#define NSND (NSNDK * NSNDB)
static uint32_t snd_obj(int b) { return b < 2 ? OBJ_SND0 + (uint32_t)b : OBJ_SND2 + (uint32_t)(b - 2); }
#define SND_MAGIC 0x31444E53u           /* "SND1" */
typedef struct { char name[12]; uint8_t from, rsv; uint8_t pp[NPP]; uint8_t scp[NSCP]; } snd_t;
typedef struct { uint32_t magic; uint8_t npp, nscp, rsv[2]; snd_t s[NSNDB]; } sndbank_t;
static char snd_name[NSND][12];         /* "" an empty place */
typedef char snd_fits[sizeof(sndbank_t) <= sizeof(song_t) && sizeof(sndbank_t) <= PLAT_STORE_MAX ? 1 : -1];
static int snd_count(void) { int i, n = 0; for (i = 0; i < NSND; i++) n += snd_name[i][0] != 0; return n; }
static int cur_slot;                   /* 0..NFACT-1 factory, NFACT.. user; -1 a new song */
static int last_slot;                  /* the last song slot loaded or saved: PRESET goes on from it after a new song */
static int cur_slot_get(void) { return cur_slot; }
static song_t tmp_song, undo_song;     /* a song being made or read; the one before the last big change */
static uint8_t undo_ok;
static int undo_slot;

static void settings_defaults(void)
{
    memset(&set, 0, sizeof set);
    set.magic = SET_MAGIC;
    set.clock_in = 1;
}
static void settings_save(void)
{
    /* 0.3.3: kept as 0x2000 + a factory song, 0x4000 + a user slot, so more factory songs move nothing
     * (before, plain numbers: 0..63 factory, 64.. user) */
    set.slot = (int16_t)(cur_slot < 0 ? -1 : cur_slot < NFACT ? 0x2000 + cur_slot : 0x4000 + cur_slot - NFACT);
    if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0) set_dirty = 0;
}
static void users_scan(void)
{
    int i;
    user_used = 0;
    for (i = 0; i < NUSER; i++) {
        uint8_t h[16];
        memset(user_name[i], 0, 12);
        uint32_t m;
        int sz = plat_store_size(song_obj(i));
        if (plat_store_head(song_obj(i), h, 16) != 16) continue;
        m = h[0] | h[1] << 8 | h[2] << 16 | (uint32_t)h[3] << 24;
        if ((m == SONG_MAGIC && sz == (int)sizeof(song_t)) || (m == SONG_MAGIC_V2 && sz == (int)sizeof(song_v2_t))) {
            user_used |= 1u << i;
            memcpy(user_name[i], h + 4, 11);
        }
    }
}
/* a saved song into tmp_song: this version's, or one from 0.1 to 0.3.2 made this version's (1 read, 0 none) */
static int song_read(uint32_t obj)
{
    int sz = plat_store_size(obj);
    if (sz == (int)sizeof(song_v2_t)) {
        if (plat_store_load(obj, &tmp_song, sizeof(song_v2_t)) != (int)sizeof(song_v2_t) || tmp_song.magic != SONG_MAGIC_V2) return 0;
        song_from_v2(&tmp_song);
        return 1;
    }
    return plat_store_load(obj, &tmp_song, sizeof tmp_song) == (int)sizeof tmp_song;
}
/* a sound bank into tmp_song's room (it is only scratch while the UI loads or saves): 1 read, 0 empty */
static sndbank_t *snd_bank(int b)
{
    sndbank_t *k = (sndbank_t *)(void *)&tmp_song;
    if (plat_store_load(snd_obj(b), k, sizeof *k) != (int)sizeof *k || k->magic != SND_MAGIC
        || k->npp != NPP || k->nscp != NSCP) {
        memset(k, 0, sizeof *k);
        k->magic = SND_MAGIC; k->npp = NPP; k->nscp = NSCP;
    }
    return k;
}
static void snd_scan(void)
{
    int b, i;
    for (b = 0; b < NSNDK; b++) {
        sndbank_t *k = snd_bank(b);
        for (i = 0; i < NSNDB; i++) { memcpy(snd_name[b * NSNDB + i], k->s[i].name, 12); snd_name[b * NSNDB + i][11] = 0; }
    }
}
static int song_ok(const song_t *s)
{
    int i;
    if (s->magic != SONG_MAGIC) return 0;
    for (i = 0; i < NSG; i++) if (s->sg[i] > (uint8_t)SGI[i].hi && SGI[i].hi < 127) return 0;
    return 1;
}

/* a song name from a seed: two words */
static void seed_name(uint32_t seed, char *b)
{
    static const char *const A[16] = {"NEON", "IRON", "STEEL", "BLAST", "DUSK", "RUST", "VOLT", "NOVA", "FLINT",
                                      "EMBER", "STORM", "GHOST", "RIDGE", "TITAN", "COBRA", "DELTA"};
    static const char *const B[16] = {"RUN", "RAID", "DRIVE", "FRONT", "LINE", "RUSH", "HOWL", "CORE", "BURN",
                                      "MARCH", "ECHO", "BLITZ", "SURGE", "SHIFT", "PULSE", "SIREN"};
    char t[16];
    text_cpy(t, A[seed & 15u]);
    text_cat(t, " ");
    text_cat(t, B[(seed >> 4) & 15u]);
    memset(b, 0, 12);
    memcpy(b, t, text_len(t) > 11 ? 11 : text_len(t));
}

static void make_factory(int i, song_t *s)
{
    memset(s->name, 0, sizeof s->name);
    memcpy(s->name, FACT[i].name, text_len(FACT[i].name) > 11 ? 11 : text_len(FACT[i].name));
    gen_song(s, FACT[i].genre, FACT[i].seed);
}

static int cur_slot_get(void);
static void undo_keep(void) { memcpy(&undo_song, &eng_song, sizeof undo_song); undo_ok = 1; undo_slot = cur_slot_get(); }

static void song_take(const song_t *s)  /* a whole new song plays: its mutes and section as it was saved */
{
    eng_load(s);
    song_dirty = 1;
    edited = 0;
}

static int load_slot(int s)
{
    if (s < NFACT) make_factory(s, &tmp_song);
    else if (!(user_used >> (s - NFACT) & 1u) || !song_read(song_obj(s - NFACT))
             || !song_ok(&tmp_song)) return -1;
    tmp_song.sect &= 3;
    song_take(&tmp_song);
    cur_slot = last_slot = s;
    set_dirty = 1;
    return 0;
}

/* ------------------------------------------------------------------- UI --- */
static struct {
    int page, grp_last[NGR];
    int part;                          /* the part in focus */
    char msg[2][24];
    uint32_t msg_until;
    uint32_t keys, btn;
    uint32_t sel_t;
    uint8_t sel_used, row2, sel_hint;
    uint8_t redraw, saving, lockrec, pi_set, view2;
    int save_slot, save_cur;
    char save_name[12];
    int confirm;
    uint32_t confirm_until;
    uint32_t tap_t[4];
    int ntap;
    int last_load, load_hi_t, load_lo_t, shown_load;
    uint8_t vel[NKEYS];
    uint32_t key_t[NKEYS];
    uint8_t key_used[NKEYS];
    int pi_key;                        /* the white key holding the punch-in, -1 */
    uint32_t glo_t; uint8_t glo_used;
    uint8_t edit_used;
    uint8_t oct_used, nchain, chain[NSECT];
    uint8_t rec_hold;
    int held_step;                     /* the edit pages: the step a white key holds, -1 */
    int cursor;                        /* the STEPS page's step */
    int chord;                         /* the CHORDS page's chord */
    uint8_t solo, drop, shuffle, fill;
    uint32_t last_draw;
    int big_slot;                      /* the knob turned last, a moment */
    uint32_t big_until;
    int lock_note_step;                /* the step a turn just locked (the screen says so), -1 */
    uint32_t touch_t;                  /* the last key, button or knob touched (the autosave waits for 4 s of none) */
    uint8_t kb, kb_part, kb_octbtn;    /* PLAY mode (SEL+ARP): the keys play kb_part; an OCT press it took */
    int8_t kb_oct;                     /* its octave, -2..+2 */
    uint32_t kb_keys, kb_ign;          /* the keys sounding a note (let go: its note off), those that only picked a part */
    int8_t kb_note[NKEYS];
} ui;
static viz_lag_t lag;
static void live_turn(int k);          /* live.c: a knob turned (0..7 the page's, 8..11 EDIT's) */
static eng_watch_t W;
static viz_meter_t m_out[2];
static struct { uint8_t on; uint32_t t0; } intro;

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++) ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++) ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) { text_cat(t, " "); text_cat(t, ui.msg[1]); }
        ann_say(t, 0, ANN_NOW);
    }
}

static uint32_t rnd_state = 0x9E3779B9u;
static uint32_t rnd(void)
{
    rnd_state ^= rnd_state << 13; rnd_state ^= rnd_state >> 17; rnd_state ^= rnd_state << 5;
    return rnd_state;
}

static int cur_sect(void) { return eng_song.sect & 3; }
static int playing(void) { return eng_live.play; }
static int is_edit_page(void) { return !PAGES[ui.page].perform; }
static int part_page(void) { return PAGES[ui.page].part; }
static int knob_row2(void) { return ui.row2 || ui.sel_t != 0; }

/* where a scene setting sits in the scene lists, -1 not one */
static int scene_pp_i(int id) { int i; for (i = 0; i < NSCP; i++) if (SCENE_PP[i] == id) return i; return -1; }
static int scene_sg_i(int id) { int i; for (i = 0; i < NSCG; i++) if (SCENE_SG[i] == id) return i; return -1; }
static int editing_b(void) { return eng_song.sg[SG_SCENE] >= 64; }

/* the step a turn locks: a held step (the edit pages), or the step playing while locks record; -1 none */
static int lock_step(void)
{
    if (ui.held_step >= 0) return ui.held_step;
    if (ui.lockrec && playing() && W.played[ui.part] >= 0) return W.played[ui.part];
    return -1;
}

/* a slot's value now (what the knob shows) */
static int slot_get(int s)
{
    int id = S_ID(s), p = ui.part, v;
    step_t *st;
    switch (S_KIND(s)) {
    case 1: {
        int i = scene_sg_i(id);
        return i >= 0 && editing_b() && id != SG_SCENE ? eng_song.scg[i] : eng_song.sg[id];
    }
    case 2: {
        int ls = lock_step(), i;
        if (ls >= 0 && PP_LOCKABLE(id) && (v = lock_get(&eng_song, cur_sect(), p, ls, id)) >= 0) return v;
        i = scene_pp_i(id);
        return i >= 0 && editing_b() && ls < 0 ? eng_song.scp[p][i] : eng_song.pp[p][id];
    }
    case 3: break;
    default: return 0;
    }
    st = &eng_song.st[cur_sect()][p][ui.cursor & 31];
    switch (id) {
    case X_ALL1: case X_ALL2: case X_ALL3: case X_ALL4: {
        int k, sum = 0;
        for (k = 0; k < NPART; k++) sum += eng_song.pp[k][PP_M1 + id - X_ALL1];
        return (sum + NPART / 2) / NPART;
    }
    case X_LOCKMODE: return eng_song.slew >> p & 1;
    case X_STEP: return ui.cursor + 1;
    case X_SNOTE: return st->n;
    case X_SVEL: return st->f & SF_VEL;
    case X_SRAT: return ((st->f & SF_RAT) >> SF_RAT_SH) + 1;
    case X_SSLIDE: return (st->f & SF_SLIDE) != 0;
    case X_STIE: return (st->f & SF_TIE) != 0;
    case X_SCHANCE: return (st->f & SF_CHANCE) != 0;
    case X_SLOCKS: return lock_count(&eng_song, cur_sect(), p, ui.cursor);
    case X_CHORD: return ui.chord + 1;
    case X_CROOT: return eng_song.chord[ui.chord] & CH_DEG;
    case X_CKIND: return eng_song.chord[ui.chord] >> CH_KIND_SH & 3;
    case X_SONGMODE: return eng_live.song_mode;
    case X_CLKIN: return eng_live.clock_in;
    case X_CLKOUT: return eng_live.clock_out;
    }
    return 0;
}
static void slot_range(int s, int *lo, int *hi)
{
    int id = S_ID(s);
    *lo = 0; *hi = 127;
    if (S_KIND(s) == 1) { *lo = SGI[id].lo; *hi = SGI[id].hi; return; }
    if (S_KIND(s) == 2) { *lo = PPI[id].lo; *hi = PPI[id].hi; return; }
    switch (id) {
    case X_LOCKMODE: case X_SSLIDE: case X_STIE: case X_SCHANCE: case X_CLKIN: case X_CLKOUT: *hi = 1; break;
    case X_STEP: *lo = 1; *hi = NSTEP; break;
    case X_SNOTE: *lo = -24; *hi = 24; break;
    case X_SVEL: *hi = 3; break;
    case X_SRAT: *lo = 1; *hi = 4; break;
    case X_SLOCKS: *hi = 60; break;
    case X_CHORD: *lo = 1; *hi = NCHORD; break;
    case X_CROOT: *hi = 6; break;
    case X_CKIND: *hi = 3; break;
    case X_SONGMODE: *hi = 2; break;
    default: break;
    }
}
static const char *slot_name(int s)
{
    static const char *const XN[NX] = {"TONE ALL", "GRIT ALL", "DECAY ALL", "SPACE ALL", "LOCKS", "STEP", "NOTE",
                                       "LEVEL", "RATCHET", "SLIDE", "TIE", "CHANCE", "LOCKS", "CHORD", "ROOT", "KIND",
                                       "SONG MODE", "CLOCK IN", "CLOCK OUT"};
    int id = S_ID(s);
    if (!s) return "";
    if (S_KIND(s) == 1) return SGI[id].name;
    if (S_KIND(s) == 2) return PPI[id].name;
    if (id == X_SSLIDE && ui.part == PT_HATS) return "OPEN HAT";
    if (id == X_SNOTE && PART_IS_DRUM(ui.part)) return "VARIATION";
    return XN[id];
}
static void pct_text(int v, char *b) { int_text((v * 100 + 63) / 127, b); }
static void ab_text(int v, char *b)    /* a morph: A, B, or how far */
{
    if (v == 0) text_cpy(b, "A");
    else if (v >= 127) text_cpy(b, "B");
    else { text_cpy(b, "A>B "); pct_text(v, text_end(b)); }
}
static void slot_text(int s, int v, char *b)
{
    int id = S_ID(s);
    b[0] = 0;
    if (S_KIND(s) == 1) {
        switch (id) {
        case SG_BPM: int_text(v, b);   /* at double or half SPEED, say so: speedcore's 150 plays as 300 */
            if (eng_song.sg[SG_SPEED] != 1) text_cat(b, eng_song.sg[SG_SPEED] == 2 ? " X2" : " /2");
            return;
        case SG_CHORDS: case SG_CHSEED: int_text(v, b); return;
        case SG_SWING: int_text(v, b); text_cat(b, "%"); return;
        case SG_KEY: text_cpy(b, KEY_NAME[v % 12]); return;
        case SG_SCALE: text_cpy(b, SCALE_NAME[v & 7]); return;
        case SG_GENRE: text_cpy(b, GENRE_NAME[v % NGENRE]); return;
        case SG_CBARS: int_text(v, b); text_cat(b, v == 1 ? " BAR" : " BARS"); return;
        case SG_DTIME: text_cpy(b, DT_NAME[v & 7]); return;
        case SG_SPEED: text_cpy(b, SPEED_NAME[v % 3]); return;
        case SG_SLICE: text_cpy(b, SLICE_NAME[v % 3]); return;
        case SG_SCENE: case SG_MORPH: ab_text(v, b); return;
        case SG_FILTER:
            if (v < 61) { text_cpy(b, "LOW "); int_text((61 - v) * 100 / 61, text_end(b)); }
            else if (v > 67) { text_cpy(b, "HIGH "); int_text((v - 67) * 100 / 60, text_end(b)); }
            else text_cpy(b, "OPEN");
            return;
        default: pct_text(v, b); return;
        }
    }
    if (S_KIND(s) == 2) {
        switch (id) {
        case PP_MODEL: text_cpy(b, MODEL_NAME[v % NMODEL]); return;
        case PP_PITCH: case PP_BPITCH: sint_text(v - 64, b); return;
        case PP_PAN:
            if (v < 60) { text_cpy(b, "L "); int_text((64 - v) * 100 / 64, text_end(b)); }
            else if (v > 68) { text_cpy(b, "R "); int_text((v - 64) * 100 / 63, text_end(b)); }
            else text_cpy(b, "CENTER");
            return;
        case PP_OCT: sint_text(v - 2, b); return;
        case PP_DIR: text_cpy(b, DIR_NAME[v % 5]); return;
        case PP_RATE: text_cpy(b, RATE_NAME[v % 9]); return;
        case PP_SPD2: case PP_SPD3: text_cpy(b, SPD_NAME[v % 9]); return;
        case PP_LEN: case PP_HEADS: case PP_SHIFT: int_text(v, b); return;
        case PP_GATE: int_text(v * 100 / 64, b); text_cat(b, "%"); return;
        case PP_M1: case PP_M2: case PP_M3: case PP_M4: sint_text((v - 64) * 50 / 63, b); return;
        default: pct_text(v, b); return;
        }
    }
    switch (id) {
    case X_ALL1: case X_ALL2: case X_ALL3: case X_ALL4: sint_text((v - 64) * 50 / 63, b); return;
    case X_LOCKMODE: text_cpy(b, v ? "SLEWED" : "STEPPED"); return;
    case X_SNOTE: sint_text(v, b); return;
    case X_SVEL: text_cpy(b, VEL_NAME[v & 3]); return;
    case X_SRAT: int_text(v, b); text_cat(b, v == 1 ? " HIT" : " HITS"); return;
    case X_SSLIDE: case X_STIE: case X_CLKIN: case X_CLKOUT: text_cpy(b, v ? "ON" : "OFF"); return;
    case X_SCHANCE: text_cpy(b, v ? "HALF" : "ALWAYS"); return;
    case X_CROOT: text_cpy(b, ROMAN[v % 7]); return;
    case X_CKIND: text_cpy(b, KIND_NAME[v & 3]); return;
    case X_SONGMODE: text_cpy(b, v == 1 ? "RECORDING" : v == 2 ? "SONG" : "LOOP"); return;
    default: int_text(v, b); return;
    }
}

static void bump(void) { edited = 1; song_dirty = 1; }

/* a knob turned: the slot moves by d (a lock, scene B, or the setting itself) */
static void slot_change(int s, int d)
{
    int id = S_ID(s), lo, hi, v, nv, p = ui.part;
    char t[24];
    if (!s || !d) return;
    slot_range(s, &lo, &hi);
    v = slot_get(s);
    nv = v + d;
    if (nv < lo) nv = lo;
    if (nv > hi) nv = hi;
    ui.big_slot = s; ui.big_until = plat_ms() + 900u;
    viz_lag_input(&lag);
    if (S_KIND(s) == 2) {
        int ls = lock_step();
        if (ls >= 0 && PP_LOCKABLE(id)) {
            if (lock_set(&eng_song, cur_sect(), p, ls, id, nv) < 0) { app_say("LOCKS", "FULL"); return; }
            if (ui.held_step >= 0) ui.key_used[WHITE[ls & 15]] = 1;
            ui.lock_note_step = ls;
            bump();
            return;
        }
        if (nv == v) return;
        {
            int i = scene_pp_i(id);
            if (i >= 0 && editing_b()) eng_song.scp[p][i] = (uint8_t)nv;
            else eng_song.pp[p][id] = (uint8_t)nv;
        }
        if (id == PP_MODEL && !playing()) eng_audition(p, 100);
        if (id == PP_MODEL || id == PP_LEN) ui.redraw = 1;
    } else if (S_KIND(s) == 1) {
        int i = scene_sg_i(id);
        if (nv == v) return;
        if (i >= 0 && editing_b() && id != SG_SCENE) eng_song.scg[i] = (uint8_t)nv;
        else eng_song.sg[id] = (uint8_t)nv;
        if (id == SG_SCENE && (v >= 64) != (nv >= 64)) app_say("KNOBS NOW EDIT", nv >= 64 ? "SCENE B" : "SCENE A");
    } else {
        step_t *st = &eng_song.st[cur_sect()][p][ui.cursor & 31];
        if (nv == v && id != X_SLOCKS) return;
        switch (id) {
        case X_ALL1: case X_ALL2: case X_ALL3: case X_ALL4: {
            int k, m = PP_M1 + id - X_ALL1;
            for (k = 0; k < NPART; k++) {
                int x = eng_song.pp[k][m] + (nv - v);
                eng_song.pp[k][m] = (uint8_t)(x < 0 ? 0 : x > 127 ? 127 : x);
            }
            break;
        }
        case X_LOCKMODE: eng_song.slew = (uint8_t)(nv ? eng_song.slew | 1u << p : eng_song.slew & ~(1u << p)); break;
        case X_STEP: ui.cursor = nv - 1; ui.view2 = ui.cursor >= 16; break;
        case X_SNOTE: st->n = (int8_t)nv; if ((st->f & SF_VEL) == 0) st->f |= 2u; break;
        case X_SVEL: st->f = (uint8_t)((st->f & ~SF_VEL) | (unsigned)nv); break;
        case X_SRAT: st->f = (uint8_t)((st->f & ~SF_RAT) | (unsigned)(nv - 1) << SF_RAT_SH); break;
        case X_SSLIDE: st->f = (uint8_t)(nv ? st->f | SF_SLIDE : st->f & ~SF_SLIDE); break;
        case X_STIE: st->f = (uint8_t)(nv ? st->f | SF_TIE : st->f & ~SF_TIE); break;
        case X_SCHANCE: st->f = (uint8_t)(nv ? st->f | SF_CHANCE : st->f & ~SF_CHANCE); break;
        case X_SLOCKS:
            if (d < 0) {
                if (v > 0) { lock_clear(&eng_song, cur_sect(), p, ui.cursor); app_say("STEP LOCKS", "CLEARED"); }
                else if (ui.confirm == 100 && plat_ms() < ui.confirm_until) {
                    lock_clear(&eng_song, cur_sect(), p, -1); ui.confirm = 0;
                    app_say("ALL LOCKS", "CLEARED");
                } else if (lock_count(&eng_song, cur_sect(), p, -1)) {
                    ui.confirm = 100; ui.confirm_until = plat_ms() + 2000u;
                    app_say("CLEAR ALL LOCKS?", "TURN AGAIN");
                }
            }
            break;
        case X_CHORD: ui.chord = nv - 1; break;
        case X_CROOT: eng_song.chord[ui.chord] = (uint8_t)((eng_song.chord[ui.chord] & ~CH_DEG) | (unsigned)nv); break;
        case X_CKIND: eng_song.chord[ui.chord] = (uint8_t)((eng_song.chord[ui.chord] & CH_DEG) | (unsigned)nv << CH_KIND_SH); break;
        case X_SONGMODE: eng_live.song_mode = (uint8_t)(nv == 1 ? (v == 0 ? 2 : 0) : nv); break;   /* (RECORDING: REC) */
        case X_CLKIN: eng_live.clock_in = (uint8_t)nv; set.clock_in = (uint8_t)nv; set_dirty = 1; return;
        case X_CLKOUT: eng_live.clock_out = (uint8_t)nv; set.clock_out = (uint8_t)nv; set_dirty = 1; return;
        }
    }
    bump();
    if (ann_on()) { slot_text(s, slot_get(s), t); ann_say(slot_name(s), t, ANN_NOW); }
}

static int accel(int s, int e)
{
    int lo, hi;
    slot_range(s, &lo, &hi);
    if (hi - lo >= 60 && (e >= 2 || e <= -2)) return e * 3;
    return e;
}

/* ------------------------------------------------------------ navigation --- */
static int page_skip(int pg)            /* a page the part in focus has no use for */
{
    return (pg == PG_BSIDE && !PART_IS_DRUM(ui.part)) || pg == PG_HOMEFX;
}
static void goto_page(int pg)
{
    pg = ((pg % NPAGE) + NPAGE) % NPAGE;
    ui.page = pg;
    ui.grp_last[PAGES[pg].grp] = pg;
    ui.redraw = 1;
    ui.big_until = 0;
    ui.held_step = -1;
    if (ann_on()) ann_say(PAGES[pg].title, 0, ANN_NOW);
}
static void page_step(int d)
{
    int pg = ui.page, n = NPAGE;
    do pg = ((pg + d) % NPAGE + NPAGE) % NPAGE; while (page_skip(pg) && --n);
    goto_page(pg);
}
static void group_press(int g)
{
    int pg;
    if (PAGES[ui.page].grp != g) { goto_page(ui.grp_last[g]); return; }
    if (ui.page == PG_HOMEFX) { goto_page(PG_MACRO); return; }
    pg = ui.page;
    do {
        pg = (pg + 1) % NPAGE;
        if (PAGES[pg].grp != g) for (pg = 0; PAGES[pg].grp != g; pg++) ;
    } while (page_skip(pg) && pg != ui.page);
    goto_page(pg);
}
static void focus_part(int p)
{
    ui.part = p;
    set.part = (uint8_t)p;
    set_dirty = 1;
    if (ui.page == PG_BSIDE && !PART_IS_DRUM(p)) goto_page(PG_SOUND);
    ui.redraw = 1;
    app_say("PART", PART_NAME[p]);
}

/* ------------------------------------------------------- the big actions --- */
static void new_song(void)
{
    uint32_t seed = rnd() % 100000u + 1u;
    int genre = eng_song.sg[SG_GENRE] % NGENRE, bpm = eng_song.sg[SG_BPM];
    undo_keep();
    seed_name(seed, tmp_song.name);
    gen_song(&tmp_song, genre, seed);
    if (playing()) tmp_song.sg[SG_BPM] = (uint8_t)bpm;   /* (playing: the tempo stays, the music changes) */
    tmp_song.sect = (uint8_t)cur_sect();
    song_take(&tmp_song);
    cur_slot = -1;
    app_say("NEW SONG", GENRE_NAME[genre]);
}
static void regen_part(int p)
{
    undo_keep();
    gen_regen_part(&eng_song, p, rnd());
    bump();
    app_say("NEW PART", PART_NAME[p]);
}
static void random_sound(int p)            /* a new sound for the part, its pattern and play settings kept */
{
    uint8_t keep[NPP];
    grng_t r;
    int i;
    undo_keep();
    memcpy(keep, eng_song.pp[p], sizeof keep);
    r.s = rnd();
    gen_sound(&eng_song, p, eng_song.sg[SG_GENRE] % NGENRE, &r);
    for (i = PP_LEN; i <= PP_SPD3; i++) eng_song.pp[p][i] = keep[i];
    eng_song.pp[p][PP_LEVEL] = keep[PP_LEVEL];
    eng_song.pp[p][PP_PAN] = keep[PP_PAN];
    for (i = 0; i < NSCP; i++) eng_song.scp[p][i] = eng_song.pp[p][SCENE_PP[i]];
    bump();
    if (!playing()) eng_audition(p, 100);
    app_say("NEW SOUND", PART_NAME[p]);
}
static void new_pattern(int p)
{
    undo_keep();
    gen_part(&eng_song, p, eng_song.sg[SG_GENRE] % NGENRE, rnd(), 0);
    bump();
    app_say("NEW PATTERN", PART_NAME[p]);
}
static void undo(void)
{
    if (!undo_ok) { app_say("NOTHING", "TO UNDO"); return; }
    memcpy(&tmp_song, &undo_song, sizeof tmp_song);
    memcpy(&undo_song, &eng_song, sizeof undo_song);   /* (undo again: back to what was undone) */
    tmp_song.sect = (uint8_t)cur_sect();
    song_take(&tmp_song);
    { int was = cur_slot; cur_slot = undo_slot; undo_slot = was; }
    edited = 1;
    app_say("UNDO", "");
}

/* the sounds (the SOUND pages' PRESET): the part's sound from each factory song, then the library's (U01..U64) */
#define PP_IS_SOUND(k) ((k) < PP_LEN || (k) >= PP_CRUSH)
static int16_t browse_i[NPART];
/* a slot's number: two digits, three from 100 (0.3.5: sounds U100..U128) */
static void two_digits(char *e, int n)
{
    if (n >= 100) { *e++ = (char)('0' + n / 100); n %= 100; }
    e[0] = (char)('0' + n / 10); e[1] = (char)('0' + n % 10); e[2] = 0;
}
static void browse_sound(int d)
{
    int p = ui.part, i = browse_i[p], k, n = NFACT + NSND, tries = 0;
    char t[24];
    do i = ((i + d) % n + n) % n;       /* the library's empty places skipped */
    while (i >= NFACT && !snd_name[i - NFACT][0] && ++tries < n);
    browse_i[p] = (int16_t)i;
    text_cpy(t, PART_NAME[p]);
    if (i < NFACT) {
        make_factory(i, &tmp_song);
        for (k = 0; k < NPP; k++)
            if (PP_IS_SOUND(k)) eng_song.pp[p][k] = tmp_song.pp[p][k];
        memcpy(eng_song.scp[p], tmp_song.scp[p], sizeof eng_song.scp[p]);
        text_cat(t, " SOUND ");              /* "KICK SOUND 05" / its model: a sound, the song and style stay */
        two_digits(text_end(t), i + 1);
        app_say(t, MODEL_NAME[eng_song.pp[p][PP_MODEL] % NMODEL]);
    } else {
        int u = i - NFACT;
        const snd_t *sd = &snd_bank(u / NSNDB)->s[u % NSNDB];
        for (k = 0; k < NPP; k++)
            if (PP_IS_SOUND(k)) eng_song.pp[p][k] = sd->pp[k];
        memcpy(eng_song.scp[p], sd->scp, sizeof eng_song.scp[p]);
        text_cat(t, " U");                   /* "LEAD U03" / its name */
        two_digits(text_end(t), u + 1);
        app_say(t, snd_name[u]);
    }
    bump();
    if (!playing()) eng_audition(p, 100);
}
static void slot_code(int s, char *b)
{
    if (s < 0) { text_cpy(b, "NEW"); return; }
    b[0] = s < NFACT ? 'F' : 'U';
    two_digits(b + 1, s < NFACT ? s + 1 : s - NFACT + 1);
}
static void song_step(int d)
{
    int s = cur_slot < 0 ? last_slot : cur_slot, tries = NFACT + NUSER;
    char c[6];
    do {
        s += d > 0 ? 1 : -1;
        if (s >= NFACT + NUSER) s = 0;
        if (s < 0) s = NFACT + NUSER - 1;
    } while (s >= NFACT && !(user_used >> (s - NFACT) & 1u) && --tries);
    undo_keep();
    if (load_slot(s) == 0) { slot_code(s, c); app_say(c, eng_song.name); }
}

/* saving: PRESET picks the slot, K1 / K2 the name's letters, SAVE stores, any other button leaves */
static const char CHARS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+&#";
static void save_begin(void)
{
    int i;
    ui.saving = 1;
    ui.save_slot = cur_slot >= NFACT ? cur_slot - NFACT : 0;
    if (cur_slot < NFACT)
        for (i = 0; i < NUSER; i++) if (!(user_used >> i & 1u)) { ui.save_slot = i; break; }
    for (i = 0; i < 11; i++) ui.save_name[i] = ' ';
    for (i = 0; i < 11 && eng_song.name[i]; i++) ui.save_name[i] = eng_song.name[i];
    ui.save_name[11] = 0;
    ui.save_cur = 0;
    ui.redraw = 1;
    app_say("SAVE TO", "PRESET PICKS");
}
/* SEL+SAVE on a sound page: the part's sound into the library. PRESET picks the place, K1 / K2 the name. */
static void snd_save_begin(void)
{
    int i, p = ui.part, b = browse_i[p];
    ui.saving = 2;
    ui.save_slot = -1;
    if (b >= NFACT) ui.save_slot = b - NFACT;   /* a library sound loaded here: its own place */
    for (i = 0; i < NSND && ui.save_slot < 0; i++) if (!snd_name[i][0]) ui.save_slot = i;
    if (ui.save_slot < 0) ui.save_slot = 0;
    for (i = 0; i < 11; i++) ui.save_name[i] = ' ';
    if (b >= NFACT && snd_name[b - NFACT][0]) text_cpy(ui.save_name, snd_name[b - NFACT]);
    else { text_cpy(ui.save_name, MODEL_NAME[eng_song.pp[p][PP_MODEL] % NMODEL]); text_cat(ui.save_name, " "); text_cat(ui.save_name, PART_NAME[p]); }
    for (i = 0; i < 11; i++) if (!ui.save_name[i]) { for (; i < 11; i++) ui.save_name[i] = ' '; }
    ui.save_name[11] = 0;
    ui.save_cur = 0;
    ui.redraw = 1;
    app_say("SAVE SOUND", "SAVE AGAIN KEEPS IT");
}
static void snd_save_commit(void)
{
    int i, end = 10, p = ui.part, u = ui.save_slot;
    sndbank_t *k = snd_bank(u / NSNDB);
    snd_t *sd = &k->s[u % NSNDB];
    char c[12];
    ui.saving = 0;
    while (end >= 0 && ui.save_name[end] == ' ') end--;
    memset(sd, 0, sizeof *sd);
    for (i = 0; i <= end; i++) sd->name[i] = ui.save_name[i];
    if (!sd->name[0]) text_cpy(sd->name, "SOUND");
    sd->from = (uint8_t)p;
    memcpy(sd->pp, eng_song.pp[p], NPP);
    memcpy(sd->scp, eng_song.scp[p], NSCP);
    if (plat_store_save(snd_obj(u / NSNDB), k, sizeof *k) == 0) {
        memcpy(snd_name[u], sd->name, 12);
        browse_i[p] = (int16_t)(NFACT + u);
        text_cpy(c, "SOUND U");
        two_digits(text_end(c), u + 1);
        app_say("SAVED", c);
    } else app_say("SAVE", "FAILED");
}
static void save_commit(void)
{
    int i, end = 10;
    char c[6];
    while (end >= 0 && ui.save_name[end] == ' ') end--;
    memset(eng_song.name, 0, sizeof eng_song.name);
    for (i = 0; i <= end; i++) eng_song.name[i] = ui.save_name[i];
    if (!eng_song.name[0]) text_cpy(eng_song.name, "SONG");
    ui.saving = 0;
    memcpy(&tmp_song, &eng_song, sizeof tmp_song);
    if (plat_store_save(song_obj(ui.save_slot), &tmp_song, sizeof tmp_song) == 0) {
        user_used |= 1u << ui.save_slot;
        memcpy(user_name[ui.save_slot], tmp_song.name, 12);
        cur_slot = last_slot = NFACT + ui.save_slot;
        edited = 0;
        settings_save();
        slot_code(cur_slot, c);
        app_say("SAVED", c);
    } else app_say("SAVE", "FAILED");
}
static void save_char(int d)
{
    int n = (int)sizeof CHARS - 1, i, c = 0;
    for (i = 0; i < n; i++) if (CHARS[i] == ui.save_name[ui.save_cur]) c = i;
    c = ((c + d) % n + n) % n;
    ui.save_name[ui.save_cur] = CHARS[c];
    ui.redraw = 1;
}

/* EDIT held: every part's decay, pitch, crush and cutoff at once; SAVE keeps them */
static int8_t *edit_knob(int k)
{
    return k == 0 ? &eng_live.g_dec : k == 1 ? &eng_live.g_pitch : k == 2 ? &eng_live.g_crush : &eng_live.g_cut;
}
static const char *const EDIT_NAME[4] = {"ALL DECAY", "ALL PITCH", "ALL CRUSH", "DJ FILTER"};
static void edit_text(int kk, char *t)    /* what an EDIT knob reads: -50..+50; the DJ filter LOW 50, OFF, HIGH 50 */
{
    int g = *edit_knob(kk);
    if (kk == 3) {   /* the DJ filter: -50 low pass, off in the middle, +50 high pass */
        int a = g * 50 / 63;
        const char *w = (g > -4 && g < 4) ? "OFF" : a < 0 ? "LOW " : "HIGH ";
        int i = 0;
        while (w[i]) { t[i] = w[i]; i++; }
        if (w[0] == 'O') t[i] = 0; else int_text(a < 0 ? -a : a, t + i);
    } else sint_text(g * 50 / 63, t);
}
static uint8_t c127(int v) { return (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v); }
static void edit_keep(void)
{
    int p;
    for (p = 0; p < NPART; p++) {
        uint8_t *q = eng_song.pp[p];
        q[PP_DECAY] = c127(q[PP_DECAY] + eng_live.g_dec * 6 / 10);
        q[PP_BDECAY] = c127(q[PP_BDECAY] + eng_live.g_dec * 6 / 10);
        q[PP_PITCH] = c127(q[PP_PITCH] + eng_live.g_pitch * 12 / 64);
        q[PP_BPITCH] = c127(q[PP_BPITCH] + eng_live.g_pitch * 12 / 64);
        if (eng_live.g_crush > 0) q[PP_CRUSH] = c127(q[PP_CRUSH] + eng_live.g_crush * 2);
    }
    eng_song.sg[SG_FILTER] = c127(eng_song.sg[SG_FILTER] + eng_live.g_cut);   /* the DJ filter stays where it was */
    eng_live.g_dec = eng_live.g_pitch = eng_live.g_crush = eng_live.g_cut = 0;
    bump();
    app_say("KEPT", "ALL PARTS");
}

/* the wander: four dots drifting; each moves two settings (WANDER page) */
static float wd_x[4], wd_y[4], wd_ph;
static void wander_tick(float dt)
{
    int i;
    float amt = (float)eng_song.sg[SG_WAND] * (1.0f / 127.0f), spd = 0.05f + (float)eng_song.sg[SG_WSPEED] * (1.0f / 127.0f) * 1.2f;
    wd_ph += dt * spd;
    if (wd_ph > 1000.0f) wd_ph -= 1000.0f;
    for (i = 0; i < 4; i++) {
        float a = (float)i * 1.7f, rng = (float)eng_song.sg[SG_W1 + i] * (1.0f / 127.0f);
        float x = 0.6f * fm_sinf(wd_ph * (0.9f + 0.23f * (float)i) + a) + 0.4f * fm_sinf(wd_ph * (2.1f + 0.31f * (float)i) + 2.0f * a);
        float y = 0.6f * fm_sinf(wd_ph * (0.7f + 0.17f * (float)i) + 3.0f * a) + 0.4f * fm_sinf(wd_ph * (1.9f + 0.29f * (float)i) + a);
        wd_x[i] = x * rng * amt; wd_y[i] = y * rng * amt;
        eng_live.w_off[2 * i] = (int8_t)(wd_x[i] * 63.0f);
        eng_live.w_off[2 * i + 1] = (int8_t)(wd_y[i] * 63.0f);
    }
}
static void wander_keep(void)
{
    int8_t *w = eng_live.w_off;
    uint8_t *L = eng_song.pp[PT_LEAD], *B = eng_song.pp[PT_BASS];
    L[PP_CUT] = c127(L[PP_CUT] + w[0] * 6 / 10);
    L[PP_COLOR] = c127(L[PP_COLOR] + w[1]);
    B[PP_CUT] = c127(B[PP_CUT] + w[2] * 6 / 10);
    B[PP_SHAPE] = c127(B[PP_SHAPE] + w[3]);
    eng_song.sg[SG_MORPH] = c127(eng_song.sg[SG_MORPH] + w[4]);
    eng_song.sg[SG_LENGTH] = c127(eng_song.sg[SG_LENGTH] + w[5]);
    eng_song.sg[SG_REVERB] = c127(eng_song.sg[SG_REVERB] + w[6]);
    eng_song.sg[SG_DELAY] = c127(eng_song.sg[SG_DELAY] + w[7]);
    eng_song.sg[SG_WAND] = 0;
    memset(eng_live.w_off, 0, sizeof eng_live.w_off);
    bump();
    app_say("WANDER", "KEPT");
}
static void scene_copy_ab(void)
{
    int p, i;
    for (p = 0; p < NPART; p++) for (i = 0; i < NSCP; i++) eng_song.scp[p][i] = eng_song.pp[p][SCENE_PP[i]];
    for (i = 0; i < NSCG; i++) eng_song.scg[i] = eng_song.sg[SCENE_SG[i]];
    bump();
    app_say("SCENE B", "= SCENE A");
}

static void tap_tempo(void)
{
    uint32_t now = plat_ms();
    if (ui.ntap && now - ui.tap_t[(ui.ntap - 1) & 3] > 2000u) ui.ntap = 0;
    ui.tap_t[ui.ntap & 3] = now;
    ui.ntap++;
    if (ui.ntap >= 2) {
        int n = ui.ntap > 4 ? 4 : ui.ntap, bpm;
        uint32_t span = now - ui.tap_t[(ui.ntap - n) & 3];
        char t[8];
        bpm = (int)(60000u * (uint32_t)(n - 1) / (span ? span : 1u));
        bpm = bpm < SGI[SG_BPM].lo ? SGI[SG_BPM].lo : bpm > SGI[SG_BPM].hi ? SGI[SG_BPM].hi : bpm;
        eng_song.sg[SG_BPM] = (uint8_t)bpm;
        bump();
        int_text(bpm, t);
        app_say("TAP TEMPO", t);
    } else app_say("TAP TEMPO", "TAP AGAIN");
}

static void transport(void)
{
    eng_live.play = (uint8_t)!eng_live.play;
    if (!eng_live.play && eng_live.song_mode == 1) {
        char t[16];
        eng_live.song_mode = 0;
        int_text(eng_song.narr, t);
        text_cat(t, " BARS");
        app_say("SONG RECORDED", t);
    } else app_say(eng_live.play ? "PLAY" : "STOP", "");
}

/* a step on the edit pages: off <-> a hit */
static void step_toggle(int i)
{
    step_t *st = &eng_song.st[cur_sect()][ui.part][i & 31];
    if (st->f & SF_VEL) st->f = (uint8_t)(st->f & ~SF_VEL);
    else st->f = (uint8_t)((st->f & ~SF_VEL) | 2u);
    bump();
}

/* sections: OCT- held, white keys 1-4 pick the next (a chain when more than one), 5-8 copy this one there */
static const char SECT_L[4] = {'A', 'B', 'C', 'D'};
static void sect_copy(int to)
{
    int from = cur_sect(), i;
    char t[16];
    if (to == from) return;
    memcpy(eng_song.st[to], eng_song.st[from], sizeof eng_song.st[to]);
    for (i = 0; i < NPART; i++) lock_clear(&eng_song, to, i, -1);
    for (i = 0; i < NLOCK; i++) {
        uint32_t l = eng_song.lock[i];
        if (l && LK_SECT(l) == from) lock_set(&eng_song, to, LK_PART(l), LK_STEP(l), LK_PP(l), LK_VAL(l));
    }
    bump();
    text_cpy(t, "COPIED TO ");
    t[10] = SECT_L[to]; t[11] = 0;
    app_say("SECTION", t);
}
static void sect_want(int s)
{
    char t[2] = {SECT_L[s & 3], 0};
    eng_live.want_sect = (uint8_t)(s & 3);
    app_say(playing() ? "NEXT BAR" : "SECTION", t);
}
static void sect_key(int wi)
{
    ui.oct_used = 1;
    if (wi < 4) {
        if (ui.nchain < NSECT) ui.chain[ui.nchain++] = (uint8_t)wi;
        sect_want(wi);
    } else if (wi < 8) sect_copy(wi - 4);
}
static void sect_release(void)
{
    int i;
    if (ui.nchain >= 2) {
        char t[16];
        int n = 0;
        for (i = 0; i < NSECT; i++) eng_song.chain[i] = i < ui.nchain ? ui.chain[i] : 0xFF;
        for (i = 0; i < ui.nchain; i++) { if (i) t[n++] = '>'; t[n++] = SECT_L[ui.chain[i] & 3]; }
        t[n] = 0;
        bump();
        app_say("CHAIN", t);
    } else if (ui.nchain == 1) {
        for (i = 0; i < NSECT; i++) eng_song.chain[i] = 0xFF;
        bump();
    }
    ui.nchain = 0;
}

static void song_rec_toggle(void)
{
    if (eng_live.song_mode == 1) {
        char t[16];
        eng_live.song_mode = 0;
        int_text(eng_song.narr, t);
        text_cat(t, " BARS");
        app_say("SONG RECORDED", t);
    } else {
        eng_song.narr = 0;
        eng_live.song_mode = 1;
        if (!playing()) eng_live.play = 1;
        bump();
        app_say("RECORDING", "THE SONG");
    }
}

/* PLAY mode: the keys as a keyboard. The white keys play the song's scale (its root moves to where the scale's
 * mode sits on the white keys: minor from the A key, major from C, dorian from D ...), the black keys the scale
 * note just below, so no key is out of key. */
static const uint8_t KB_ROOT_KEY[8] = {9, 2, 4, 9, 0, 7, 5, 11};
static int kb_root_key(void) { return KB_ROOT_KEY[eng_song.sg[SG_SCALE] & 7]; }
static int kb_note(int k)
{
    static const int8_t BASE[3] = {36, 48, 48};          /* BASS, LEAD (an octave below its steps), PAD */
    const int8_t *sc = eng_scale(eng_song.sg[SG_SCALE]);
    int p = ui.kb_part, d = k - kb_root_key(), o = d >= 0 ? d / 12 : -((11 - d) / 12), st = d - 12 * o, t = 0, i;
    for (i = 0; i < 7; i++) if (sc[i] <= st) t = sc[i];
    return BASE[p - PT_BASS] + 12 * (eng_song.pp[p][PP_OCT] - 2) + 12 * ui.kb_oct + eng_song.sg[SG_KEY] + 12 * o + t;
}
static void kb_text(char *t)
{
    text_cpy(t, "PLAY MODE: ");
    text_cat(t, PART_NAME[ui.kb_part]);
    if (ui.kb_oct) { text_cat(t, ui.kb_oct > 0 ? "  OCT +" : "  OCT -"); int_text(ui.kb_oct > 0 ? ui.kb_oct : -ui.kb_oct, text_end(t)); }
}
static void kb_toggle(void)
{
    ui.kb = (uint8_t)!ui.kb;
    if (ui.kb_part < PT_BASS || ui.kb_part > PT_PAD) ui.kb_part = PT_LEAD;
    ui.pi_key = -1;
    ui.shuffle = ui.drop = ui.fill = 0;
    app_say(ui.kb ? "PLAY MODE" : "PLAY MODE OFF", ui.kb ? "KEYS PLAY NOTES" : "KEYS: MUTES AND FX");
    ui.redraw = 1;
}

static void button(int k)
{
    int shift = ui.sel_t != 0, held_edit = (int)(ui.btn >> B_EDIT & 1u);
    if (shift) ui.sel_used = 1;
    if (ui.saving && k != B_SAVE && k != B_SEL) {
        ui.saving = 0;
        ui.redraw = 1;
        app_say("SAVE", "LEFT");
        return;
    }
    switch (k) {
    case B_HOME: group_press(GR_HOME); break;
    case B_FX:
        if (ui.page == PG_HOME) goto_page(PG_HOMEFX);
        else if (ui.page == PG_HOMEFX) goto_page(PG_HOME);
        else group_press(GR_FX);
        break;
    case B_LFO:
        if (shift) { eng_live.reroll++; app_say("CHOP", "NEW DICE"); }
        else group_press(GR_LFO);
        break;
    case B_ENV:
        if (shift) random_sound(ui.part); else group_press(GR_ENV);
        break;
    case B_SEQ:
        if (shift) new_pattern(ui.part); else group_press(GR_SEQ);
        break;
    case B_ARP: if (shift) kb_toggle(); else group_press(GR_ARP); break;
    case B_GLO: ui.glo_t = plat_ms(); ui.glo_used = (uint8_t)shift; if (shift) regen_part(ui.part); break;
    case B_EDIT: ui.edit_used = 0; app_say("EDIT HELD", "K1-K4: ALL PARTS"); break;
    case B_SAVE:
        if (held_edit) { edit_keep(); ui.edit_used = 1; }
        else if (ui.saving == 2) snd_save_commit();
        else if (ui.saving) save_commit();
        else if (shift && ui.page == PG_WANDER) wander_keep();
        else if (shift && (ui.page == PG_SCENE || PAGES[ui.page].k[0] == S_SG(SG_SCENE) || ui.page == PG_ALL)) scene_copy_ab();
        else if (shift && PAGES[ui.page].grp == GR_ENV) snd_save_begin();
        else if (shift) app_say("SEL+SAVE", "SCENE: A TO B");
        else save_begin();
        break;
    case B_PLAY: if (shift) tap_tempo(); else transport(); break;
    case B_REC:
        if (shift) {
            ui.lockrec = (uint8_t)!ui.lockrec;
            app_say("LOCK RECORD", ui.lockrec ? "ON: TURN KNOBS" : "OFF");
        } else if (ui.page == PG_SONG) song_rec_toggle();
        else { ui.rec_hold = 1; app_say("HATS", "ONLY"); }
        break;
    case B_OCTDN:
        if (ui.kb && !shift) {           /* PLAY mode: an octave down */
            ui.kb_octbtn = 1;
            if (ui.kb_oct > -2) ui.kb_oct--;
            app_say("OCTAVE", ui.kb_oct ? (ui.kb_oct > 0 ? (ui.kb_oct == 1 ? "+1" : "+2") : (ui.kb_oct == -1 ? "-1" : "-2")) : "0");
            break;
        }
        ui.oct_used = (uint8_t)shift;
        ui.nchain = 0;
        if (shift) { eng_song.sg[SG_KEY] = (uint8_t)((eng_song.sg[SG_KEY] + 11) % 12); bump(); app_say("KEY", KEY_NAME[eng_song.sg[SG_KEY]]); }
        break;
    case B_OCTUP:
        if (ui.kb && !shift) {           /* PLAY mode: an octave up */
            if (ui.kb_oct < 2) ui.kb_oct++;
            app_say("OCTAVE", ui.kb_oct ? (ui.kb_oct > 0 ? (ui.kb_oct == 1 ? "+1" : "+2") : (ui.kb_oct == -1 ? "-1" : "-2")) : "0");
        } else if (shift) { eng_song.sg[SG_KEY] = (uint8_t)((eng_song.sg[SG_KEY] + 1) % 12); bump(); app_say("KEY", KEY_NAME[eng_song.sg[SG_KEY]]); }
        else if (is_edit_page()) { ui.view2 = (uint8_t)!ui.view2; app_say("STEPS", ui.view2 ? "17-32" : "1-16"); }
        else { ui.pi_set = (uint8_t)!ui.pi_set; app_say("PUNCH-INS", ui.pi_set ? "SET B" : "SET A"); }
        break;
    }
}
static void button_up(int k)
{
    uint32_t now = plat_ms();
    switch (k) {
    case B_GLO:
        if (!ui.glo_used && now - ui.glo_t < 1000u) new_song();
        ui.glo_used = 0;
        break;
    case B_EDIT:
        if (eng_live.g_dec | eng_live.g_pitch | eng_live.g_crush | eng_live.g_cut) ui.redraw = 1;
        eng_live.g_dec = eng_live.g_pitch = eng_live.g_crush = eng_live.g_cut = 0;
        break;
    case B_REC: ui.rec_hold = 0; break;
    case B_OCTDN:
        if (ui.kb_octbtn) { ui.kb_octbtn = 0; break; }
        if (ui.oct_used) sect_release();
        else if (is_edit_page()) { ui.view2 = 0; app_say("STEPS", "1-16"); }
        else { ui.pi_set = 0; app_say("PUNCH-INS", "SET A"); }
        ui.oct_used = 0;
        break;
    }
}

/* the punch-in: the newest white key held */
static void pi_update(uint32_t keys)
{
    int k, best = -1;
    uint32_t bt = 0;
    for (k = 0; k < NKEYS; k++)
        if (KEY_W[k] >= 0 && (keys >> k & 1u) && ui.vel[k] && (best < 0 || ui.key_t[k] >= bt)) { best = k; bt = ui.key_t[k]; }
    ui.pi_key = best;
    if (best < 0) { eng_live.pi = 0; return; }
    eng_live.pi = (uint8_t)((ui.pi_set ? 17 : 1) + KEY_W[best]);
    {
        int pr = touch_pressure(best), v = ui.vel[best];
        eng_live.pi_vel = (uint8_t)(pr > v ? pr : v);
    }
}

static void key_down(int k, int v, int shift)
{
    int wi = KEY_W[k], bi = KEY_B[k], oct = (int)(ui.btn >> B_OCTDN & 1u), glo = (int)(ui.btn >> B_GLO & 1u);
    ui.key_t[k] = plat_ms();
    ui.key_used[k] = 0;
    if (shift) ui.sel_used = 1;
    if (ui.kb) {                         /* PLAY mode: a note; SEL + the BASS, LEAD or PAD key picks the part */
        ui.vel[k] = 0;
        ui.kb_keys |= 1u << k;
        if (shift && bi >= PT_BASS && bi <= PT_PAD) {
            ui.kb_ign |= 1u << k;
            if (bi != ui.kb_part) { ui.kb_part = (uint8_t)bi; app_say("KEYS PLAY", PART_NAME[bi]); }
            return;
        }
        ui.kb_note[k] = (int8_t)kb_note(k);
        eng_key(ui.kb_note[k], v ? v : 100);
        return;
    }
    if (wi >= 0) {
        if (oct) { sect_key(wi); ui.vel[k] = 0; return; }
        if (is_edit_page()) {
            int st = wi + (ui.view2 ? 16 : 0);
            ui.held_step = st;
            ui.vel[k] = 0;
            if (ui.page == PG_STEPS) { ui.cursor = st; ui.key_used[k] = 1; }
            return;
        }
        ui.vel[k] = (uint8_t)(v ? v : 100);
        return;
    }
    if (bi < 0) return;
    if (bi < NPART) {
        if (glo) { regen_part(bi); ui.glo_used = 1; return; }
        if (is_edit_page()) {
            if (shift) { eng_song.mutes ^= (uint8_t)(1u << bi); bump(); }
            else { focus_part(bi); if (!playing()) eng_audition(bi, v ? v : 100); }
        } else if (shift) {
            ui.solo ^= (uint8_t)(1u << bi);
            app_say(ui.solo >> bi & 1u ? "SOLO" : "SOLO OFF", PART_NAME[bi]);
        } else {
            eng_song.mutes ^= (uint8_t)(1u << bi);
            bump();
        }
        return;
    }
    if (bi == 8) ui.shuffle = 1;
    else if (bi == 9) ui.drop = 1;
    else ui.fill = 1;
}
static void key_up(int k)
{
    int wi = KEY_W[k], bi = KEY_B[k];
    if (ui.kb_keys >> k & 1u) {          /* a key that played a note (or picked the part) */
        if (!(ui.kb_ign >> k & 1u)) eng_key(ui.kb_note[k], 0);
        ui.kb_keys &= ~(1u << k);
        ui.kb_ign &= ~(1u << k);
        return;
    }
    if (wi >= 0 && is_edit_page() && ui.vel[k] == 0) {
        int st = wi + (ui.view2 ? 16 : 0);
        if (ui.held_step == st) {
            if (!ui.key_used[k] && ui.page != PG_STEPS) step_toggle(st);
            ui.held_step = -1;
            ui.lock_note_step = -1;
        }
    }
    ui.vel[k] = 0;
    if (bi == 8) ui.shuffle = 0;
    else if (bi == 9) ui.drop = 0;
    else if (bi == 10) ui.fill = 0;
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, now = plat_ms();
    int32_t e;
    int shift;
    touch_poll();
    keys = touch_keys();
    if (keys || btn) ui.touch_t = now;   /* a hand on it (a knob turned: below) */
    if (intro.on) {
        int k2, hit = ((keys & ~ui.keys) | (btn ^ ui.btn)) != 0;
        for (k2 = 0; k2 < (int)NE; k2++) if (plat_enc(k2)) hit = 1;
        if (hit) { intro.on = 0; ui.redraw = 1; }
    }
    /* SEL: held, SHIFT; held alone and let go, the knobs lock on the lower row (or come back) */
    if ((btn >> B_SEL & 1u) && !(ui.btn >> B_SEL & 1u)) {
        ui.sel_t = now ? now : 1u;
        ui.sel_used = 0;
        ui.redraw = 1;
    } else if (!(btn >> B_SEL & 1u) && (ui.btn >> B_SEL & 1u)) {
        if (!ui.sel_used && !ui.saving) {
            ui.row2 = (uint8_t)!ui.row2;
            app_say(ui.row2 ? "LOWER ROW" : "TOP ROW", "");
        }
        ui.sel_t = 0;
        ui.redraw = 1;
        lag.lag_max = lag.draw_max = 0;
    }
    shift = ui.sel_t != 0;
    ui.btn = (ui.btn & ~(1u << B_SEL)) | (btn & 1u << B_SEL);
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (k == B_SEL) continue;
        if ((btn & bit) && !(ui.btn & bit)) { button((int)k); ui.btn |= bit; }
        else if (!(btn & bit) && (ui.btn & bit)) { ui.btn &= ~bit; button_up((int)k); }
    }
    if ((btn >> B_GLO & 1u) && !ui.glo_used && now - ui.glo_t >= 1000u) { undo(); ui.glo_used = 1; }
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) key_down((int)k, touch_vel(k), shift);
        else if (!(keys & bit) && (ui.keys & bit)) key_up((int)k);
    }
    ui.keys = keys;
    if (ui.kb) {                         /* PLAY mode: no punch-ins; the newest key's pressure opens the filter */
        int best = -1, pr;
        uint32_t bt = 0;
        eng_live.pi = 0;
        for (k = 0; k < NKEYS; k++)
            if ((ui.kb_keys & ~ui.kb_ign) >> k & 1u && (best < 0 || ui.key_t[k] >= bt)) { best = (int)k; bt = ui.key_t[k]; }
        pr = best >= 0 ? touch_pressure(best) : 0;
        eng_live.kb_press = (uint8_t)(pr < 0 ? 0 : pr > 127 ? 127 : pr);
    } else if (!is_edit_page()) pi_update(keys);
    else eng_live.pi = 0;
    eng_live.kb_part = ui.kb_part;
    eng_live.kb_on = ui.kb;
    for (k = 0; k < NE; k++) {
        if ((e = plat_enc((int)k)) == 0) continue;
        ui.touch_t = now;
        if (shift) ui.sel_used = 1;
        if (ui.saving) {
            if (k == EN_PRESET) {
                char c[6];
                int n = ui.saving == 2 ? NSND : NUSER;
                ui.save_slot = ((ui.save_slot + (e > 0 ? 1 : -1)) % n + n) % n;
                slot_code(NFACT + ui.save_slot, c);
                app_say(ui.saving == 2 ? "SAVE SOUND TO" : "SAVE TO", c);
            } else if (k == EN_K1) {
                ui.save_cur += e > 0 ? 1 : -1;
                if (ui.save_cur < 0) ui.save_cur = 0;
                if (ui.save_cur > 10) ui.save_cur = 10;
            } else if (k == EN_K2) save_char(e);
            ui.redraw = 1;
            continue;
        }
        switch (k) {
        case EN_SELECT:
            if (shift) sect_want((cur_sect() + (e > 0 ? 1 : 3)) & 3);
            else page_step(e > 0 ? 1 : -1);
            break;
        case EN_ALGO:
            if (part_page() != shift) focus_part(((ui.part + (e > 0 ? 1 : -1)) % NPART + NPART) % NPART);
            else slot_change(S_SG(SG_BPM), accel(S_SG(SG_BPM), e));
            break;
        case EN_PRESET:
            if (shift) slot_change(S_SG(SG_GENRE), e > 0 ? 1 : -1);
            else if (PAGES[ui.page].grp == GR_ENV) browse_sound(e > 0 ? 1 : -1);   /* sounds only on the sound pages */
            else song_step(e);
            break;
        default: {
            int kk = (int)(k - EN_K1);
            if (ui.btn >> B_EDIT & 1u) {
                int8_t *g = edit_knob(kk);
                int v = *g + e * 2;
                char t[8];
                *g = (int8_t)(v < -64 ? -64 : v > 63 ? 63 : v);
                ui.edit_used = 1;
                edit_text(kk, t);
                app_say(EDIT_NAME[kk], t);
                live_turn(8 + kk);
            } else {
                int s = PAGES[ui.page].k[kk + (knob_row2() ? 4 : 0)];
                live_turn(kk + (knob_row2() ? 4 : 0));
                if (ui.held_step >= 0) {
                    int i;
                    for (i = 0; i < NKEYS; i++) if (KEY_W[i] >= 0 && (keys >> i & 1u)) ui.key_used[i] = 1;
                }
                slot_change(s, accel(s, e));
            }
        }
        }
    }
    {   /* the mutes now: the song's, the solos, REC's hats, the drop */
        uint8_t m = eng_song.mutes;
        if (ui.solo) m |= (uint8_t)~ui.solo;
        if (ui.rec_hold) m |= (uint8_t)~(1u << PT_HATS);
        if (ui.drop) m |= (uint8_t)(1u << PT_KICK | 1u << PT_BASS);
        eng_live.mutes = m;
        eng_live.shuffle = ui.shuffle;
        eng_live.fill = ui.fill;
    }
    {
        uint32_t lit = 1u << GR_BTN[PAGES[ui.page].grp], kl = 0;
        int i;
        if (shift || ui.row2) lit |= 1u << B_SEL;
        if (edited || ui.saving) lit |= 1u << B_SAVE;
        if (playing()) lit |= 1u << B_PLAY;
        if (ui.rec_hold || ui.lockrec || eng_live.song_mode == 1) lit |= 1u << B_REC;
        if (is_edit_page() ? ui.view2 : ui.pi_set) lit |= 1u << B_OCTUP;
        if (ui.btn >> B_EDIT & 1u) lit |= 1u << B_EDIT;
        if (ui.kb) lit |= 1u << B_ARP;  /* PLAY mode is on */
        if (ui.kb) {                     /* PLAY mode: the scale's roots lit, and the keys playing */
            int r = kb_root_key();
            for (i = r % 12; i < NKEYS; i += 12) kl |= 1u << i;
            kl |= ui.kb_keys & ~ui.kb_ign;
        } else if (is_edit_page()) {
            int pos = playing() ? W.pos[ui.part] : -1;
            for (i = 0; i < 16; i++) {
                int st = i + (ui.view2 ? 16 : 0), on = (eng_song.st[cur_sect()][ui.part][st].f & SF_VEL) != 0;
                if (st == pos) on = !on;
                if (ui.page == PG_STEPS && st == ui.cursor) on = 1;
                if (on) kl |= 1u << WHITE[i];
            }
            kl |= 1u << BLACK[ui.part];
        } else {
            for (i = 0; i < NPART; i++) if (!(eng_live.mutes >> i & 1u)) kl |= 1u << BLACK[i];
            kl |= keys;
        }
        plat_glow(1);
        plat_play_red(ui.lockrec || eng_live.song_mode == 1);
        plat_leds(lit, kl);
    }
}

void app_input_only(void) { input(); }

/* ---------------------------------------------------------------- screen --- */
/* A dark steel panel with orange print. The perform pages: the robot's stage on the top half, its header and the
 * page's picture over it; the edit pages: the part's steps. The bottom half: the eight knobs, the footer. */
#define P_BG RGB(18, 16, 24)
#define P_RULE RGB(48, 44, 58)
#define P_LBL RGB(255, 150, 70)                /* labels: orange print */
#define P_VAL RGB(250, 242, 228)
#define P_VAL2 RGB(122, 114, 132)
#define P_OFF RGB(92, 86, 104)
#define P_LED RGB(255, 120, 40)
#define P_B RGB(90, 200, 255)                  /* scene B */
#define P_LOCK RGB(255, 70, 90)                /* a lock */
#define P_ALERT RGB(255, 70, 60)
#define P_DARK RGB(30, 27, 40)
#define P_KB RGB(150, 230, 70)                 /* PLAY mode's strip */
static const uint16_t SECT_COL[4] = {RGB(255, 120, 40), RGB(90, 200, 255), RGB(150, 230, 70), RGB(255, 80, 200)};

enum { DB_TOP = 1, DB_PIC = 2, DB_ROW1 = 4, DB_ROW2 = 8, DB_ALL = 15 };
static uint32_t anim_n;

static int32_t shadow_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(x + 1, y + 1, f, s, G_INK);
    return cv_text(x, y, f, s, c);
}
static void sect_bpm_text(char *t)
{
    t[0] = SECT_L[cur_sect()]; t[1] = ' '; t[2] = 0;
    int_text((int32_t)(eng_bpm() + 0.5f), t + 2);
    if (eng_ext_clock()) text_cat(t, " EXT");
}

/* the perform pages: over the robot's stage (scene rows 0..119; oy: this band's top) */
static void overlay(int32_t oy)
{
    char t[32];
    uint32_t now = plat_ms();
    int pg = ui.page, i;
    int32_t x;
    if (oy == 0) {
        slot_code(cur_slot, t);
        x = shadow_text(5, 3, &FONT_XS, t, P_LBL);
        x = shadow_text(x + 5, 1, &FONT_B, eng_song.name, P_VAL);
        if (edited) shadow_text(x + 3, 1, &FONT_B, "*", P_LBL);
        sect_bpm_text(t);
        shadow_text(235 - text_w(&FONT_B, t), 1, &FONT_B, t, SECT_COL[cur_sect()]);
        if (now < ui.msg_until) {
            x = shadow_text(5, 20, &FONT_XS, ui.msg[0], P_LBL);
            shadow_text(x + 6, 20, &FONT_XS, ui.msg[1], P_VAL);
        } else if (ui.kb) {                    /* PLAY mode: a green strip, plain to see */
            kb_text(t);
            cv_rect(0, 18, 240, 15, P_KB);
            cv_text(5, 20, &FONT_XS, t, P_BG);
        } else {
            x = shadow_text(5, 20, &FONT_XS, PAGES[pg].title, P_LBL);
            if (PAGES[pg].part) x = shadow_text(x + 6, 20, &FONT_XS, PART_NAME[ui.part], PART_COL[ui.part]);
            if (ui.lockrec) x = shadow_text(x + 8, 20, &FONT_XS, "REC LOCKS", P_LOCK);
            if (editing_b()) shadow_text(x + 8, 20, &FONT_XS, "EDITING B", P_B);
        }
        if (ui.btn >> B_EDIT & 1u) {           /* EDIT held: the four offsets */
            for (i = 0; i < 4; i++) {
                int8_t g = *edit_knob(i);
                int32_t bx = 6 + i * 58, w = g * 24 / 64;
                cv_rect(bx, 38 - oy, 52, 5, P_DARK);
                cv_rect(bx + 26 + (w < 0 ? w : 0), 38 - oy, w < 0 ? -w : (w ? w : 1), 5, P_LED);
            }
        }
    }
    if (eng_live.pi) {                         /* the punch-in, big */
        const char *n = PI_NAME[eng_live.pi];
        int32_t w = px_width(n, 2);
        px_text(234 - w, 38, n, 2, G_SHOT, G_INK);
    }
    if (pg == PG_SCENE || pg == PG_ALL || pg == PG_MACRO) {   /* scene A to B */
        int v = eng_song.sg[SG_SCENE];
        int32_t y = 106 - oy;
        cv_text(6, y - 2, &FONT_XS, "A", P_LBL);
        cv_rect(18, y + 4, 200, 4, P_DARK);
        cv_rect(18, y + 4, 2 + v * 198 / 127, 4, editing_b() ? P_B : P_LBL);
        cv_rect(18 + v * 196 / 127, y, 4, 12, P_VAL);
        cv_text(224, y - 2, &FONT_XS, "B", P_B);
    } else if (pg == PG_CHOP) {                /* the chop's slices: what each does now */
        int32_t y = 104 - oy;
        for (i = 0; i < 16; i++) {
            int f = W.chop_fx[i], here = playing() && (W.pos[PT_KICK] & 15) == i;
            uint16_t c = f ? PART_COL[(f - 1) & 7] : P_DARK;
            cv_rect(4 + i * 15, y, 13, 12, c);
            if (here) cv_rect(4 + i * 15, y + 13, 13, 2, P_VAL);
        }
    } else if (pg == PG_WANDER) {              /* the four dots in their box */
        int32_t bx = 176, by = 40 - oy, bs = 56;
        cv_rect(bx, by, bs, 1, P_VAL2); cv_rect(bx, by + bs - 1, bs, 1, P_VAL2);
        cv_rect(bx, by, 1, bs, P_VAL2); cv_rect(bx + bs - 1, by, 1, bs, P_VAL2);
        for (i = 0; i < 4; i++) {
            int32_t dx = bx + bs / 2 + (int32_t)(wd_x[i] * (float)(bs / 2 - 4)) - 2;
            int32_t dy = by + bs / 2 + (int32_t)(wd_y[i] * (float)(bs / 2 - 4)) - 2;
            cv_rect(dx, dy, 5, 5, PART_COL[(i * 2 + 4) & 7]);
        }
    }
}

/* the edit pages' top: the page, the part, the song, a message */
/* Screen mirroring (fm1.toml mirror = true, 0.3.4). The FM-1's own screen always gets every frame; the computer gets
 * the screen in sixteen 15-row strips, in turns, paced to the USB link (about 48 bytes a millisecond into a 4 KB queue).
 * Without the pacing the game, new at every frame, filled the queue first every time and the knob rows under it never
 * reached the computer. A strip the computer has not had since it changed is behind (a hash of its pixels against the
 * one last sent); each turn sends the strips behind, in order round the screen, as many as the queue takes in one
 * go (a strip's bytes estimated from its colour changes), and the next turn waits until those bytes have gone. So the
 * knobs and names keep up, and the game on the computer moves at what the link has left (a few frames a second).
 * Main loop only; nothing of this runs with no computer watching. */
#if FM1B_MIRROR
#define MIR_RATE 44u                                 /* bytes a millisecond the link takes (48: one packet a ms) */
#define MIR_ROOM 3400u                               /* bytes in one turn: what the 4 KB queue holds with room to spare */
#define MIR_N 16                                     /* strips of MIR_H rows */
#define MIR_H 15u
static struct {
    uint16_t behind, let;                            /* bit u: strip u (rows 15u .. 15u + 14) */
    uint8_t was_on, rr;
    uint32_t next_t, sent, turns, strips;            /* sent: this turn's bytes (estimated) */
    uint32_t hash[MIR_N];                            /* what the computer has of each strip */
    uint16_t cost[MIR_N];                            /* each strip's bytes when last drawn, about */
} mir;
static void mir_blit(uint32_t y)
{
    uint32_t u, r, i, h, ch, prev;
    const uint16_t *p;
    if (!mir.was_on || cv_w != 240u || cv_h != 60u || y % MIR_H) { cv_blit(0, y); return; }
    for (r = 0; r < 60u; r += MIR_H) {
        u = (y + r) / MIR_H;
        p = cv_px + r * 240u;
        h = 2166136261u; ch = 0; prev = p[0] ^ 1u;
        for (i = 0; i < MIR_H * 240u; i++) {
            h = (h ^ p[i]) * 16777619u;
            ch += p[i] != prev;
            prev = p[i];
        }
        mir.cost[u] = (uint16_t)(ch * 5u / 2u + 60u > 60000u ? 60000u : ch * 5u / 2u + 60u);
        if (h == mir.hash[u]) {                      /* the computer has it: a quiet strip costs nothing */
            mirror_on = 0;
            mir.behind &= (uint16_t)~(1u << u);
        } else if (mir.let >> u & 1u) {
            mirror_on = 1;
            mir.hash[u] = h;
            mir.behind &= (uint16_t)~(1u << u);
            mir.sent += mir.cost[u];
            mir.strips++;
        } else {
            mirror_on = 0;
            mir.behind |= (uint16_t)(1u << u);
        }
        lcd_blit(0, y + r, 240u, MIR_H, p);
    }
    mirror_on = 1;
}
#else
#define mir_blit(y) cv_blit(0, (y))
#endif

static void band_head(void)
{
    char t[32], c[6];
    uint32_t now = plat_ms();
    int32_t x;
    cv_begin(240, 60, P_BG);
    if (ui.saving) {
        int k;
        slot_code(NFACT + ui.save_slot, c);
        x = cv_text(6, 4, &FONT_B, ui.saving == 2 ? "SAVE SOUND" : "SAVE TO", P_LBL);
        x = cv_text(x + 8, 4, &FONT_B, c, P_VAL);
        if (ui.saving == 2 ? snd_name[ui.save_slot][0] != 0 : (user_used >> ui.save_slot & 1u) != 0)
            cv_text(x + 8, 7, &FONT_XS, "REPLACES", P_VAL2);
        for (k = 0; k < 11; k++) {
            char ch[2] = {ui.save_name[k], 0};
            int32_t xx = 6 + k * 20;
            cv_rect(xx, 52, 16, 2, k == ui.save_cur ? P_LED : P_RULE);
            cv_text(xx + 2, 30, &FONT_B, ch, k == ui.save_cur ? P_VAL : P_VAL2);
        }
        mir_blit(0);
        return;
    }
    cv_rect(0, 0, 240, 22, P_DARK);
    x = cv_text(6, 3, &FONT_B, PAGES[ui.page].title, P_LBL);
    if (PAGES[ui.page].part) cv_text(x + 8, 3, &FONT_B, PART_NAME[ui.part], PART_COL[ui.part]);
    sect_bpm_text(t);
    cv_text(234 - text_w(&FONT_B, t), 3, &FONT_B, t, SECT_COL[cur_sect()]);
    slot_code(cur_slot, c);
    x = cv_text(6, 26, &FONT_XS, c, P_VAL2);
    x = cv_text(x + 6, 26, &FONT_XS, eng_song.name, P_VAL);
    if (edited) x = cv_text(x + 2, 26, &FONT_XS, "*", P_LBL);
    if (PAGES[ui.page].part && ui.page != PG_SOUND) {
        text_cpy(t, MODEL_NAME[eng_song.pp[ui.part][PP_MODEL] % NMODEL]);
        cv_text(234 - text_w(&FONT_XS, t), 26, &FONT_XS, t, PART_COL[ui.part]);
    }
    if (now < ui.msg_until) {
        x = cv_text(6, 42, &FONT_XS, ui.msg[0], P_LBL);
        cv_text(x + 6, 42, &FONT_XS, ui.msg[1], P_VAL);
    } else if (ui.kb) {
        kb_text(t);
        cv_rect(0, 39, 240, 15, P_KB);
        cv_text(6, 41, &FONT_XS, t, P_BG);
    } else if (ui.held_step >= 0) {
        text_cpy(t, "STEP ");
        int_text(ui.held_step + 1, text_end(t));
        text_cat(t, ": TURN TO LOCK");
        cv_text(6, 42, &FONT_XS, t, P_LOCK);
    } else {
        x = 6;
        if (ui.lockrec) x = cv_text(x, 42, &FONT_XS, "REC LOCKS", P_LOCK) + 8;
        if (editing_b()) x = cv_text(x, 42, &FONT_XS, "EDITING SCENE B", P_B) + 8;
        if (PAGES[ui.page].part && part_page()) cv_text(x, 42, &FONT_XS, ui.view2 ? "STEPS 17-32" : "STEPS 1-16", P_VAL2);
    }
    mir_blit(0);
}

/* the step grid: a part's 16 steps on show */
static void draw_steps(void)
{
    int p = ui.part, se = cur_sect(), i, len = eng_song.pp[p][PP_LEN], pos = playing() ? W.pos[p] : -1;
    uint16_t pc = PART_COL[p];
    char t[40];
    for (i = 0; i < 16; i++) {
        int st = i + (ui.view2 ? 16 : 0);
        const step_t *s = &eng_song.st[se][p][st];
        int v = s->f & SF_VEL, h = v == 1 ? 10 : v == 2 ? 22 : v == 3 ? 34 : 0, nl;
        int32_t x = i * 15;
        cv_rect(x + 1, 2, 13, 36, st >= len ? P_BG : P_DARK);
        if (h) {
            cv_rect(x + 2, 38 - h, 11, h, st >= len ? P_VAL2 : pc);
            if (s->f & SF_CHANCE) cv_rect(x + 4, 38 - h + 2, 7, 2, P_BG);
            nl = (s->f & SF_RAT) >> SF_RAT_SH;
            if (nl) { int r; for (r = 0; r <= nl; r++) cv_rect(x + 3 + r * 3, 40, 2, 2, pc); }
            if (s->f & (SF_SLIDE | SF_TIE)) cv_rect(x + 13, 30, 3, 2, P_VAL);
            if (s->n && !PART_IS_DRUM(p)) {
                int32_t ny = 20 - s->n;
                cv_rect(x + 3, ny < 3 ? 3 : ny > 36 ? 36 : ny, 9, 1, P_VAL);
            }
        }
        if (lock_count(&eng_song, se, p, st)) cv_rect(x + 3, 0, 9, 2, P_VAL);
        if (st == pos) { cv_rect(x, 1, 15, 1, P_VAL); cv_rect(x, 38, 15, 1, P_VAL); }
        if ((ui.page == PG_STEPS && st == ui.cursor) || st == ui.held_step) cv_rect(x + 1, 43, 13, 2, P_LED);
    }
    if (ui.page == PG_STEPS) {
        const step_t *s = &eng_song.st[se][p][ui.cursor & 31];
        text_cpy(t, "STEP ");
        int_text(ui.cursor + 1, text_end(t));
        text_cat(t, ": ");
        text_cat(t, VEL_NAME[s->f & SF_VEL]);
        if (lock_count(&eng_song, se, p, ui.cursor)) { text_cat(t, "  LOCKS "); int_text(lock_count(&eng_song, se, p, ui.cursor), text_end(t)); }
    } else {
        text_cpy(t, "LEN ");
        int_text(len, text_end(t));
        text_cat(t, "  ");
        text_cat(t, DIR_NAME[eng_song.pp[p][PP_DIR] % 5]);
        text_cat(t, "  ");
        text_cat(t, RATE_NAME[eng_song.pp[p][PP_RATE] % 9]);
        if (lock_count(&eng_song, se, p, -1)) { text_cat(t, "  LOCKS "); int_text(lock_count(&eng_song, se, p, -1), text_end(t)); }
        if (eng_song.slew >> p & 1u) text_cat(t, " SLEW");
    }
    cv_text(4, 46, &FONT_XS, t, P_VAL2);
}
static void draw_chords(void)
{
    int i, n = eng_song.sg[SG_CHORDS], here = playing() ? W.chord_i : -1;
    char t[40];
    for (i = 0; i < NCHORD; i++) {
        int32_t x = 2 + i * 30;
        uint8_t c = eng_song.chord[i];
        uint16_t col = i < n ? (i == here ? P_LED : P_DARK) : P_BG;
        cv_rect(x, 4, 27, 30, col);
        cv_text(x + 14 - text_w(&FONT_XS, ROMAN[c & CH_DEG % 7 ? (c & CH_DEG) % 7 : 0]) / 2, 6, &FONT_XS, ROMAN[(c & CH_DEG) % 7], i < n ? P_VAL : P_OFF);
        t[0] = KIND_NAME[c >> CH_KIND_SH & 3][0]; t[1] = 0;
        cv_text(x + 11, 20, &FONT_XS, t, i < n ? P_VAL2 : P_OFF);
        if (i == ui.chord) cv_rect(x, 37, 27, 2, P_LBL);
    }
    text_cpy(t, KEY_NAME[eng_song.sg[SG_KEY] % 12]);
    text_cat(t, " ");
    text_cat(t, SCALE_NAME[eng_song.sg[SG_SCALE] & 7]);
    text_cat(t, "   CHORD ");
    int_text(ui.chord + 1, text_end(t));
    text_cat(t, ": ");
    text_cat(t, KIND_NAME[eng_song.chord[ui.chord] >> CH_KIND_SH & 3]);
    cv_text(4, 44, &FONT_XS, t, P_VAL2);
}
static void draw_song(void)
{
    int i, n = eng_song.narr, at = eng_live.song_mode ? W.song_bar : -1;
    char t[40];
    cv_rect(4, 6, 232, 18, P_DARK);
    for (i = 0; i < n && i < NARR; i++) {
        uint16_t a = eng_song.arr[i];
        cv_rect(6 + i * 3 + (i * 3 > 225 ? 0 : 0), 8, 2, 14, SECT_COL[a >> 8 & 3]);
    }
    if (at >= 0 && at < NARR) cv_rect(6 + at * 3, 4, 2, 22, P_VAL);
    if (!n) cv_text(10, 8, &FONT_XS, "NO SONG YET: REC RECORDS ONE", P_VAL2);
    text_cpy(t, "CHAIN ");
    if (eng_song.chain[0] == 0xFF || eng_song.chain[1] == 0xFF) text_cat(t, "OFF");
    else for (i = 0; i < NSECT && eng_song.chain[i] != 0xFF; i++) {
        char c2[3] = {i ? '>' : 0, SECT_L[eng_song.chain[i] & 3], 0};
        text_cat(t, i ? c2 : c2 + 1);
    }
    cv_text(4, 28, &FONT_XS, t, P_VAL);
    text_cpy(t, eng_live.song_mode == 1 ? "RECORDING: " : eng_live.song_mode == 2 ? "PLAYING THE SONG: " : "LOOPING: ");
    int_text(n, text_end(t));
    text_cat(t, " BARS");
    cv_text(4, 44, &FONT_XS, t, eng_live.song_mode == 1 ? P_LOCK : P_VAL2);
}
static void draw_fx(void)
{
    static const uint8_t FX_ON[8] = {SG_REVERB, SG_DELAY, SG_COMB, SG_PHASER, SG_FLANGER, SG_PUMP, SG_RUMBLE, SG_DRIVE};
    static const char *const FX_N[8] = {"VERB", "DELAY", "COMB", "PHASE", "FLANGE", "PUMP", "RUMBLE", "DRIVE"};
    int i;
    viz_vmeter(4, 4, 6, 50, &m_out[0], 0);
    viz_vmeter(12, 4, 6, 50, &m_out[1], 0);
    cv_text(24, 4, &FONT_XS, "PUMP", P_VAL2);
    cv_rect(60, 8, 80, 4, P_DARK);
    cv_rect(60, 8, 1 + (int32_t)(W.pump * 79.0f), 4, P_LED);
    for (i = 0; i < 8; i++) {
        int v = eng_song.sg[FX_ON[i]];
        int32_t x = 24 + (i & 3) * 54, y = 24 + (i >> 2) * 18;
        cv_rect(x, y + 4, 4, 4, v ? P_LED : P_RULE);
        cv_text(x + 7, y, &FONT_XS, FX_N[i], v ? P_VAL : P_OFF);
    }
}

static void band_top(int b)
{
    if (!is_edit_page() && !ui.saving) {
        cv_begin(240, 60, G_SKY0);
        game_draw(b * 60);
        overlay(b * 60);
        mir_blit((uint32_t)b * 60u);
        return;
    }
    if (b == 0) { band_head(); return; }
    cv_begin(240, 60, P_BG);
    if (ui.saving) {
        cv_text(6, 6, &FONT_XS, "PRESET: SLOT   K1: LETTER   K2: CHANGE", P_VAL2);
        cv_text(6, 24, &FONT_XS, "SAVE: STORE   ANY OTHER BUTTON: LEAVE", P_VAL2);
    } else if (ui.page == PG_CHORDS) draw_chords();
    else if (ui.page == PG_SONG) draw_song();
    else if (ui.page == PG_FX1 || ui.page == PG_FX2) draw_fx();
    else draw_steps();
    mir_blit(60);
}

/* a knob's cell: its name, its value, where it sits */
static int slot_bip(int s)
{
    int id = S_ID(s);
    if (S_KIND(s) == 2) return id == PP_PITCH || id == PP_BPITCH || id == PP_PAN || (id >= PP_M1 && id <= PP_M4);
    if (S_KIND(s) == 1) return id == SG_FILTER;
    return id <= X_ALL4 || id == X_SNOTE;
}
static uint16_t slot_tint(int s)    /* the label: locked on the held step, scene B, or plain */
{
    int id = S_ID(s), ls = lock_step();
    if (S_KIND(s) == 2 && ls >= 0 && PP_LOCKABLE(id) && lock_get(&eng_song, cur_sect(), ui.part, ls, id) >= 0) return P_LOCK;
    if (editing_b() && ls < 0 && ((S_KIND(s) == 2 && scene_pp_i(id) >= 0) || (S_KIND(s) == 1 && id != SG_SCENE && scene_sg_i(id) >= 0))) return P_B;
    return P_LBL;
}
static void cell(int32_t x, int s, int lit)
{
    char t[16];
    const felucca_font_t *f = &FONT_B;
    int lo, hi, v;
    int32_t w;
    if (!s) { cv_text(x + 4, 4, &FONT_XS, "-", P_OFF); return; }
    {
        const char *nm = slot_name(s);
        const felucca_font_t *lf = text_w(&FONT_XS, nm) > 55 ? &FONT_T : &FONT_XS;
        cv_text(x + 4, lf == &FONT_T ? 4 : 2, lf, nm, lit ? slot_tint(s) : P_OFF);
    }
    v = slot_get(s);
    slot_text(s, v, t);
    if (text_w(f, t) > 54) f = &FONT_XS;
    if (text_w(f, t) > 54) f = &FONT_T;
    cv_text(x + 4, f == &FONT_B ? 20 : 22, f, t, lit ? P_VAL : P_VAL2);
    if (!lit) return;
    slot_range(s, &lo, &hi);
    if (hi <= lo) return;
    cv_rect(x + 4, 41, 52, 2, P_RULE);
    if (slot_bip(s)) {
        int32_t m = x + 30;
        w = (int32_t)(v - (lo + hi + 1) / 2) * 26 / ((hi - lo + 1) / 2);
        if (w >= 0) cv_rect(m, 41, w ? w : 1, 2, P_LED); else cv_rect(m + w, 41, -w, 2, P_LED);
    } else {
        w = (int32_t)(v - lo) * 52 / (hi - lo);
        cv_rect(x + 4, 41, w ? w : 1, 2, P_LED);
    }
}

static uint8_t flash_bits;             /* the parts that just played (the footer's tags) */
static void band_row(int k)
{
    char t[24];
    int row2 = knob_row2(), i;
    cv_begin(240, 60, P_BG);
    for (i = 0; i < 4; i++) {
        if (i) cv_rect(i * 60, 3, 1, k ? 40 : 54, P_RULE);
        cell(i * 60, PAGES[ui.page].k[k * 4 + i], k ? row2 : !row2);
    }
    if (k == 1) {                      /* the footer: the parts, the section, the tempo */
        int32_t x = 4;
        for (i = 0; i < NPART; i++) {
            int muted = eng_live.mutes >> i & 1u, fl = flash_bits >> i & 1u;
            char ch[2] = {PART_LETTER[i], 0};
            if (fl && !muted) cv_rect(x - 1, 46, 11, 13, PART_COL[i]);
            cv_text(x + 1, 45, &FONT_XS, ch, fl && !muted ? P_BG : muted ? P_OFF : PART_COL[i]);
            if (i == ui.part && part_page()) cv_rect(x, 58, 9, 1, P_VAL);
            x += 13;
        }
        x += 4;
        t[0] = SECT_L[cur_sect()]; t[1] = 0;
        if (eng_live.want_sect != 0xFF && eng_live.want_sect != cur_sect()) { t[1] = '>'; t[2] = SECT_L[eng_live.want_sect & 3]; t[3] = 0; }
        x = cv_text(x, 45, &FONT_XS, t, SECT_COL[cur_sect()]) + 6;
        if (ui.lockrec) x = cv_text(x, 45, &FONT_XS, "LOCK", P_LOCK) + 6;
        if (ui.last_load > 80) { text_cpy(t, "LOAD "); int_text(ui.shown_load, t + 5); x = cv_text(x, 45, &FONT_XS, t, P_ALERT) + 6; }
        int_text((int32_t)(eng_bpm() + 0.5f), t);
        text_cat(t, eng_ext_clock() ? " EXT" : " BPM");
        cv_text(236 - text_w(&FONT_XS, t), 45, &FONT_XS, t, P_VAL2);
    }
    mir_blit(120u + (uint32_t)k * 60u);
}

/* what each band shows, boiled down: drawn again when its sum changes */
static uint32_t mix32(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t sum_msg(uint32_t h)
{
    int k;
    h = mix32(h, plat_ms() < ui.msg_until);
    if (plat_ms() < ui.msg_until) {
        for (k = 0; ui.msg[0][k]; k++) h = mix32(h, (uint8_t)ui.msg[0][k]);
        for (k = 0; ui.msg[1][k]; k++) h = mix32(h, (uint8_t)ui.msg[1][k]);
    }
    return h;
}
static uint32_t sum_top(void)
{
    uint32_t h = 2166136261u;
    int k, p = ui.part, se = cur_sect();
    h = mix32(h, (uint32_t)ui.page); h = mix32(h, (uint32_t)p); h = mix32(h, (uint32_t)cur_slot); h = mix32(h, edited);
    h = mix32(h, ui.saving); h = mix32(h, (uint32_t)ui.save_slot); h = mix32(h, (uint32_t)ui.save_cur);
    for (k = 0; k < 11; k++) h = mix32(h, (uint8_t)ui.save_name[k]);
    for (k = 0; eng_song.name[k] && k < 12; k++) h = mix32(h, (uint8_t)eng_song.name[k]);
    h = sum_msg(h);
    h = mix32(h, (uint32_t)se); h = mix32(h, (uint32_t)(eng_bpm() + 0.5f)); h = mix32(h, eng_ext_clock());
    h = mix32(h, ui.lockrec); h = mix32(h, (uint32_t)editing_b()); h = mix32(h, ui.view2); h = mix32(h, (uint32_t)ui.held_step);
    h = mix32(h, ui.kb); h = mix32(h, ui.kb_part); h = mix32(h, (uint32_t)(ui.kb_oct + 8));
    if (is_edit_page()) {
        for (k = 0; k < NSTEP; k++) { h = mix32(h, eng_song.st[se][p][k].f); h = mix32(h, (uint8_t)eng_song.st[se][p][k].n); }
        h = mix32(h, (uint32_t)lock_count(&eng_song, se, p, -1)); h = mix32(h, (uint32_t)ui.cursor);
        for (k = PP_MODEL; k < NPP; k++) h = mix32(h, eng_song.pp[p][k]);
        h = mix32(h, eng_song.slew);
        if (playing()) { h = mix32(h, (uint32_t)W.pos[p]); h = mix32(h, W.chord_i); h = mix32(h, W.song_bar); }
        for (k = 0; k < NCHORD; k++) h = mix32(h, eng_song.chord[k]);
        h = mix32(h, (uint32_t)ui.chord); h = mix32(h, eng_song.narr); h = mix32(h, eng_live.song_mode);
        for (k = 0; k < NSECT; k++) h = mix32(h, eng_song.chain[k]);
        for (k = 0; k < NSG; k++) h = mix32(h, eng_song.sg[k]);
    } else {
        h = mix32(h, eng_live.pi); h = mix32(h, eng_song.sg[SG_SCENE]); h = mix32(h, (uint32_t)(ui.btn >> B_EDIT & 1u));
        h = mix32(h, (uint8_t)eng_live.g_dec); h = mix32(h, (uint8_t)eng_live.g_pitch);
        h = mix32(h, (uint8_t)eng_live.g_crush); h = mix32(h, (uint8_t)eng_live.g_cut);
    }
    return h;
}
static uint32_t sum_row(int k)
{
    uint32_t h = 2166136261u;
    int i;
    h = mix32(h, (uint32_t)ui.page); h = mix32(h, (uint32_t)knob_row2()); h = mix32(h, (uint32_t)ui.part);
    h = mix32(h, (uint32_t)lock_step()); h = mix32(h, (uint32_t)editing_b()); h = mix32(h, (uint32_t)ui.cursor);
    h = mix32(h, (uint32_t)ui.chord);
    for (i = 0; i < 4; i++) {
        int s = PAGES[ui.page].k[k * 4 + i];
        h = mix32(h, (uint32_t)s); h = mix32(h, (uint32_t)slot_get(s)); h = mix32(h, slot_tint(s));
    }
    if (k == 1) {
        h = mix32(h, eng_live.mutes); h = mix32(h, flash_bits); h = mix32(h, (uint32_t)cur_sect()); h = mix32(h, eng_live.want_sect);
        h = mix32(h, ui.lockrec); h = mix32(h, (uint32_t)(eng_bpm() + 0.5f)); h = mix32(h, eng_ext_clock());
        h = mix32(h, ui.last_load > 80 ? (uint32_t)ui.shown_load : 0u);
    }
    return h;
}

static uint32_t drawn[4];
static uint32_t hits_was[NPART], flash_t[NPART];

static __attribute__((noinline)) void viz_look(void)
{
    uint32_t now = plat_ms();
    int p;
    eng_watch(&W);
    viz_meter_feed(&m_out[0], W.out[0]);
    viz_meter_feed(&m_out[1], W.out[1]);
    game_feed(&W, playing(), eng_bpm());
    flash_bits = 0;
    for (p = 0; p < NPART; p++) {
        if (W.hits[p] != hits_was[p]) { hits_was[p] = W.hits[p]; flash_t[p] = now; }
        if (now - flash_t[p] < 90u) flash_bits |= (uint8_t)(1u << p);
    }
    anim_n++;
}

static __attribute__((noinline)) void draw(int mask)
{
    uint32_t t0 = plat_ticks24(), s;
    if (ui.redraw) mask = DB_ALL;
    s = sum_top(); if (s != drawn[0]) mask |= DB_TOP | DB_PIC;
    s = sum_row(0); if (s != drawn[2]) mask |= DB_ROW1;
    s = sum_row(1); if (s != drawn[3]) mask |= DB_ROW2;
#if FM1B_MIRROR
    mir.let = 0;
    if (!mirror_on) mir.was_on = 0;
    else {
        uint32_t now = plat_ms(), cost = 0;
        int i;
        if (!mir.was_on) {                           /* a computer started watching: all of it */
            mir.was_on = 1; mir.behind = 0xFFFFu; mir.next_t = now;
            memset(mir.hash, 0, sizeof mir.hash);
            for (i = 0; i < MIR_N; i++) mir.cost[i] = 1500u;
        }
        if ((int32_t)(now - mir.next_t) >= 0 && mir.behind) {
            int rr = mir.rr;
            for (i = 0; i < MIR_N; i++) {
                int u = (rr + i) % MIR_N;
                if (!(mir.behind >> u & 1)) continue;
                if (cost && cost + mir.cost[u] > MIR_ROOM) break;
                mir.let |= (uint16_t)(1u << u);
                cost += mir.cost[u];
                mir.rr = (uint8_t)((u + 1) % MIR_N);
            }
            mir.turns++;
            if (mir.let & 0x00FFu) mask |= DB_TOP | DB_PIC;
            if (mir.let & 0x0F00u) mask |= DB_ROW1;
            if (mir.let & 0xF000u) mask |= DB_ROW2;
        }
        mir.sent = 0;
    }
#endif
    if (!mask) return;
    if (mask & (DB_TOP | DB_PIC)) {
        if (!is_edit_page() || ui.saving || (mask & DB_TOP)) band_top(0);
        band_top(1);
        drawn[0] = sum_top();
        viz_lag_shown(&lag);
    }
    if (mask & DB_ROW1) { band_row(0); drawn[2] = sum_row(0); viz_lag_shown(&lag); }
    if (mask & DB_ROW2) { band_row(1); drawn[3] = sum_row(1); }
#if FM1B_MIRROR
    if (mir.sent) mir.next_t = plat_ms() + mir.sent / MIR_RATE;
#endif
    ui.redraw = 0;
    ui.last_draw = plat_ms();
    viz_lag_frame(&lag, t0);
}

/* ------------------------------------------------------------- start-up --- */
static void settings_load(void);
static void cur_load(void);

void app_init(void)
{
    int i;
    eng_init();
    for (i = 0; i < NKEYS; i++) KEY_W[i] = KEY_B[i] = -1;
    for (i = 0; i < 16; i++) KEY_W[WHITE[i]] = (int8_t)i;
    for (i = 0; i < 11; i++) KEY_B[BLACK[i]] = (int8_t)i;
    settings_load();
    users_scan();
    snd_scan();
    eng_live.want_sect = 0xFF;
    cur_load();
    ui.part = set.part;
    rnd_state ^= plat_ticks24() * 2654435761u;
}

/* the phone's backup (fm1-base companion files, 0.3.5): no writes while the music plays; after one, take it as at power-on */
int app_file_busy(void) { return playing(); }

void app_file_changed(uint32_t obj)
{
    if (obj == OBJ_SETTINGS) {
        settings_load();
        ui.part = set.part;
        set_dirty = 0;
    } else if (obj == OBJ_CUR) {
        cur_load();
    } else if ((obj >= OBJ_SND0 && obj < OBJ_SND0 + 2) || (obj >= OBJ_SND2 && obj < OBJ_SND2 + 2)) {
        snd_scan();
    } else if ((obj >= OBJ_SONG0 && obj < OBJ_SONG0 + 16) || (obj >= OBJ_SONG16 && obj < OBJ_SONG16 + 12)) {
        users_scan();
    }
    ui.redraw = 1;
}

static void settings_load(void)
{
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC || set.part >= NPART)
        settings_defaults();
    eng_live.clock_in = set.clock_in;
    eng_live.clock_out = set.clock_out;
}

static void cur_load(void)
{
    if (song_read(OBJ_CUR) && song_ok(&tmp_song)) {
        tmp_song.sect &= 3;
        song_take(&tmp_song);
        {
            int v = set.slot;
            cur_slot = v >= 0x4000 ? (v - 0x4000 < NUSER ? NFACT + v - 0x4000 : -1)
                     : v >= 0x2000 ? (v - 0x2000 < NFACT ? v - 0x2000 : -1)
                     : v >= 64 ? (v - 64 < 16 ? NFACT + v - 64 : -1)        /* saved by 0.3.2 or before */
                     : v >= 0 ? v : -1;
        }
        if (cur_slot >= 0) last_slot = cur_slot;
        song_dirty = 0;
        cur_saved_h = song_hash(&eng_song);
    } else {
        load_slot(0);
        song_dirty = 0;
    }
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12) { eng_render(lr, n, master_q12); }
void app_panic(void) { eng_panic(); }
void app_overload(void) { eng_shed(); }

void app_ui_init(void)
{
    int g;
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    for (g = 0; g < NGR; g++) {
        int j = 0;
        while (PAGES[j].grp != g) j++;
        ui.grp_last[g] = j;
    }
    ui.page = PG_HOME;
    ui.pi_key = -1;
    ui.held_step = -1;
    ui.lock_note_step = -1;
    ui.redraw = 1;
#ifndef PLAT_HOST
    intro.on = 1;
#endif
    intro.t0 = plat_ms();
}

/* the load guard: over 80 % for a while, the pad gives up a voice; under 50 % for two seconds, one back */
static void load_guard(void)
{
    static uint32_t t;
    uint32_t now = plat_ms();
    int pct = (int)plat_cpu_pct();
    if (now - t < 100u) return;
    t = now;
    ui.last_load = pct;
    if (pct > 80) {
        if (++ui.load_hi_t >= 3) { eng_shed(); ui.load_hi_t = 0; }
        ui.load_lo_t = 0;
    } else if (pct < 50) {
        if (++ui.load_lo_t >= 20 && eng_live.voices_max < 4) { eng_live.voices_max++; ui.load_lo_t = 0; }
        ui.load_hi_t = 0;
    } else ui.load_hi_t = ui.load_lo_t = 0;
}

static int quiet_now(void) { return !playing() && !ui.keys && eng_voices() == 0; }

/* screen mirroring: a slow USB link dropped part of the screen; draw it all again at the next frame */
void app_redraw(void)
{
#if FM1B_MIRROR
    memset(mir.hash, 0, sizeof mir.hash); /* the computer lost part of the screen: every strip goes again, in turns */
    mir.behind = 0xFFFFu;
#else
    ui.redraw = 1;
#endif
}

#include "live.c"                     /* 0.3.5: the live view for a phone, an iPad or a Mac */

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
    static uint32_t save_t, look_t, full_t, wand_t;
    static int want;
    input();
    load_guard();
    ann_tick(now);
    live_step(now);
    if (ui.msg_until && now >= ui.msg_until) ui.msg_until = 0;
    if (ui.big_until && now >= ui.big_until) ui.big_until = 0;
    if (ui.confirm && now >= ui.confirm_until) ui.confirm = 0;
    {
        float dt = (float)(now - wand_t) * 0.001f;
        wand_t = now;
        if (eng_song.sg[SG_WAND]) wander_tick(dt > 0.1f ? 0.1f : dt);
        else if (eng_live.w_off[0] | eng_live.w_off[1] | eng_live.w_off[2] | eng_live.w_off[3] | eng_live.w_off[4]
                 | eng_live.w_off[5] | eng_live.w_off[6] | eng_live.w_off[7]) { memset(eng_live.w_off, 0, sizeof eng_live.w_off); memset(wd_x, 0, sizeof wd_x); memset(wd_y, 0, sizeof wd_y); }
    }
    if (intro.on) {
        if (now - intro.t0 >= INTRO_MS) { intro.on = 0; ui.redraw = 1; }
        else {
            if (now - ui.last_draw >= INTRO_FRAME_MS) { intro_draw(now - intro.t0); ui.last_draw = now; }
            return;
        }
    }
    if (now - look_t >= 33u) {
        look_t = now;
        viz_look();
        if (!is_edit_page() && !ui.saving && (game_moving() || eng_live.pi || ui.page == PG_WANDER || ui.page == PG_CHOP)) want |= DB_TOP;
        if ((ui.page == PG_FX1 || ui.page == PG_FX2) && (m_out[0].v > 0.0f || m_out[0].hold > 0.0f || W.pump > 0.001f)) want |= DB_PIC;
    }
    if (now - full_t > 2000u) { full_t = now; ui.redraw = 1; }
    {
        static uint32_t load_t;
        if (now - load_t >= 500u) { load_t = now; ui.shown_load = (int)plat_cpu_pct(); }
    }
    if (now - ui.last_draw >= 33u) { draw(want); want = 0; }
    /* the settings and the song in play keep themselves once the FM-1 has been left alone for 4 s, stopped and
     * silent, both in one go. Writing the flash stops everything for a moment: the sound, the screen and the button
     * and key lights, which flicker. (Up to 0.2 the wait ran from the first change, so the write could land while
     * a knob was still turning, and the song came 4 s after the settings: two flickers.) A song turned back to how
     * it was kept is not written again. */
    if ((set_dirty || song_dirty) && now - ui.touch_t > 4000u && now - save_t > 4000u && quiet_now()) {
        save_t = now;                    /* a failed write tries again 4 s on, not every frame */
        if (set_dirty) settings_save();
        if (song_dirty) {
            uint32_t h = song_hash(&eng_song);
            if (h == cur_saved_h) song_dirty = 0;
            else {
                memcpy(&tmp_song, &eng_song, sizeof tmp_song);
                if (plat_store_save(OBJ_CUR, &tmp_song, sizeof tmp_song) == 0) { song_dirty = 0; cur_saved_h = h; }
            }
        }
    }
}

#ifdef PLAT_HOST
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)c, (void)d;
    if (!strcmp(cmd, "intro")) { intro.on = 1; intro.t0 = plat_ms(); return 1; }
    if (!strcmp(cmd, "load")) { load_slot(atoi(a)); return 1; }          /* load N: song slot N (0 = F01) */
    if (!strcmp(cmd, "gen")) {                                         /* gen GENRE SEED: a generated song */
        gen_song(&tmp_song, atoi(a), (uint32_t)atoi(b));
        seed_name((uint32_t)atoi(b), tmp_song.name);
        song_take(&tmp_song);
        cur_slot = -1;
        return 1;
    }
    if (!strcmp(cmd, "page")) { goto_page(atoi(a)); return 1; }
    return 0;
}
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "page")) *got = ui.page;
    else if (!strcmp(what, "part")) *got = ui.part;
    else if (!strcmp(what, "playing")) *got = playing();
    else if (!strcmp(what, "sect")) *got = cur_sect();
    else if (!strcmp(what, "want")) *got = eng_live.want_sect == 0xFF ? -1 : eng_live.want_sect;
    else if (!strcmp(what, "bpm")) *got = (int)(eng_bpm() + 0.5f);
    else if (!strcmp(what, "slot")) *got = cur_slot;
    else if (!strcmp(what, "locks")) { int i, n = 0; for (i = 0; i < NLOCK; i++) n += eng_song.lock[i] != 0; *got = n; }
    else if (!strcmp(what, "scene")) *got = eng_song.sg[SG_SCENE];
    else if (!strcmp(what, "pi")) *got = eng_live.pi;
    else if (!strcmp(what, "mutes")) *got = eng_live.mutes;
    else if (!strcmp(what, "songmutes")) *got = eng_song.mutes;
    else if (!strcmp(what, "lockrec")) *got = ui.lockrec;
    else if (!strcmp(what, "view2")) *got = ui.view2;
    else if (!strcmp(what, "undo")) *got = undo_ok;
    else if (!strcmp(what, "edited")) *got = edited;
    else if (!strcmp(what, "cursor")) *got = ui.cursor;
    else if (!strcmp(what, "songmode")) *got = eng_live.song_mode;
    else if (!strcmp(what, "narr")) *got = eng_song.narr;
    else if (!strcmp(what, "chain0")) *got = eng_song.chain[0] == 0xFF ? -1 : eng_song.chain[0];
    else if (!strcmp(what, "chain1")) *got = eng_song.chain[1] == 0xFF ? -1 : eng_song.chain[1];
    else if (!strcmp(what, "gcut")) *got = eng_live.g_cut;
    else if (!strcmp(what, "seed")) *got = (int)eng_song.seed;
    else if (!strcmp(what, "users")) *got = user_used;
    else if (!strcmp(what, "sounds")) *got = snd_count();
    else if (!strncmp(what, "hits", 4)) *got = (int)W.hits[atoi(what + 4) % NPART];
    else if (!strcmp(what, "browse")) *got = browse_i[ui.part];
    else if (!strcmp(what, "stage")) *got = G.scene;                               /* the game: its backdrop */
    else if (!strcmp(what, "zoom")) *got = (int)(G.cam_z * 100.0f + 0.5f);         /* the camera's zoom, x100 */
    else if (!strcmp(what, "power")) *got = G.pw;                                  /* the power-up showing */
    else if (!strcmp(what, "shake")) *got = G.shake_t ? G.shake_amp : 0;
    else if (!strcmp(what, "wx")) *got = G.wx;                                     /* weather: 0 clear, 1 rain, 2 snow, 3 both */
    else if (!strcmp(what, "freed")) *got = G.freed;                               /* hens let out of their cages */
    else if (!strcmp(what, "code")) *got = G.code;                                 /* the green code: glyphs last frame */
    else if (!strcmp(what, "seen")) *got = (int)G.seen;                            /* the villains so far (bits) */
    else if (!strcmp(what, "night")) *got = G.night;
    else if (!strcmp(what, "drops")) *got = G.drops;                               /* rain or snow drawn last frame */
    else if (!strcmp(what, "bolt")) *got = G.bolt_t;
    else if (!strcmp(what, "djfilt")) *got = eng_song.sg[SG_FILTER];
    else if (!strcmp(what, "pad")) *got = (int)eng_pad();                         /* the phone's effects pad (bits) */
    else if (!strcmp(what, "rects")) { *got = (int)g_nrect; g_nrect = 0; }        /* rectangles drawn since asked */
#if FM1B_MIRROR
    else if (!strcmp(what, "mirbehind")) *got = mir.behind;                       /* strips the computer lacks (bits) */
    else if (!strcmp(what, "mirknobs")) *got = (mir.behind & 0x7F00u) ? 1 : 0;      /* the knob rows behind on the computer (not the bottom line: its lights blink with the beat) */
    else if (!strcmp(what, "mirstrips")) { *got = (int)mir.strips; mir.strips = 0; } /* strips sent since asked */
#endif
    else if (!strcmp(what, "boss")) {
        int i; *got = 0;
        for (i = 0; i < NOBJ; i++) if (G.o[i].kind == O_FOE && IS_BOSS(G.o[i].sub)) *got = G.o[i].hp ? G.o[i].hp : 1;
    } else if (!strncmp(what, "catoff", 6)) *got = (int)G.cat_off[atoi(what + 6) % NCAT];
    else if (!strcmp(what, "saving")) *got = ui.saving;
    else if (!strcmp(what, "unsaved")) *got = song_dirty;
    else if (!strcmp(what, "drawus")) *got = (int)lag.draw_max;
    else if (!strcmp(what, "live")) *got = lv.on;                                  /* a viewer is watching */
    else if (!strcmp(what, "liveus")) *got = (int)lv.us_max;                       /* the live view's longest look, us */
    else if (!strcmp(what, "livebytes")) { *got = (int)lv.bytes; lv.bytes = 0; }    /* bytes sent since asked */
    else if (!strcmp(what, "liveframes")) { *got = (int)lv.frames; lv.frames = 0; }
    else if (!strcmp(what, "livewaits")) { *got = (int)lv.waits; lv.waits = 0; }    /* frames held back for room */
    else if (!strcmp(what, "liveavg")) { *got = lv.steps ? (int)(lv.us_sum / lv.steps) : 0; lv.us_sum = lv.steps = 0; }
    else if (!strcmp(what, "lagus")) *got = (int)lag.lag_max;
    else if (!strcmp(what, "voices")) *got = eng_voices();
    else if (!strcmp(what, "kb")) *got = ui.kb;
    else if (!strcmp(what, "kbpart")) *got = ui.kb_part;
    else if (!strcmp(what, "kboct")) *got = ui.kb_oct;
    else if (!strncmp(what, "kbnote", 6)) *got = kb_note(atoi(what + 6) % NKEYS);
    else if (!strncmp(what, "step", 4)) *got = eng_song.st[cur_sect()][ui.part][atoi(what + 4) & 31].f;
    else if (!strncmp(what, "pp", 2)) *got = eng_song.pp[ui.part][atoi(what + 2) % NPP];
    else if (!strncmp(what, "sg", 2)) *got = eng_song.sg[atoi(what + 2) % NSG];
    else if (!strncmp(what, "scp", 3)) *got = eng_song.scp[ui.part][atoi(what + 3) % NSCP];
    else return 0;
    return 1;
}
#endif
