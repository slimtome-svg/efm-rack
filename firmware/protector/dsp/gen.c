/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * PROTECTOR's generator: a whole song (every part's sound and pattern in the four sections, the chords, the effects)
 * or one part again, from a genre and a seed. The same seed gives the same song, so the 64 factory songs are only
 * their names, genres and seeds (factory.h). Portable: no screen, no buttons (the SMK-37 version uses it as it is).
 * The sections: A the groove, B a variation, C a breakdown (no kick, the pad up), D the peak (busier, fills). */
#pragma once
/* memset and memcpy: the host's from its C library; on the FM-1 there are no C library headers, and fm1-base's
 * bsp/chip/libc.c defines them (in the unity build, before the app), so declare them as it does */
#ifdef PLAT_HOST
#include <string.h>
#else
void *memset(void *d, int c, unsigned n);
void *memcpy(void *d, const void *s, unsigned n);
#endif
#include "song.h"

enum { G_TECHNO, G_ACID, G_HOUSE, G_ELECTRO, G_BREAKS, G_DNB, G_DUB, G_SYNTHWAVE, G_INDUSTRIAL, G_TRAP, G_HARDCORE,
       G_AMBIENT, G_EFUNK, G_BREAKCORE, G_GABBER, G_JUNGLE, G_GHETTO, G_MIAMI, G_FRENCH, G_SPEED, G_FOOTWORK,
       G_BOOMBAP, G_DRILL, NGENRE };
static const char *const GENRE_NAME[NGENRE] = {"TECHNO", "ACID", "HOUSE", "ELECTRO", "BREAKS", "DNB", "DUB",
                                               "SYNTHWAVE", "INDUSTRIAL", "TRAP", "HARDCORE", "AMBIENT",
                                               "ELECTROFUNK", "BREAKCORE", "GABBER", "JUNGLE", "GHETTO TECH",
                                               "MIAMI BASS", "FRENCHCORE", "SPEEDCORE", "FOOTWORK", "BOOM BAP",
                                               "DRILL"};
/* 0.2's styles (everything from ELECTRO FUNK on); the older twelve make exactly the songs they made in 0.1 */
#define G_NEW(g) ((g) >= G_EFUNK)
/* the hard ones: distorted kicks, dirt everywhere */
#define G_HARD(g) ((g) == G_HARDCORE || (g) == G_INDUSTRIAL || (g) == G_GABBER || (g) == G_FRENCH || (g) == G_SPEED \
                   || (g) == G_BREAKCORE)
/* the 808 ones: a long booming kick, a clap, cowbells */
#define G_808(g) ((g) == G_EFUNK || (g) == G_GHETTO || (g) == G_MIAMI)
/* the gabber family: the kick is the lead */
#define G_GABBERISH(g) ((g) == G_GABBER || (g) == G_FRENCH || (g) == G_SPEED)
/* 0.3.3's hip hop: trap (an older style, now with real 808s and hat rolls), boom bap and drill */
#define G_HIPHOP(g) ((g) == G_TRAP || (g) == G_BOOMBAP || (g) == G_DRILL)
/* the break ones: amen-style breaks */
#define G_BREAKY(g) ((g) == G_BREAKCORE || (g) == G_JUNGLE)

typedef struct { uint32_t s; } grng_t;
static uint32_t g_next(grng_t *r)
{
    uint32_t x = r->s ? r->s : 0x9e3779b9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return r->s = x;
}
static int g_int(grng_t *r, int lo, int hi) { return lo + (int)(g_next(r) % (uint32_t)(hi - lo + 1)); }
static int g_chance(grng_t *r, int pct) { return (int)(g_next(r) % 100u) < pct; }
static int g_pick(grng_t *r, const int8_t *a, int n) { return a[g_next(r) % (uint32_t)n]; }
static uint8_t g_c(int v) { return (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v); }

typedef struct {
    uint8_t bpm_lo, bpm_hi, swing, kick, bass, lead, pad, hats;
    int8_t scales[3];
} genre_t;
/* kick: 0 four on the floor, 1 broken (electro, breaks), 2 two-step (dnb), 3 half-time (trap, dub), 4 none-ish,
 *       5 an amen-style break (jungle, breakcore), 6 four on the floor with 16th kicks between (ghetto tech),
 *       7 footwork's stutter (kicks in threes, the clap on beat 3), 8 drill (sparse, off the beat, the snare on 3)
 * bass: 0 acid 16ths, 1 offbeat, 2 rolling, 3 long sub, 4 reese, 5 funk (syncopated octaves), 6 none (the kick
 *       is the bass), 7 808 booms (long notes off the beat, sliding), 8 the 808 on the kick (trap, boom bap, drill)
 * lead: 0 riff, 1 sparse stabs, 2 arp, 3 melody, 4 none
 * pad: 0 none, 1 stabs, 2 held chords
 * hats: 0 offbeats, 1 16ths, 2 shuffled, 3 trap rolls */
static const genre_t GENRE[NGENRE] = {
    {124, 134, 0, 0, 2, 1, 1, 1, {0, 2, 1}},       /* techno: minor, phrygian, dorian */
    {126, 138, 6, 0, 0, 0, 0, 1, {0, 2, 3}},       /* acid */
    {118, 126, 22, 0, 1, 3, 2, 0, {1, 0, 4}},      /* house */
    {116, 130, 8, 1, 2, 2, 0, 1, {0, 2, 3}},       /* electro */
    {126, 138, 18, 1, 4, 3, 2, 2, {0, 1, 5}},      /* breaks */
    {168, 176, 0, 2, 4, 1, 2, 1, {0, 1, 3}},       /* dnb */
    {68, 80, 12, 3, 3, 1, 1, 2, {1, 0, 5}},        /* dub */
    {96, 112, 0, 0, 2, 3, 2, 1, {0, 4, 6}},        /* synthwave */
    {128, 142, 0, 1, 2, 1, 0, 1, {2, 7, 0}},       /* industrial */
    {136, 150, 0, 3, 8, 3, 2, 3, {0, 3, 2}},       /* trap: half time, the 808 with the kick, hat rolls */
    {160, 180, 0, 0, 2, 2, 1, 1, {0, 3, 2}},       /* hardcore */
    {70, 92, 0, 4, 3, 3, 2, 2, {6, 4, 1}},         /* ambient */
    {106, 120, 16, 1, 5, 0, 1, 1, {0, 1, 5}},      /* electro funk: 808s, swung, a talking lead */
    {170, 200, 0, 5, 4, 1, 2, 1, {0, 2, 3}},       /* breakcore: the break chopped to bits */
    {165, 195, 0, 0, 6, 1, 0, 0, {0, 2, 3}},       /* gabber */
    {160, 174, 0, 5, 3, 1, 2, 1, {0, 1, 4}},       /* jungle: breaks over a deep sub */
    {140, 156, 0, 6, 1, 1, 1, 1, {0, 1, 5}},       /* ghetto tech */
    {126, 140, 14, 1, 7, 1, 1, 1, {0, 1, 5}},      /* miami bass */
    {190, 210, 0, 0, 1, 3, 2, 0, {0, 3, 2}},       /* frenchcore: gabber kicks, a bouncy offbeat bass */
    {130, 150, 0, 0, 6, 1, 0, 1, {2, 0, 3}},       /* speedcore: played at double SPEED, 260 to 300 */
    {156, 162, 0, 7, 3, 1, 1, 3, {0, 1, 4}},       /* footwork */
    {85, 95, 30, 1, 8, 1, 1, 2, {1, 0, 1}},        /* boom bap: dusty, swung, a jazzy stab */
    {138, 146, 0, 8, 8, 3, 2, 3, {3, 2, 0}},       /* drill: dark, sparse, sliding 808s */
};


