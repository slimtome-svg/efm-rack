/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * The engine: the analog-style voices, the effects, the arpeggiator and the step sequencer. The UI (app.c) writes the
 * parameters and the keys; the audio interrupt renders. */
#pragma once
#include <stdint.h>
#include "params.h"

extern int16_t eng_p[NPARAM];          /* the parameters: the main loop writes, the render reads once a block */
extern uint8_t eng_seq[16];            /* the sequence: a MIDI note per step, 0 a rest */
extern const int16_t eng_pdef[NPARAM]; /* each parameter's default */

void eng_init(void);
void eng_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void eng_input(const float *lr, uint32_t n);   /* the next render's USB input: n L R pairs, -1..1 (0: none came) */
void eng_panic(void);
void eng_key(int note, int vel);       /* main loop: a key down (vel 1..127) or up (vel 0) */
void eng_press(int note, int p);       /* main loop: a held key's pressure 0..127 */
float eng_shape(int osc, float p);     /* an oscillator's wave at phase p, from the parameters (the screen's picture) */
void eng_seq_play(int on);             /* main loop: the sequencer runs or stops */
int eng_seq_playing(void);
int eng_seq_pos(void);                 /* the step playing (-1 stopped) */
int eng_arp_on(void);
void eng_arp_clear(void);              /* latched notes let go */
int eng_arp_held(void);                /* the arp has notes to play (held or latched) */
int eng_voices(void);                  /* voices sounding */
void eng_limit(int n);                 /* the load guard: at most n voices (NVOICE: no limit) */
void eng_shed(void);                   /* the render ran late: let the oldest released voice go now */
float eng_bpm(void);                   /* the tempo the clock runs at (MIDI clock when it comes) */
float eng_div_beats(int div);          /* a note value (SYNC 1..14) in beats */
int eng_ext_clock(void);               /* 1: following MIDI clock */
uint32_t eng_midi_count(void);         /* MIDI messages in (the screen shows activity) */
float eng_wave(int osc, float shape, float pw, float p);   /* a wave at shape and width 0..1 (live, with modulation) */

/* what the voices and effects are doing, for the screen's moving pictures. The main loop takes a copy (eng_watch):
 * the render only stores what it works out anyway, so the pictures cost the audio nothing. */
typedef struct {
    uint8_t on, gate, stage[3];        /* stage: 0 idle, 1 delay, 2 attack, 3 decay, 4 slope, 5 sustain, 6 release */
    int8_t note;
    float env[3], lfo[3], lph[3];      /* the envelopes 0..1, the LFOs -1..1 (as smoothed), their phases 0..1 */
    float cut[2];                      /* the filters' cutoffs as they run, 0..127 (past it: open) */
    float det, pan, vel;               /* unison's detune in semitones, the pan -1..1, the velocity 0..1 */
    float spos;                        /* USB IN on SAMPLE: where it is in the recording, 0..1 (past 1: done) */
    uint32_t age;
} eng_wv_t;
typedef struct {
    int focus;                         /* the voice the pictures follow: the newest held, else the newest sounding; -1 */
    int nv;
    eng_wv_t v[NVOICE];
    float d[NDST];                     /* the focus voice's modulation per destination, in its units (0: none) */
    float src[NSRC];                   /* the focus voice's modulation sources */
    float out[2];                      /* the output's peak since the last look, 0..1 (past 1: clipping) */
    float in;                          /* USB IN's level (its follower) */
    float glph[3];                     /* the free-running LFOs' phases */
    float chph;                        /* the chorus's sweep, 0..1 */
    float dl_sec;                      /* the delay's time as it runs */
    float dl[32];                      /* the delay line, newest first: its level in 32 slices of 0.74 s */
    float rv;                          /* the reverb's level */
    int arp_note, narp;                /* the arp's note sounding (-1 none), its notes */
    int8_t arp[16];
    int smp_state, smp_q;              /* SAMPLE: 0 empty or ready, 1 armed, 2 recording; 1 LO-FI */
    uint32_t smp_len, smp_w, smp_cap, smp_ver;   /* its frames recorded; being written; room; a new picture */
    int fol_ok;                        /* PITCH: a steady pitch now, as a MIDI note (fractional), at this level */
    float fol_note, fol_level;
} eng_watch_t;
void eng_watch(eng_watch_t *w);
int eng_follow(float *note, float *level);   /* USB IN on PITCH: 1 and the note while the input holds a steady pitch */
int eng_sample_done(void);             /* USB IN on SAMPLE: 1 once a recording has finished (RECORD to turn off) */
int16_t *eng_sample_buf(uint32_t *cap, uint32_t *len, uint8_t *q, int32_t *pk, uint32_t *ver, int *busy);
void eng_sample_set(uint32_t len, uint8_t q, int32_t pk);
void eng_sample_peaks(uint8_t *pk, int n, uint32_t upto);  /* its loudness in n slices of the first upto frames */        /* main loop: the latest (the peaks start again) */
