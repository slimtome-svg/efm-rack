/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * PROTECTOR: an eight-part performance groovebox for the FM-1, on fm1-base (MPL-2.0, Charles Vestal) and felucca-bsp
 * (MPL-2.0, Leo Kuroshita). This header is the app's half of the contract with the platform. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "PROTECTOR"
#define APP_SPLASH_RGB RGB(255, 96, 40)
#define APP_BLOCK 256u
#define APP_TOUCH
#define APP_OVERLOAD
#define APP_CANVAS_PX (240u * 60u)

/* the store: settings, the panel calibration (the platform's), the song being played, 16 song slots, and (0.3.3)
 * the sound library: two banks of 32 sounds. New objects go at the end, so the old ones keep their numbers.
 * 0.3.5: 12 more song slots (U17..U28) and two more sound banks (U65..U128), in the data area's free sectors
 * 0x97000..0xAEFFF and 0xD6000..0xD9FFF, where no update and no other of our FM-1 firmwares writes. Left free for
 * later: the pairs at 0xDA000 and 0xDE000 and the sector at 0xAF000 */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_CUR, OBJ_SONG0, OBJ_SND0 = OBJ_SONG0 + 16, OBJ_SONG16 = OBJ_SND0 + 2,
       OBJ_SND2 = OBJ_SONG16 + 12, OBJ_NOBJ = OBJ_SND2 + 2 };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xB0000u, \
    0xB2000u, 0xB4000u, 0xB6000u, 0xB8000u, 0xBA000u, 0xBC000u, 0xBE000u, 0xC0000u, \
    0xC2000u, 0xC4000u, 0xC6000u, 0xC8000u, 0xCA000u, 0xCC000u, 0xCE000u, 0xD0000u, \
    0xD2000u, 0xD4000u, \
    0x97000u, 0x99000u, 0x9B000u, 0x9D000u, 0x9F000u, 0xA1000u, 0xA3000u, 0xA5000u, \
    0xA7000u, 0xA9000u, 0xAB000u, 0xAD000u, \
    0xD6000u, 0xD8000u}

/* the phone's backup (fm1.toml companion = true, 0.3.5): the songs, sound banks, the song being played and the settings
 * as files, by names that stay the same from release to release. Never the panel calibration (OBJ_PANEL). Sounds A and
 * B are U1..U64, C and D U65..U128 */
#define APP_FILE_OBJS { \
    {OBJ_SONG0 +  0, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u01"}, \
    {OBJ_SONG0 +  1, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u02"}, \
    {OBJ_SONG0 +  2, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u03"}, \
    {OBJ_SONG0 +  3, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u04"}, \
    {OBJ_SONG0 +  4, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u05"}, \
    {OBJ_SONG0 +  5, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u06"}, \
    {OBJ_SONG0 +  6, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u07"}, \
    {OBJ_SONG0 +  7, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u08"}, \
    {OBJ_SONG0 +  8, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u09"}, \
    {OBJ_SONG0 +  9, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u10"}, \
    {OBJ_SONG0 + 10, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u11"}, \
    {OBJ_SONG0 + 11, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u12"}, \
    {OBJ_SONG0 + 12, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u13"}, \
    {OBJ_SONG0 + 13, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u14"}, \
    {OBJ_SONG0 + 14, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u15"}, \
    {OBJ_SONG0 + 15, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u16"}, \
    {OBJ_SONG16 +  0, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u17"}, \
    {OBJ_SONG16 +  1, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u18"}, \
    {OBJ_SONG16 +  2, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u19"}, \
    {OBJ_SONG16 +  3, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u20"}, \
    {OBJ_SONG16 +  4, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u21"}, \
    {OBJ_SONG16 +  5, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u22"}, \
    {OBJ_SONG16 +  6, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u23"}, \
    {OBJ_SONG16 +  7, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u24"}, \
    {OBJ_SONG16 +  8, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u25"}, \
    {OBJ_SONG16 +  9, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u26"}, \
    {OBJ_SONG16 + 10, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u27"}, \
    {OBJ_SONG16 + 11, PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE | PLAT_FF_DELETE, "song-u28"}, \
    {OBJ_SND0,      PLAT_FK_BANK, PLAT_FF_READ | PLAT_FF_WRITE, "sounds-a"}, \
    {OBJ_SND0 + 1,  PLAT_FK_BANK, PLAT_FF_READ | PLAT_FF_WRITE, "sounds-b"}, \
    {OBJ_SND2,      PLAT_FK_BANK, PLAT_FF_READ | PLAT_FF_WRITE, "sounds-c"}, \
    {OBJ_SND2 + 1,  PLAT_FK_BANK, PLAT_FF_READ | PLAT_FF_WRITE, "sounds-d"}, \
    {OBJ_CUR,       PLAT_FK_PROJECT, PLAT_FF_READ | PLAT_FF_WRITE, "current"}, \
    {OBJ_SETTINGS,  PLAT_FK_SETTINGS, PLAT_FF_READ | PLAT_FF_WRITE, "settings"} }
int app_file_busy(void);              /* 1 while playing: no writes then */
void app_file_changed(uint32_t obj);  /* a file came from the phone: load it as at power-on, redraw */
#define APP_COMPANION_EXTRAS "app=protector/0.3.5;pad=102-116;sect=85"

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
void app_overload(void);

/* screen mirroring (fm1.toml mirror = true, 0.3.4): what a slow USB link dropped is drawn again; the mirror keeps a
 * hash of each 60-pixel piece of each row (3.75 KB of the pool, half fm1-base's default 30-pixel pieces) */
#define APP_REDRAW
void app_redraw(void);
#define MR_SEGW 60u

/* the live view (0.3.5, live.c): a phone, an iPad or a Mac asks (SysEx, command 0x70) and the FM-1 sends what it is
 * doing as words and numbers for it to draw big; LIVE-VIEW.md has the format */
#define APP_SYSEX
int app_sysex(const uint8_t *p, uint32_t n);

#define APP_HOST_EXPECT
#define APP_HOST_CMD                     /* the simulator: intro, load N, gen GENRE SEED, page N */
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
int app_expect(const char *what, int *got);