/* a part's sound for this genre; vary = how far from the genre's usual */
static void gen_sound(song_t *s, int p, int genre, grng_t *r)
{
    static const int8_t PERCM[] = {M_STRK, M_BONK, M_ANVIL, M_RASP, M_CLANG, M_STRK, M_BONK};
    static const int8_t LEADM[] = {M_SCREAM, M_VOWL, M_GRIM, M_ACID, M_DRONE, M_SUPER, M_SCREAM};
    static const int8_t BASSM[] = {M_ACID, M_GRIM, M_DRONE, M_SUPER};
    static const int8_t PADM[] = {M_SUPER, M_SUPER, M_DRONE, M_VOWL, M_GRIM};
    const genre_t *G = &GENRE[genre];
    int hard = G_HARD(genre), soft = genre == G_AMBIENT || genre == G_DUB, m, i;
    uint8_t *q = s->pp[p];
    /* every setting to its plain value first */
#define PX_DEF(id, nm, lo, hi, def) q[id] = (uint8_t)(def);
    PART_PARAMS(PX_DEF)
#undef PX_DEF
    switch (p) {
    case PT_KICK:
        m = g_chance(r, genre == G_DUB || genre == G_TRAP ? 40 : 12) ? M_BONK : M_KICK;
        q[PP_MODEL] = (uint8_t)m;
        if (m == M_BONK) { q[PP_SHAPE] = (uint8_t)g_int(r, 0, 26); q[PP_COLOR] = g_c(g_int(r, 10, 60) + hard * 40); }
        else { q[PP_SHAPE] = (uint8_t)g_int(r, 30, 70); q[PP_COLOR] = g_c(hard ? g_int(r, 70, 120) : g_int(r, 0, 45)); }
        q[PP_SWEEP] = (uint8_t)g_int(r, 50, 85);
        q[PP_CONTOUR] = (uint8_t)g_int(r, 20, 75);
        q[PP_PITCH] = (uint8_t)(64 + g_int(r, -3, 3));
        q[PP_DECAY] = (uint8_t)(genre == G_TRAP || genre == G_DUB ? g_int(r, 95, 110) : g_int(r, 72, 92));
        q[PP_DRIVE] = g_c(hard ? g_int(r, 50, 100) : g_int(r, 0, 25));
        q[PP_LEVEL] = 110; q[PP_VERB] = (uint8_t)(soft ? 25 : 4);
        if (G_GABBERISH(genre)) {          /* the gabber kick: a long pitch dive, folded and driven to a roar */
            q[PP_MODEL] = M_KICK;
            q[PP_COLOR] = (uint8_t)g_int(r, 95, 127); q[PP_SHAPE] = (uint8_t)g_int(r, 55, 90);
            q[PP_SWEEP] = (uint8_t)g_int(r, 85, 112); q[PP_CONTOUR] = (uint8_t)g_int(r, 60, 105);
            q[PP_DECAY] = (uint8_t)(genre == G_SPEED ? g_int(r, 76, 88) : g_int(r, 88, 102));
            q[PP_DRIVE] = (uint8_t)g_int(r, 110, 127); q[PP_LEVEL] = 104;
        } else if (G_808(genre)) {         /* the 808: clean, round, a long boom */
            q[PP_MODEL] = M_KICK;
            q[PP_COLOR] = (uint8_t)g_int(r, 0, 14); q[PP_SHAPE] = (uint8_t)g_int(r, 20, 50);
            q[PP_SWEEP] = (uint8_t)g_int(r, 38, 60); q[PP_CONTOUR] = (uint8_t)g_int(r, 10, 40);
            q[PP_DECAY] = (uint8_t)(genre == G_MIAMI ? g_int(r, 106, 118) : g_int(r, 96, 110));
            q[PP_DRIVE] = (uint8_t)g_int(r, 0, 18);
        } else if (genre == G_BOOMBAP) {   /* boom bap: a thick, dusty kick */
            q[PP_MODEL] = M_KICK;
            q[PP_COLOR] = (uint8_t)g_int(r, 30, 60); q[PP_SHAPE] = (uint8_t)g_int(r, 45, 80);
            q[PP_SWEEP] = (uint8_t)g_int(r, 45, 65); q[PP_DECAY] = (uint8_t)g_int(r, 78, 92);
            q[PP_DRIVE] = (uint8_t)g_int(r, 20, 50); q[PP_CRUSH] = (uint8_t)g_int(r, 20, 50);
        } else if (G_NEW(genre)) {         /* a tight kick for the breaks and footwork */
            q[PP_MODEL] = M_KICK;
            q[PP_DECAY] = (uint8_t)(genre == G_FOOTWORK ? g_int(r, 90, 104) : g_int(r, 66, 80));
            q[PP_COLOR] = (uint8_t)g_int(r, 20, 60);
        }
        if (genre == G_TRAP || genre == G_DRILL) {   /* the trap kick: short and punchy, the 808 bass does the boom */
            q[PP_MODEL] = M_KICK;
            q[PP_COLOR] = (uint8_t)g_int(r, 10, 40); q[PP_SHAPE] = (uint8_t)g_int(r, 40, 70);
            q[PP_SWEEP] = (uint8_t)g_int(r, 60, 85); q[PP_DECAY] = (uint8_t)g_int(r, 66, 80);
            q[PP_DRIVE] = (uint8_t)g_int(r, 10, 40);
        }
        break;
    case PT_SNARE:
        m = genre == G_HOUSE || genre == G_TRAP || g_chance(r, 25) ? M_CLAP : g_chance(r, 15) ? M_BONK : M_SNARE;
        q[PP_MODEL] = (uint8_t)m;
        q[PP_COLOR] = (uint8_t)g_int(r, 30, 100);
        q[PP_SHAPE] = (uint8_t)(m == M_BONK ? g_int(r, 40, 70) : g_int(r, 30, 95));
        q[PP_SWEEP] = (uint8_t)g_int(r, 15, 70);
        q[PP_CONTOUR] = (uint8_t)g_int(r, 40, 110);
        q[PP_DECAY] = (uint8_t)g_int(r, 62, 82);
        q[PP_DRIVE] = g_c(hard ? g_int(r, 40, 90) : g_int(r, 0, 30));
        q[PP_VERB] = (uint8_t)g_int(r, 15, soft ? 80 : 40);
        q[PP_LEVEL] = 96;
        if (G_808(genre) || genre == G_FOOTWORK) { q[PP_MODEL] = M_CLAP; q[PP_DECAY] = (uint8_t)g_int(r, 64, 80); }
        if (G_BREAKY(genre)) {             /* the break's snare: bright, cracking, short */
            q[PP_MODEL] = M_SNARE;
            q[PP_COLOR] = (uint8_t)g_int(r, 70, 112); q[PP_SHAPE] = (uint8_t)g_int(r, 55, 100);
            q[PP_DECAY] = (uint8_t)g_int(r, 60, 74);
            q[PP_CRUSH] = g_c(genre == G_BREAKCORE ? g_int(r, 15, 70) : 0);
        }
        if (G_GABBERISH(genre)) { q[PP_MODEL] = M_CLAP; q[PP_DRIVE] = (uint8_t)g_int(r, 60, 110); }
        if (genre == G_BOOMBAP) {          /* a cracking, dusty snare, close up */
            q[PP_MODEL] = M_SNARE;
            q[PP_COLOR] = (uint8_t)g_int(r, 50, 90); q[PP_SHAPE] = (uint8_t)g_int(r, 40, 80);
            q[PP_DECAY] = (uint8_t)g_int(r, 66, 78); q[PP_CRUSH] = (uint8_t)g_int(r, 25, 55);
            q[PP_DRIVE] = (uint8_t)g_int(r, 10, 40); q[PP_VERB] = (uint8_t)g_int(r, 10, 30); q[PP_LEVEL] = 104;
        }
        if (genre == G_DRILL) {            /* drill's snare: a hard rim-shot snap */
            q[PP_MODEL] = (uint8_t)(g_chance(r, 50) ? M_SNARE : M_CLAP);
            q[PP_COLOR] = (uint8_t)g_int(r, 80, 120); q[PP_DECAY] = (uint8_t)g_int(r, 58, 70); q[PP_VERB] = (uint8_t)g_int(r, 20, 50);
        }
        break;
    case PT_HATS:
        q[PP_MODEL] = M_HATS;
        q[PP_COLOR] = (uint8_t)g_int(r, 55, 110);
        q[PP_SHAPE] = (uint8_t)g_int(r, 30, 100);
        q[PP_CONTOUR] = (uint8_t)g_int(r, 5, 50);
        q[PP_DECAY] = (uint8_t)g_int(r, 55, 80);
        q[PP_PAN] = (uint8_t)g_int(r, 50, 78);
        q[PP_LEVEL] = 78; q[PP_VERB] = 12;
        q[PP_CRUSH] = g_c(hard ? g_int(r, 0, 60) : 0);
        if (genre == G_BOOMBAP) { q[PP_CRUSH] = (uint8_t)g_int(r, 20, 50); q[PP_LEVEL] = 66; q[PP_DECAY] = (uint8_t)g_int(r, 50, 66); }
        if (genre == G_TRAP || genre == G_DRILL) { q[PP_DECAY] = (uint8_t)g_int(r, 48, 60); q[PP_COLOR] = (uint8_t)g_int(r, 85, 120); }
        break;
    case PT_PERC:
        m = g_pick(r, PERCM, (int)sizeof PERCM);
        q[PP_MODEL] = (uint8_t)m;
        q[PP_COLOR] = (uint8_t)g_int(r, 20, 110);
        q[PP_SHAPE] = (uint8_t)g_int(r, 10, 120);
        q[PP_SWEEP] = (uint8_t)g_int(r, 0, 60);
        q[PP_CONTOUR] = (uint8_t)g_int(r, 10, 90);
        q[PP_PITCH] = (uint8_t)(64 + g_int(r, -7, 7));
        q[PP_DECAY] = (uint8_t)g_int(r, 50, 85);
        q[PP_PAN] = (uint8_t)g_int(r, 30, 98);
        q[PP_VERB] = (uint8_t)g_int(r, 20, 60);
        q[PP_ECHO] = (uint8_t)(g_chance(r, 50) ? g_int(r, 20, 70) : 0);
        q[PP_LEVEL] = 84;
        if (G_808(genre)) {                /* the cowbell and the rim */
            q[PP_MODEL] = (uint8_t)(g_chance(r, 60) ? M_CLANG : M_BONK);
            q[PP_COLOR] = (uint8_t)g_int(r, 60, 100); q[PP_DECAY] = (uint8_t)g_int(r, 50, 70);
        }
        if (genre == G_FOOTWORK || genre == G_BREAKCORE) q[PP_CRUSH] = g_c(g_int(r, 0, 60));
        if (genre == G_BOOMBAP) {          /* a rim and a shaker sound, dusty */
            q[PP_MODEL] = (uint8_t)(g_chance(r, 60) ? M_BONK : M_RASP);
            q[PP_CRUSH] = (uint8_t)g_int(r, 20, 50); q[PP_ECHO] = 0; q[PP_VERB] = (uint8_t)g_int(r, 10, 30);
        }
        break;
    case PT_BASS:
        m = G->bass == 0 ? M_ACID : G->bass == 4 ? (g_chance(r, 70) ? M_SUPER : M_GRIM) : g_pick(r, BASSM, (int)sizeof BASSM);
        if (genre == G_ACID || genre == G_TECHNO) m = g_chance(r, genre == G_ACID ? 100 : 45) ? M_ACID : m;
        q[PP_MODEL] = (uint8_t)m;
        q[PP_OCT] = 2;
        q[PP_GLIDE] = (uint8_t)g_int(r, 10, 40);
        q[PP_GATE] = (uint8_t)g_int(r, 40, 64);
        q[PP_DECAY] = (uint8_t)g_int(r, 55, 80);
        q[PP_LEVEL] = 100; q[PP_VERB] = 4;
        if (m == M_ACID) {            /* the 303-style: a ladder that squelches, accents and slides */
            q[PP_COLOR] = (uint8_t)(g_chance(r, 70) ? g_int(r, 0, 10) : g_int(r, 100, 127));
            q[PP_SHAPE] = (uint8_t)g_int(r, 30, 80);
            q[PP_SWEEP] = (uint8_t)g_int(r, 60, 110);
            q[PP_CONTOUR] = (uint8_t)g_int(r, 20, 50);
            q[PP_CUT] = (uint8_t)g_int(r, 25, 55);
            q[PP_RES] = (uint8_t)g_int(r, 85, 118);
            q[PP_ENV] = (uint8_t)g_int(r, 55, 100);
            q[PP_DRIVE] = (uint8_t)g_int(r, 25, 75);
            q[PP_ECHO] = (uint8_t)(g_chance(r, 50) ? g_int(r, 10, 40) : 0);
        } else if (m == M_SUPER) {    /* the reese: detuned saws, dark */
            q[PP_COLOR] = (uint8_t)g_int(r, 40, 80);
            q[PP_SHAPE] = (uint8_t)g_int(r, 60, 110);
            q[PP_SWEEP] = 64; q[PP_CONTOUR] = (uint8_t)g_int(r, 0, 30);
            q[PP_CUT] = (uint8_t)g_int(r, 45, 75); q[PP_RES] = (uint8_t)g_int(r, 10, 50); q[PP_ENV] = (uint8_t)g_int(r, 10, 40);
            q[PP_DRIVE] = (uint8_t)g_int(r, 30, 70); q[PP_GATE] = 80; q[PP_DECAY] = 70;
        } else {
            q[PP_COLOR] = (uint8_t)g_int(r, 10, 70);
            q[PP_SHAPE] = (uint8_t)g_int(r, 0, 80);
            q[PP_SWEEP] = (uint8_t)g_int(r, 10, 60);
            q[PP_CONTOUR] = (uint8_t)g_int(r, 20, 100);
            q[PP_CUT] = (uint8_t)g_int(r, 50, 95); q[PP_RES] = (uint8_t)g_int(r, 10, 60); q[PP_ENV] = (uint8_t)g_int(r, 20, 70);
            q[PP_DRIVE] = g_c(g_int(r, 0, 40) + hard * 40);
        }
        if (G->bass == 3) { q[PP_GATE] = 110; q[PP_DECAY] = 85; q[PP_CUT] = (uint8_t)g_int(r, 40, 70); }
        if (G->bass == 7 || genre == G_EFUNK || genre == G_JUNGLE || genre == G_FOOTWORK) {
            /* the 808 bass and the deep sub: a plain triangle, the filter low, long, sliding */
            q[PP_MODEL] = M_GRIM;
            q[PP_COLOR] = 0; q[PP_SHAPE] = 0; q[PP_SWEEP] = 64; q[PP_CONTOUR] = (uint8_t)g_int(r, 0, 12);
            q[PP_CUT] = (uint8_t)g_int(r, 30, 52); q[PP_RES] = (uint8_t)g_int(r, 0, 20); q[PP_ENV] = (uint8_t)g_int(r, 0, 20);
            q[PP_DRIVE] = (uint8_t)g_int(r, 0, genre == G_EFUNK ? 40 : 20);
            q[PP_GATE] = (uint8_t)(G->bass == 5 ? g_int(r, 40, 60) : 100); q[PP_DECAY] = (uint8_t)(G->bass == 5 ? 70 : 92);
            q[PP_GLIDE] = (uint8_t)g_int(r, 20, 50); q[PP_LEVEL] = 108;
            if (genre == G_JUNGLE || genre == G_FOOTWORK) { q[PP_CUT] = (uint8_t)g_int(r, 44, 66); q[PP_LEVEL] = 118; }
            if (genre == G_EFUNK && g_chance(r, 40)) {   /* or a funky synth bass */
                q[PP_MODEL] = M_ACID; q[PP_CUT] = (uint8_t)g_int(r, 35, 55); q[PP_RES] = (uint8_t)g_int(r, 30, 70);
                q[PP_ENV] = (uint8_t)g_int(r, 40, 80); q[PP_COLOR] = (uint8_t)g_int(r, 0, 10);
            }
        }
        if (genre == G_FRENCH) { q[PP_DRIVE] = (uint8_t)g_int(r, 50, 90); q[PP_GATE] = 36; q[PP_DECAY] = 62; }
        if (G->bass == 8) {                /* the 808: a sine with a little pitch drop, long, gliding (drill slides far) */
            q[PP_MODEL] = M_GRIM;
            q[PP_COLOR] = 0; q[PP_SHAPE] = 0; q[PP_SWEEP] = 64; q[PP_CONTOUR] = (uint8_t)g_int(r, 0, 8);
            q[PP_CUT] = (uint8_t)g_int(r, 34, 50); q[PP_RES] = (uint8_t)g_int(r, 0, 12); q[PP_ENV] = (uint8_t)g_int(r, 0, 12);
            q[PP_DRIVE] = (uint8_t)g_int(r, genre == G_BOOMBAP ? 0 : 15, genre == G_BOOMBAP ? 15 : 45);
            q[PP_GATE] = (uint8_t)(genre == G_BOOMBAP ? g_int(r, 50, 70) : 110);
            q[PP_DECAY] = (uint8_t)(genre == G_BOOMBAP ? 74 : g_int(r, 94, 104));
            q[PP_GLIDE] = (uint8_t)(genre == G_DRILL ? g_int(r, 50, 80) : g_int(r, 25, 45)); q[PP_LEVEL] = 114;
        }
        break;
    case PT_LEAD:
        m = G->lead == 2 && g_chance(r, 50) ? M_ACID : g_pick(r, LEADM, (int)sizeof LEADM);
        if (genre == G_SYNTHWAVE && g_chance(r, 50)) m = M_SUPER;
        if (G_808(genre) || genre == G_FOOTWORK) m = g_chance(r, 70) ? M_VOWL : M_SUPER;   /* the talking lead */
        if (G_GABBERISH(genre) || genre == G_BREAKCORE) m = g_chance(r, 60) ? M_SCREAM : genre == G_FRENCH ? M_SUPER : M_GRIM;
        q[PP_MODEL] = (uint8_t)m;
        q[PP_OCT] = 2;
        q[PP_COLOR] = (uint8_t)g_int(r, 20, 110);
        q[PP_SHAPE] = (uint8_t)g_int(r, 20, 110);
        q[PP_SWEEP] = (uint8_t)g_int(r, 0, 70);
        q[PP_CONTOUR] = (uint8_t)g_int(r, 20, 90);
        q[PP_CUT] = (uint8_t)g_int(r, 70, 115); q[PP_RES] = (uint8_t)g_int(r, 10, 70); q[PP_ENV] = (uint8_t)g_int(r, 10, 60);
        q[PP_DRIVE] = g_c(m == M_SCREAM ? g_int(r, 40, 90) : g_int(r, 0, 40) + hard * 30);
        q[PP_DECAY] = (uint8_t)g_int(r, 60, 90);
        q[PP_GATE] = (uint8_t)g_int(r, 40, 80);
        q[PP_GLIDE] = (uint8_t)g_int(r, 10, 50);
        q[PP_VERB] = (uint8_t)g_int(r, 25, 70);
        q[PP_ECHO] = (uint8_t)g_int(r, 15, 70);
        q[PP_LEVEL] = 82; q[PP_PAN] = (uint8_t)g_int(r, 54, 74);
        if (m == M_ACID) { q[PP_CUT] = (uint8_t)g_int(r, 40, 70); q[PP_RES] = (uint8_t)g_int(r, 80, 110); q[PP_ENV] = 80; q[PP_OCT] = 3; }
        if (genre == G_BOOMBAP) {          /* a dusty sampled stab: warm, low, crushed */
            q[PP_MODEL] = (uint8_t)(g_chance(r, 50) ? M_SUPER : M_VOWL);
            q[PP_CUT] = (uint8_t)g_int(r, 50, 75); q[PP_RES] = (uint8_t)g_int(r, 0, 30); q[PP_CRUSH] = (uint8_t)g_int(r, 20, 50);
            q[PP_DRIVE] = (uint8_t)g_int(r, 0, 25); q[PP_GATE] = (uint8_t)g_int(r, 30, 50); q[PP_ECHO] = (uint8_t)g_int(r, 0, 30);
        }
        if (genre == G_DRILL || genre == G_TRAP) {   /* a dark bell or a thin pluck, with space around it */
            q[PP_MODEL] = (uint8_t)(g_chance(r, 50) ? M_CLANG : g_chance(r, 50) ? M_SUPER : M_VOWL);
            q[PP_VERB] = (uint8_t)g_int(r, 50, 90); q[PP_ECHO] = (uint8_t)g_int(r, 20, 60); q[PP_OCT] = 3;
            if (genre == G_DRILL) q[PP_CUT] = (uint8_t)g_int(r, 55, 85);
        }
        if (m == M_VOWL && G_NEW(genre)) {   /* talking, vocoder-ish: the vowel moves with each note */
            q[PP_SWEEP] = (uint8_t)g_int(r, 80, 120); q[PP_CONTOUR] = (uint8_t)g_int(r, 50, 100);
            q[PP_GATE] = (uint8_t)g_int(r, 30, 55); q[PP_ECHO] = (uint8_t)g_int(r, 10, 40);
        }
        break;
    case PT_PAD:
        m = g_pick(r, PADM, (int)sizeof PADM);
        q[PP_MODEL] = (uint8_t)m;
        q[PP_OCT] = 2;
        q[PP_COLOR] = (uint8_t)g_int(r, 40, 100);
        q[PP_SHAPE] = (uint8_t)g_int(r, 40, 110);
        q[PP_SWEEP] = (uint8_t)g_int(r, 30, 90);
        q[PP_CONTOUR] = (uint8_t)g_int(r, 50, 120);
        q[PP_ATTACK] = (uint8_t)(G->pad == 1 ? g_int(r, 0, 10) : g_int(r, 40, 75));
        q[PP_DECAY] = (uint8_t)(G->pad == 1 ? g_int(r, 55, 75) : g_int(r, 85, 105));
        q[PP_CUT] = (uint8_t)g_int(r, 60, 100); q[PP_RES] = (uint8_t)g_int(r, 0, 40); q[PP_ENV] = (uint8_t)(G->pad == 1 ? g_int(r, 30, 70) : g_int(r, 0, 25));
        q[PP_GATE] = (uint8_t)(G->pad == 1 ? 40 : 110);
        q[PP_VERB] = (uint8_t)g_int(r, 50, 100);
        q[PP_ECHO] = (uint8_t)(G->pad == 1 ? g_int(r, 30, 70) : g_int(r, 0, 20));
        q[PP_LEVEL] = 66;
        if (genre == G_BOOMBAP) { q[PP_CRUSH] = (uint8_t)g_int(r, 20, 45); q[PP_CUT] = (uint8_t)g_int(r, 50, 75); }   /* jazzy keys off a record */
        if (genre == G_DRILL) { q[PP_CUT] = (uint8_t)g_int(r, 45, 70); q[PP_LEVEL] = 60; }       /* dark strings */
        break;
    default:   /* the FX part: zaps and bytebeat */
        m = g_chance(r, 70) ? M_ZAP : M_BYTE;
        q[PP_MODEL] = (uint8_t)m;
        q[PP_COLOR] = (uint8_t)g_int(r, 0, 127);
        q[PP_SHAPE] = (uint8_t)g_int(r, 20, 100);
        q[PP_SWEEP] = (uint8_t)g_int(r, 30, 100);
        q[PP_CONTOUR] = (uint8_t)g_int(r, 20, 100);
        q[PP_DECAY] = (uint8_t)g_int(r, 70, 100);
        q[PP_GATE] = 60;
        q[PP_VERB] = (uint8_t)g_int(r, 40, 90); q[PP_ECHO] = (uint8_t)g_int(r, 20, 80);
        q[PP_LEVEL] = 60; q[PP_PAN] = (uint8_t)g_int(r, 30, 98);
        break;
    }
    /* the drums' B side (MORPH): the same drum, pushed somewhere else */
    if (PART_IS_DRUM(p)) {
        q[PP_BCOLOR] = g_c(q[PP_COLOR] + g_int(r, -40, 60));
        q[PP_BSHAPE] = g_c(q[PP_SHAPE] + g_int(r, -40, 40));
        q[PP_BSWEEP] = g_c(q[PP_SWEEP] + g_int(r, -30, 40));
        q[PP_BCONTOUR] = g_c(q[PP_CONTOUR] + g_int(r, -30, 40));
        q[PP_BPITCH] = g_c(q[PP_PITCH] + g_int(r, -7, 5));
        q[PP_BDECAY] = g_c(q[PP_DECAY] + g_int(r, -25, 20));
    } else {
        for (i = PP_BCOLOR; i <= PP_BDECAY; i++) q[i] = q[PP_COLOR + (i - PP_BCOLOR)];
    }
    q[PP_M1] = q[PP_M2] = q[PP_M3] = q[PP_M4] = 64;
}

