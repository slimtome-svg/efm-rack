/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * NEBULA: a two-oscillator analog-style poly synth for the FM-1, on fm1-base (MPL-2.0, Charles Vestal) and felucca-bsp
 * (MPL-2.0, Leo Kuroshita). This header is the app's half of the contract with the platform. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "NEBULA"
#define APP_SPLASH_RGB RGB(230, 120, 60)
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_TOUCH                        /* velocity and pressure from the keys (lib/touch.h) */
#define APP_OVERLOAD                     /* the render ran late: let a voice go */
#define APP_CANVAS_PX (240u * 60u)       /* the screen is drawn in bands of 60 rows: the pool keeps the rest */

/* the store: the settings, the panel calibration (the platform's), three banks of ten sounds */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BANK0, OBJ_BANK1, OBJ_BANK2, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xD0000u, 0xD2000u, 0xD4000u}

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
void app_overload(void);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_HOST_CMD                     /* the simulator's usbin FILE.wav: the computer's audio over USB */
int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d);
