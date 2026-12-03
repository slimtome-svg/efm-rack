/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * PROTECTOR's engine: the eight parts' voices, the sequencer, the chop, the punch-ins and the master effects. The UI
 * (app.c) writes the song and the live controls; the audio interrupt renders. */
#pragma once
#include <stdint.h>
#include "song.h"

extern song_t eng_song;                /* the song playing (the main loop writes it; whole changes go through eng_load) */
extern live_t eng_live;

void eng_init(void);
void eng_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void eng_panic(void);
void eng_load(const song_t *s);        /* main loop: a whole new song, taken between two blocks */
void eng_audition(int part, int vel);  /* main loop: play a part's sound once now (the step editor, the sound pages) */
void eng_key(int note, int vel);       /* main loop, PLAY mode: a key's note (MIDI) on eng_live.kb_part; vel 0 lets go */
void eng_shed(void);                   /* the render ran late */
int eng_voices(void);
float eng_bpm(void);
int eng_ext_clock(void);
uint32_t eng_pad(void);                /* 0.3.5: the effects the phone's pad holds (bits: FILTER .. MORPH) */
int eng_scale_note(int key, int scale, int deg);   /* a scale step as a semitone above the key's C */
const int8_t *eng_scale(int scale);    /* seven semitones */

/* what is happening, for the screen (eng_watch copies it; the render only stores what it works out anyway) */
typedef struct {
    uint32_t hits[NPART];              /* each part's notes so far (a change: it just played) */
    uint8_t vel[NPART];                /* the last one's velocity, 0..127 */
    int8_t pos[NPART];                 /* each part's step playing, -1 stopped */
    int8_t played[NPART];              /* the step its last note came from (a lock's place), -1 none */
    int8_t note[NPART];                /* the synth parts' last note (MIDI), -1 none */
    float env[NPART];                  /* each part's level now, 0..1 */
    uint32_t bar;                      /* bars since PLAY */
    float beat;                        /* where in the bar, 0..4 */
    uint8_t sect, chord_i, chord;      /* the section, the chord playing (its index, its step) */
    uint8_t pi;                        /* the punch-in sounding */
    uint8_t song_bar;                  /* recording or playing the song: the bar */
    float out[2];                      /* the output's peak since the last look */
    float pump;                        /* the pump's duck, 0..1 */
    uint8_t chop_fx[16];               /* the chop's dice: each slice's effect (0 none) */
} eng_watch_t;
void eng_watch(eng_watch_t *w);