/* ---------------------------------------------------------------- patterns --- */
static void st_hit(step_t *st, int i, int v, int n) { st[i].f = (uint8_t)((st[i].f & ~SF_VEL) | (unsigned)v); st[i].n = (int8_t)n; }

static void gen_drums(song_t *s, int sect, int genre, grng_t *r)
{
    const genre_t *G = &GENRE[genre];
    step_t *K = s->st[sect][PT_KICK], *S = s->st[sect][PT_SNARE], *H = s->st[sect][PT_HATS], *P = s->st[sect][PT_PERC];
    int i, peak = sect == 3, brk = sect == 2;
    memset(K, 0, sizeof(step_t) * NSTEP); memset(S, 0, sizeof(step_t) * NSTEP);
    memset(H, 0, sizeof(step_t) * NSTEP); memset(P, 0, sizeof(step_t) * NSTEP);
    /* the kick */
    if (!brk) switch (G->kick) {
    case 0: for (i = 0; i < 16; i += 4) st_hit(K, i, 3, 0);
        if (peak || g_chance(r, 30)) st_hit(K, 14 + g_int(r, 0, 1), 1, 0);
        break;
    case 1: { static const uint8_t PAT[4][4] = {{0, 6, 10, 255}, {0, 3, 10, 255}, {0, 7, 10, 13}, {0, 10, 11, 255}};
        const uint8_t *pt = PAT[g_int(r, 0, 3)];
        for (i = 0; i < 4; i++) if (pt[i] < 16) st_hit(K, pt[i], i ? 2 : 3, 0);
        if (peak) st_hit(K, 8, 2, 0);
        break; }
    case 2: st_hit(K, 0, 3, 0); st_hit(K, 10, 2, 0); if (g_chance(r, 50) || peak) st_hit(K, 7, 1, 0); break;
    case 3: st_hit(K, 0, 3, 0); if (g_chance(r, 70)) st_hit(K, g_int(r, 0, 1) ? 10 : 11, 2, 0); if (g_chance(r, 40) || peak) st_hit(K, 14, 2, 0);
        if (genre == G_TRAP) {          /* trap: the kick (and its 808) bounce around the snare */
            static const uint8_t TP[4][3] = {{3, 7, 255}, {6, 255, 255}, {3, 11, 13}, {7, 9, 255}};
            const uint8_t *tp = TP[g_int(r, 0, 3)];
            for (i = 0; i < 3; i++) if (tp[i] < 16) st_hit(K, tp[i], 2, 0);
        }
        break;
    case 8: { /* drill: sparse, off the beat */
        static const uint8_t DR[4][4] = {{0, 6, 11, 255}, {0, 3, 10, 14}, {0, 7, 11, 255}, {0, 5, 10, 13}};
        const uint8_t *dr = DR[g_int(r, 0, 3)];
        for (i = 0; i < 4; i++) if (dr[i] < 16) st_hit(K, dr[i], i ? 2 : 3, 0);
        break; }
    case 5:   /* the break: kick, kick ... kick kick */
        st_hit(K, 0, 3, 0); st_hit(K, 2, 2, 0); st_hit(K, 10, 3, 0); if (g_chance(r, 60)) st_hit(K, 11, 2, 0);
        break;
    case 6:   /* ghetto tech: four on the floor and 16ths between */
        for (i = 0; i < 16; i += 4) st_hit(K, i, 3, 0);
        st_hit(K, 7, 2, 0); st_hit(K, 14, 2, 0);
        if (g_chance(r, 50)) st_hit(K, 10, 1, 0);
        if (peak) { st_hit(K, 13, 2, 0); st_hit(K, 15, 2, 0); }
        break;
    case 7: { /* footwork: the stutter, kicks in threes */
        static const uint8_t FW[3][6] = {{0, 3, 6, 10, 13, 255}, {0, 3, 7, 10, 12, 14}, {0, 2, 6, 9, 12, 15}};
        const uint8_t *fw = FW[g_int(r, 0, 2)];
        for (i = 0; i < 6; i++) if (fw[i] < 16) st_hit(K, fw[i], i ? 2 : 3, 0);
        break; }
    default: if (g_chance(r, 60)) st_hit(K, 0, 2, 0); break;
    }
    /* the snare or clap */
    if (G->kick == 3 || G->kick == 7 || G->kick == 8) { st_hit(S, 8, 3, 0); if (g_chance(r, 40)) st_hit(S, 15, 1, 0); }
    else if (G->kick == 5) {   /* the break's snares: the backbeat and its ghosts */
        st_hit(S, 4, 3, 0); st_hit(S, 7, 1, 0); st_hit(S, 9, 1, 0); st_hit(S, 12, 3, 0);
        if (g_chance(r, 60)) st_hit(S, 15, 1, 0);
    } else if (G_GABBERISH(genre)) { if (g_chance(r, 60)) st_hit(S, 12, 2, 0); if (g_chance(r, 30)) st_hit(S, 4, 1, 0); }
    else if (G->kick == 4) { if (g_chance(r, 70)) st_hit(S, 12, 2, 0); }
    else { st_hit(S, 4, 3, 0); st_hit(S, 12, 3, 0);
        if (g_chance(r, 45)) st_hit(S, g_int(r, 0, 1) ? 7 : 14, 1, 0);
        if (genre == G_DNB && g_chance(r, 50)) { S[12].f = 0; st_hit(S, 12, 3, 0); st_hit(S, 15, 1, 0); }
    }
    if (peak) { st_hit(S, 15, 2, 0); S[15].f |= 1u << SF_RAT_SH; }
    if (G_GABBERISH(genre) && peak) { st_hit(K, 14, 2, 0); st_hit(K, 15, 2, 0); K[15].f |= 1u << SF_RAT_SH; }   /* the kick rolls in */
    if (brk) for (i = 0; i < 16; i++) if (S[i].f && i != 12) S[i].f = 0;
    /* the hats */
    for (i = 0; i < 16; i++) {
        int v = 0;
        switch (G->hats) {
        case 0: v = (i & 3) == 2 ? 2 : (g_chance(r, 20) && (i & 1) ? 1 : 0); break;
        case 1: v = (i & 1) ? (g_chance(r, 70) ? 1 : 0) : 2; if ((i & 3) == 2) v = 3; break;
        case 2: v = (i & 1) ? (g_chance(r, 45) ? 1 : 0) : 2; break;
        default: v = (i & 1) ? (g_chance(r, 30) ? 1 : 0) : 2; if (g_chance(r, 20)) H[i].f |= (uint8_t)(g_int(r, 1, 3) << SF_RAT_SH); break;
        }
        if (brk && (i & 3) != 0) v = v ? 1 : 0;   /* breaks: the hats off the beat soft (as 0.1 played it) */
        if (v) st_hit(H, i, v, 0);
        if (v && (i & 3) == 2 && G->hats != 3 && g_chance(r, genre == G_HOUSE ? 80 : 20)) H[i].f |= SF_SLIDE;   /* open */
    }
    if (peak) for (i = 1; i < 16; i += 2) if (!H[i].f) st_hit(H, i, 1, 0);
    if (genre == G_TRAP || genre == G_DRILL) {   /* the hat rolls: 16ths breaking into 32nds and triplets */
        for (i = 0; i < 16; i++) {
            if (genre == G_DRILL && (i & 1) && g_chance(r, 55)) { H[i].f = 0; continue; }   /* drill: skippy */
            if (g_chance(r, (i & 7) >= 6 ? 55 : 22)) {
                if (!H[i].f) st_hit(H, i, 1, 0);
                H[i].f = (uint8_t)((H[i].f & ~SF_RAT) | (unsigned)g_int(r, 1, 3) << SF_RAT_SH);
            }
        }
    }
    /* the percussion: syncopated, pitched about */
    {
        int n = g_int(r, 3, 6) + peak * 2;
        for (i = 0; i < n; i++) {
            int at = g_int(r, 0, 15);
            if ((at & 3) == 0 && g_chance(r, 70)) at++;
            st_hit(P, at, g_chance(r, 30) ? 3 : g_chance(r, 50) ? 2 : 1, g_int(r, -3, 5));
            if (g_chance(r, 12)) P[at].f |= SF_CHANCE;
        }
    }
    /* sixteen steps doubled to thirty-two, the second half a little different */
    for (i = 0; i < 16; i++) {
        K[i + 16] = K[i]; S[i + 16] = S[i]; H[i + 16] = H[i]; P[i + 16] = P[i];
    }
    if (!brk && G->kick != 4 && g_chance(r, 60)) st_hit(S, 30 + g_int(r, 0, 1), 2, 0);
    if (G->kick == 8 && !brk) {          /* drill's second bar: the snare late, the kick moved */
        S[24].f = 0; st_hit(S, g_int(r, 0, 1) ? 27 : 28, 3, 0);
        if (g_chance(r, 50)) { K[16 + 11].f = 0; st_hit(K, 16 + 13, 2, 0); }
    }
    if (G->kick == 5) {        /* the break's second bar: its own ending */
        if (!brk) { K[26].f = 0; st_hit(K, 27, 2, 0); }
        st_hit(S, 25, 1, 0); st_hit(S, 28, 3, 0); st_hit(S, 31, 1, 0);
    }
    if (genre == G_BREAKCORE || genre == G_FOOTWORK) {   /* chopped: snare rolls, stutters, beats out of place */
        int n = genre == G_BREAKCORE ? g_int(r, 3, 6) + peak * 3 : g_int(r, 2, 4);
        for (i = 0; i < n; i++) {
            int a = g_int(r, 0, 31);
            step_t *T = genre == G_FOOTWORK && g_chance(r, 50) ? K : S;
            if (!T[a].f) st_hit(T, a, g_int(r, 1, 3), 0);
            T[a].f |= (uint8_t)(g_int(r, 1, 3) << SF_RAT_SH);
        }
        if (genre == G_BREAKCORE && g_chance(r, 70)) {   /* a beat of the second bar swapped with one of the first */
            int a = g_int(r, 0, 3) * 4, b = 16 + g_int(r, 0, 3) * 4, k;
            for (k = 0; k < 4; k++) {
                step_t t = K[a + k]; K[a + k] = K[b + k]; K[b + k] = t;
                t = S[a + k]; S[a + k] = S[b + k]; S[b + k] = t;
            }
        }
    }
    if (g_chance(r, 50)) { int a = 16 + g_int(r, 0, 15); st_hit(P, a, 2, g_int(r, -2, 7)); }
}

