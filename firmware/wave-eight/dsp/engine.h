/* SPDX-License-Identifier: GPL-3.0-only
 * WAVE EIGHT's engine: the wavetables, eight voices, the effects, the arpeggiator and the step sequencer. The UI (app.c)
 * writes the parameters and the keys; the audio interrupt renders. */
#pragma once
#include <stdint.h>
#include "params.h"

extern int16_t eng_p[NPARAM];          /* the parameters: the main loop writes, the render reads once a block */
extern uint8_t eng_seq[16];            /* the sequence: a MIDI note per step, 0 a rest */
extern const int16_t eng_pdef[NPARAM]; /* each parameter's default */

void eng_init(void);
void eng_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void eng_panic(void);
void eng_key(int note, int vel);       /* main loop: a key down (vel 1..127) or up (vel 0) */
void eng_press(int note, int p);       /* main loop: a held key's pressure 0..127 */
int eng_tables_update(void);           /* main loop: build a wavetable that changed (1 = it built one) */
int eng_tables_ready(void);            /* both oscillators' tables built */
const int16_t *eng_frame(int osc, int frame);   /* 64 samples of a frame (the screen's picture), 0 while building */
void eng_seq_play(int on);             /* main loop: the sequencer runs or stops */
int eng_seq_playing(void);
int eng_arp_held(void);                /* the arp has notes to play (held or latched) */
int eng_seq_pos(void);                 /* the step playing (-1 stopped) */
int eng_arp_on(void);
void eng_arp_clear(void);              /* latched notes let go */
int eng_voices(void);                  /* voices sounding */
void eng_limit(int n);                 /* the load guard: at most n voices (8: no limit) */
void eng_shed(void);                   /* the render ran late: let the oldest released voice go now */
float eng_bpm(void);                   /* the tempo the clock runs at (MIDI clock when it comes) */
float eng_div_beats(int div);          /* a note value (SYNC 1..14) in beats */
int eng_ext_clock(void);               /* 1: following MIDI clock */
uint32_t eng_midi_count(void);        /* MIDI messages in (the screen shows activity) */
float eng_in_level(void);              /* the USB input's level 0..1 (FILTER and VOICES: the INPUT source) */
int eng_in_live(void);                 /* the computer's audio comes in (FX BOX, VOICES, CONTROL) */
/* 0.4: the grab (SAMPLER) and FOLLOW */
void eng_grab(int on);                 /* main loop: 1 arm a grab (it starts on the next sound, or at once), 0 stop it */
int eng_grab_state(void);              /* 0 idle, 1 armed (waiting for a sound), 2 recording */
float eng_grab_secs(void);             /* seconds grabbed (while recording: so far) */
float eng_grab_cap_secs(void);         /* the most a grab can hold */
float eng_grab_want_secs(void);        /* what this grab takes (LENGTH) */
uint32_t eng_grab_version(void);       /* +1 at each grab finished */
void eng_grab_view(uint8_t *out, int w);   /* the grab's outline, w columns of 0..255 */
float eng_follow_pitch(void);          /* the pitch FOLLOW plays now, in semitones (0: none) */
/* 0.5: what the sound is doing now (the screens that move): written once a block by the render */
typedef struct {
    uint32_t seq;                      /* +1 a block */
    int8_t on;                         /* 2 a voice held, 1 one still sounding (released), 0 none */
    int8_t note;
    uint8_t es[3];                     /* the three envelopes' stages: 0 idle, 1 delay, 2 attack, 3 hold, 4 decay,
                                          5 sustain, 6 release */
    float env[3];                      /* their levels 0..1 */
    float lph[3], lfo[3];              /* the three LFOs: phase 0..1, value (-1..1, or 0..1 unipolar) */
    float d[NDST];                     /* what the matrix (and FOLLOW) adds to each destination now */
    float mod[8];                      /* each matrix slot's push now (its source times its amount) */
    float cut;                         /* the cutoff it plays at, 0..127 as the CUTOFF knob */
} eng_live_t;
const eng_live_t *eng_live(void);
void eng_scope(int8_t *out, int w, int step);   /* 0.5: the output's last w samples (half rate), steadied on a rise */