static void gen_bass(song_t *s, int sect, int genre, grng_t *r)
{
    const genre_t *G = &GENRE[genre];
    step_t *B = s->st[sect][PT_BASS];
    static const int8_t NOTES[] = {0, 0, 0, 0, 7, 3, 2, -3, 4, 0, 5, 7};
    int i;
    memset(B, 0, sizeof(step_t) * NSTEP);
    switch (sect == 2 ? 3 : G->bass) {
    case 0:   /* acid: a 16-step line of accents, slides and octaves */
        for (i = 0; i < 16; i++) {
            if (g_chance(r, 28)) continue;
            st_hit(B, i, g_chance(r, 30) ? 3 : 2, g_pick(r, NOTES, (int)sizeof NOTES) + (g_chance(r, 20) ? 7 : 0));
            if (g_chance(r, 25)) B[i].f |= SF_SLIDE;
        }
        break;
    case 1:   /* offbeat */
        for (i = 2; i < 16; i += 4) { st_hit(B, i, 2, g_chance(r, 75) ? 0 : g_pick(r, NOTES, (int)sizeof NOTES)); }
        if (g_chance(r, 50)) st_hit(B, 15, 1, 7);
        break;
    case 2:   /* rolling 16ths, off the kick */
        for (i = 0; i < 16; i++) {
            if ((i & 3) == 0 || g_chance(r, 15)) continue;
            st_hit(B, i, (i & 3) == 2 ? 2 : 1, g_chance(r, 80) ? 0 : g_pick(r, NOTES, (int)sizeof NOTES));
        }
        break;
    case 3:   /* long notes on the bar */
        st_hit(B, 0, 2, 0); B[0].f |= SF_TIE;
        if (g_chance(r, 60)) st_hit(B, 10, 1, g_pick(r, NOTES, (int)sizeof NOTES));
        break;
    case 5:   /* funk: the root and its octave, bouncing off the beat */
        { static const uint8_t AT[8] = {0, 3, 6, 8, 10, 11, 13, 14};
          for (i = 0; i < 8; i++) {
              int a = AT[i];
              if (i && g_chance(r, 30)) continue;
              st_hit(B, a, a == 0 ? 3 : (a & 1) ? 1 : 2,
                     (a == 3 || a == 11) ? 7 : g_chance(r, 70) ? 0 : g_pick(r, NOTES, (int)sizeof NOTES));
              if (a == 14 && g_chance(r, 50)) B[a].f |= SF_SLIDE;
          } }
        break;
    case 6:   /* none: the kick is the bass */
        break;
    case 8: { /* the 808 with the kick: a long note on each kick, sliding between (drill: big jumps) */
        static const int8_t JUMP[] = {0, 0, -2, 3, 5, 7, -5, 12, 0, 10};
        const step_t *K = s->st[sect][PT_KICK];
        int n = 0;
        for (i = 0; i < 16; i++) {
            if (!(K[i].f & SF_VEL)) continue;
            st_hit(B, i, i ? 2 : 3, !n ? 0 : genre == G_DRILL ? g_pick(r, JUMP, (int)sizeof JUMP)
                                          : g_chance(r, 70) ? 0 : g_pick(r, NOTES, (int)sizeof NOTES));
            if (genre != G_BOOMBAP) B[i].f |= SF_TIE;
            if (n && (genre == G_DRILL ? g_chance(r, 70) : g_chance(r, 30))) B[i].f |= SF_SLIDE;
            n++;
        }
        if (!n) { st_hit(B, 0, 3, 0); B[0].f |= SF_TIE; }
        break; }
    case 7:   /* the 808 booms: long, off the beat, sliding down */
        st_hit(B, 0, 3, 0); B[0].f |= SF_TIE;
        st_hit(B, g_int(r, 0, 1) ? 6 : 7, 2, g_pick(r, NOTES, (int)sizeof NOTES));
        if (g_chance(r, 60)) { st_hit(B, 10, 2, g_chance(r, 50) ? 0 : -3); B[10].f |= SF_SLIDE; }
        if (g_chance(r, 50)) st_hit(B, 14, 1, 7);
        break;
    default:  /* the reese: held, moving */
        st_hit(B, 0, 2, 0); B[0].f |= SF_TIE;
        st_hit(B, 6, 2, g_chance(r, 50) ? 0 : -2); B[6].f |= SF_SLIDE;
        if (g_chance(r, 60)) { st_hit(B, 11, 2, g_pick(r, NOTES, (int)sizeof NOTES)); B[11].f |= SF_SLIDE; }
        break;
    }
    for (i = 0; i < 16; i++) B[i + 16] = B[i];
    if (sect == 1 || sect == 3) for (i = 24; i < 32; i++) if (B[i].f && g_chance(r, 50)) B[i].n = (int8_t)(B[i].n + g_int(r, -2, 3));
}

static void gen_lead(song_t *s, int sect, int genre, grng_t *r)
{
    const genre_t *G = &GENRE[genre];
    step_t *L = s->st[sect][PT_LEAD];
    static const int8_t TONES[] = {0, 2, 4, 7, 4, 2, 9, 6, 1, 5};
    int i, style = G->lead, len = 8;
    memset(L, 0, sizeof(step_t) * NSTEP);
    if (style == 4) return;
    if (sect == 0 && g_chance(r, 30)) style = 1;
    switch (style) {
    case 0: case 3: {   /* a motif of eight steps, played, then answered */
        int dens = style == 0 ? 60 : 45;
        for (i = 0; i < len; i++)
            if (g_chance(r, dens) || i == 0) {
                st_hit(L, i, g_chance(r, 30) ? 3 : 2, g_pick(r, TONES, (int)sizeof TONES) + (g_chance(r, 15) ? 7 : 0));
                if (g_chance(r, 20)) L[i].f |= SF_SLIDE;
                if (style == 3 && g_chance(r, 30)) L[i].f |= SF_TIE;
            }
        for (i = 0; i < 8; i++) L[i + 8] = L[i];
        for (i = 8; i < 16; i++) if (L[i].f && g_chance(r, 40)) L[i].n = (int8_t)(L[i].n + g_int(r, -2, 2));
        break;
    }
    case 1:   /* stabs */
        for (i = 0; i < 16; i++) if (g_chance(r, 18)) st_hit(L, i, 2, g_pick(r, TONES, 4));
        break;
    default:  /* an arpeggio */
        for (i = 0; i < 16; i++) st_hit(L, i, (i & 3) ? 1 : 3, TONES[(i * g_int(r, 1, 3)) % 4] + ((i & 4) ? 7 : 0));
        break;
    }
    for (i = 0; i < 16; i++) L[i + 16] = L[i];
    if (sect != 0) for (i = 16; i < 32; i++) if (g_chance(r, 25)) { if (L[i].f) L[i].n = (int8_t)(L[i].n + g_int(r, -2, 4)); }
}

static void gen_pad(song_t *s, int sect, int genre, grng_t *r)
{
    const genre_t *G = &GENRE[genre];
    step_t *P = s->st[sect][PT_PAD];
    int i, style = sect == 2 ? 2 : G->pad;
    memset(P, 0, sizeof(step_t) * NSTEP);
    if (style == 0) return;
    if (style == 2) {   /* held chords, one a bar (RATE quarter notes: four steps a bar) */
        for (i = 0; i < 16; i += 4) st_hit(P, i, 2, g_chance(r, 15) ? 1 : 0);
    } else {            /* stabs on the off-beats */
        for (i = 0; i < 16; i++) if ((i % 3 == 2 && g_chance(r, 50)) || (i == 0 && g_chance(r, 40))) st_hit(P, i, 2, 0);
    }
    for (i = 0; i < 16; i++) P[i + 16] = P[i];
    (void)r;
}

static void gen_fx(song_t *s, int sect, grng_t *r)
{
    step_t *F = s->st[sect][PT_FX];
    memset(F, 0, sizeof(step_t) * NSTEP);
    if (g_chance(r, 70)) st_hit(F, 12 + g_int(r, 0, 3), 2, g_int(r, -3, 7));   /* a zap into the bar */
    if (sect == 2 || sect == 3 || g_chance(r, 30)) st_hit(F, g_int(r, 16, 31), 2, g_int(r, 0, 7));
    if (g_chance(r, 15)) F[g_int(r, 0, 31)].f |= 1u;
}

/* the play settings of a part: length, rate, order (the patterns are written for these) */
static void gen_play(song_t *s, int p, int genre, grng_t *r)
{
    uint8_t *q = s->pp[p];
    q[PP_LEN] = (uint8_t)(p == PT_PAD ? 16 : 32);
    q[PP_RATE] = (uint8_t)(p == PT_PAD && GENRE[genre].pad == 2 ? 0 : 4);   /* 4: 16ths; 0: quarter notes */
    if (p == PT_PAD && GENRE[genre].pad == 2) q[PP_GATE] = 120;
    q[PP_DIR] = DIR_FWD;
    q[PP_HEADS] = 1;
    q[PP_SPD2] = q[PP_SPD3] = HEAD_SAME;
    q[PP_MUTATE] = 0;
    q[PP_SHIFT] = 0;
    if (p == PT_PERC && g_chance(r, 30)) q[PP_LEN] = (uint8_t)(g_chance(r, 50) ? 12 : 20);   /* a polymeter */
    if (p == PT_PERC && g_chance(r, 15)) q[PP_DIR] = DIR_PING;
    if (p == PT_HATS && genre == G_TRAP) q[PP_RATE] = 4;
    if (genre == G_TRAP && p != PT_HATS && p != PT_PAD) q[PP_RATE] = 2;   /* half-time: eighths */
    if (genre == G_AMBIENT && p == PT_LEAD) { q[PP_RATE] = 2; q[PP_DIR] = g_chance(r, 50) ? DIR_DRUNK : DIR_FWD; }
    if ((genre == G_DNB || G_BREAKY(genre)) && (p == PT_BASS || p == PT_PAD)) q[PP_RATE] = p == PT_PAD ? 0 : 2;
}

static void gen_part(song_t *s, int p, int genre, uint32_t seed, int sound_too)
{
    grng_t r;
    int sect;
    r.s = seed * 2654435761u + (uint32_t)p * 40503u + 7u;
    if (sound_too) gen_sound(s, p, genre, &r);
    gen_play(s, p, genre, &r);
    for (sect = 0; sect < NSECT; sect++) {
        grng_t rr;
        rr.s = r.s + (uint32_t)sect * 7919u;
        if (PART_IS_DRUM(p)) {   /* the drums are made together: keep the others' patterns as they are */
            step_t keep[NPART][NSTEP];
            int k;
            memcpy(keep, s->st[sect], sizeof keep);
            gen_drums(s, sect, genre, &rr);
            for (k = 0; k < PT_BASS; k++) if (k != p) memcpy(s->st[sect][k], keep[k], sizeof keep[k]);
        } else if (p == PT_BASS) gen_bass(s, sect, genre, &rr);
        else if (p == PT_LEAD) gen_lead(s, sect, genre, &rr);
        else if (p == PT_PAD) gen_pad(s, sect, genre, &rr);
        else gen_fx(s, sect, &rr);
    }
    lock_clear(s, 0, p, -1); lock_clear(s, 1, p, -1); lock_clear(s, 2, p, -1); lock_clear(s, 3, p, -1);
}

/* scene B: the same song somewhere else (brighter, wetter, the drums pushed, a phaser) */
static void gen_scene_b(song_t *s, grng_t *r)
{
    int p, i;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NSCP; i++) {
            int k = SCENE_PP[i], v = s->pp[p][k];
            if (k == PP_CUT) v += g_int(r, 10, 40);
            else if (k == PP_VERB) v += g_int(r, 10, 40);
            else if (k == PP_ECHO) v += PART_IS_DRUM(p) ? 0 : g_int(r, 0, 40);
            else if (k == PP_COLOR || k == PP_SHAPE || k == PP_CONTOUR) v += g_int(r, -30, 30);
            else if (k == PP_DECAY) v += g_int(r, -15, 20);
            s->scp[p][i] = g_c(v);
        }
    for (i = 0; i < NSCG; i++) {
        int k = SCENE_SG[i], v = s->sg[k];
        switch (k) {
        case SG_REVERB: v += g_int(r, 20, 50); break;
        case SG_DELAY: v += g_int(r, 10, 40); break;
        case SG_ECHO: v += g_int(r, 0, 30); break;
        case SG_PHASER: v = g_chance(r, 50) ? g_int(r, 40, 90) : v; break;
        case SG_FLANGER: v = g_chance(r, 30) ? g_int(r, 30, 80) : v; break;
        case SG_COMB: v = g_chance(r, 25) ? g_int(r, 30, 70) : v; break;
        case SG_FILTER: v = g_chance(r, 40) ? g_int(r, 30, 50) : 64; break;
        default: break;
        }
        s->scg[i] = g_c(v);
    }
}

/* the whole song */
static void gen_song(song_t *s, int genre, uint32_t seed)
{
    const genre_t *G = &GENRE[genre % NGENRE];
    grng_t r;
    int p, i;
    static const uint8_t PROG[8][8] = {   /* scale steps: chord roots */
        {0, 5, 2, 6, 0, 5, 3, 4}, {0, 3, 4, 0, 0, 3, 6, 4}, {0, 6, 5, 6, 0, 6, 5, 4}, {0, 0, 5, 4, 0, 0, 3, 4},
        {0, 2, 3, 4, 5, 3, 4, 0}, {0, 4, 5, 3, 0, 4, 3, 4}, {0, 1, 0, 6, 0, 1, 3, 1}, {5, 3, 0, 4, 5, 3, 0, 6}};
    char nm[12];
    genre %= NGENRE;
    memcpy(nm, s->name, sizeof nm);
    memset(s, 0, sizeof *s);
    memcpy(s->name, nm, sizeof nm);
    s->magic = SONG_MAGIC;
    s->seed = seed;
    r.s = seed * 747796405u + 2891336453u + (uint32_t)genre * 977u;
#define SG_DEF(id, nm2, lo, hi, def) s->sg[id] = (uint8_t)(def);
    SONG_PARAMS(SG_DEF)
#undef SG_DEF
    s->sg[SG_BPM] = (uint8_t)g_int(&r, G->bpm_lo, G->bpm_hi);
    s->sg[SG_SWING] = (uint8_t)(G->swing ? g_int(&r, G->swing / 2, G->swing + 10) : 0);
    s->sg[SG_KEY] = (uint8_t)g_int(&r, 0, 11);
    s->sg[SG_SCALE] = (uint8_t)G->scales[g_int(&r, 0, 2)];
    s->sg[SG_GENRE] = (uint8_t)genre;
    s->sg[SG_CHORDS] = (uint8_t)(g_chance(&r, 30) ? 1 : g_chance(&r, 50) ? 4 : g_chance(&r, 50) ? 2 : 8);
    s->sg[SG_CBARS] = (uint8_t)(genre == G_AMBIENT || genre == G_DUB || genre == G_JUNGLE ? 2 : 1);
    s->sg[SG_REVERB] = (uint8_t)(genre == G_AMBIENT || genre == G_DUB ? g_int(&r, 70, 100) : g_int(&r, 25, 55));
    s->sg[SG_SIZE] = (uint8_t)g_int(&r, 60, 110);
    s->sg[SG_DELAY] = (uint8_t)(genre == G_DUB ? g_int(&r, 60, 90) : g_int(&r, 15, 45));
    s->sg[SG_ECHO] = (uint8_t)(genre == G_DUB ? g_int(&r, 70, 100) : g_int(&r, 30, 60));
    s->sg[SG_DTIME] = (uint8_t)(g_chance(&r, 50) ? 6 : g_chance(&r, 50) ? 2 : 3);
    s->sg[SG_PUMP] = (uint8_t)(genre == G_HOUSE || genre == G_TECHNO || genre == G_SYNTHWAVE ? g_int(&r, 20, 60) : g_chance(&r, 30) ? g_int(&r, 10, 40) : 0);
    s->sg[SG_RUMBLE] = (uint8_t)(genre == G_TECHNO || genre == G_INDUSTRIAL ? g_int(&r, 30, 80) : 0);
    s->sg[SG_DRIVE] = (uint8_t)(G_HARD(genre) ? g_int(&r, 30, 70) : g_int(&r, 0, 20));
    if (G_GABBERISH(genre)) s->sg[SG_DRIVE] = (uint8_t)g_int(&r, 55, 90);
    if (genre == G_SPEED) s->sg[SG_SPEED] = 2;     /* double: the tempo heard is twice TEMPO */
    if (genre == G_BREAKCORE) {                    /* chopped and glitched */
        s->sg[SG_CHOP] = (uint8_t)g_int(&r, 25, 70); s->sg[SG_GLITCH] = (uint8_t)g_int(&r, 35, 85);
        s->sg[SG_SLICE] = (uint8_t)g_int(&r, 0, 1); s->sg[SG_CRUSH] = (uint8_t)(g_chance(&r, 40) ? g_int(&r, 10, 40) : 0);
    }
    if (genre == G_FOOTWORK) { s->sg[SG_CHOP] = (uint8_t)g_int(&r, 10, 40); s->sg[SG_GLITCH] = (uint8_t)g_int(&r, 10, 40); }
    if (genre == G_JUNGLE) { s->sg[SG_CHOP] = (uint8_t)(g_chance(&r, 50) ? g_int(&r, 8, 25) : 0); s->sg[SG_DELAY] = (uint8_t)g_int(&r, 30, 60); }
    if (genre == G_GHETTO || genre == G_MIAMI) s->sg[SG_PUMP] = (uint8_t)g_int(&r, 10, 35);
    if (genre == G_BOOMBAP) s->sg[SG_CRUSH] = (uint8_t)g_int(&r, 8, 25);   /* the record's dust over everything */
    s->sg[SG_CHSEED] = (uint8_t)g_int(&r, 1, 127);
    {
        const uint8_t *pr = PROG[g_int(&r, 0, 7)];
        for (i = 0; i < NCHORD; i++) {
            int kind = G_HARD(genre) && genre != G_BREAKCORE ? 3 : g_chance(&r, 25) ? 1 : g_chance(&r, 10) ? 2 : 0;
            s->chord[i] = (uint8_t)(pr[i] | kind << CH_KIND_SH);
        }
    }
    for (i = 0; i < NSECT; i++) s->chain[i] = 0xFF;
    for (p = 0; p < NPART; p++) gen_part(s, p, genre, seed + (uint32_t)p * 101u, 1);
    for (i = 0; i < NLOCK; i++) s->lock[i] = 0;
    gen_scene_b(s, &r);
}

/* one part again (GLO held with its key): its sound and pattern, the others untouched */
static void gen_regen_part(song_t *s, int p, uint32_t seed)
{
    gen_part(s, p, s->sg[SG_GENRE] % NGENRE, seed, 1);
    {
        grng_t r;
        int i;
        r.s = seed ^ 0x5bd1e995u;
        for (i = 0; i < NSCP; i++) {   /* its scene B from its new sound */
            int k = SCENE_PP[i], v = s->pp[p][k];
            if (k == PP_CUT || k == PP_VERB) v += g_int(&r, 10, 35);
            s->scp[p][i] = g_c(v);
        }
    }
}
