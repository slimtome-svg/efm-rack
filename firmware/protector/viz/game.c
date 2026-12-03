/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Tim Cox
 * PROTECTOR's picture: an original 8-bit side-scroller that plays along with the song. Karen, a pastry chef, runs
 * down a Brooklyn block at dusk with her 18 cats, and they take on bad landlords, diggers, cars and carriage drivers,
 * with the rats and pigeons on their side. The music drives everything: the kick shakes the street and sends a cat
 * to claw the nearest villain, the snare has Karen throw a croissant, a perc hit sends a rat with a pizza slice, the
 * lead brings a pigeon that drops one, the bass brings the villains on, the FX part sets the two big fluffy cats on
 * them, the hats kick up dust, the pad lights the stars and the windows, and a new section puts up a BLOCK banner.
 * Beat a carriage driver and the horse goes free and stops to thank them. All of it is worked out from what the
 * engine already reports (eng_watch); the audio pays nothing. Every sprite is our own, drawn here as text.
 * #included by app.c (one unity build with gfx.c: cv_rect, cv_text, the fonts). */
#pragma once

/* ------------------------------------------------------------------ colours --- */
#define G_SKY0 RGB(16, 12, 40)
#define G_SKY1 RGB(30, 18, 62)
#define G_SKY2 RGB(58, 24, 82)
#define G_SKY3 RGB(98, 34, 88)
#define G_SKY4 RGB(150, 52, 78)
#define G_SKY5 RGB(206, 92, 62)
#define G_SUN RGB(255, 190, 80)
#define G_SUN2 RGB(255, 120, 60)
#define G_FAR RGB(58, 28, 74)
#define G_FARW RGB(255, 170, 70)
#define G_WALK RGB(118, 110, 120)
#define G_WALK2 RGB(92, 86, 98)
#define G_CURB RGB(150, 142, 150)
#define G_ROAD RGB(42, 38, 50)
#define G_ROAD2 RGB(30, 28, 38)
#define G_LINE RGB(220, 180, 60)
#define G_INK RGB(16, 12, 22)
#define G_TXT RGB(255, 236, 200)
#define G_TXT2 RGB(255, 170, 90)
#define G_SHOT RGB(255, 240, 120)
#define G_DUST1 RGB(255, 252, 236)
#define G_DUST2 RGB(214, 204, 210)
#define G_DUST3 RGB(150, 138, 150)

/* each part's colour (the footer's tags, the step grid) */
static const uint16_t PART_COL[NPART] = {RGB(255, 70, 60), RGB(255, 150, 40), RGB(255, 220, 60), RGB(150, 230, 70),
                                         RGB(60, 200, 255), RGB(255, 80, 200), RGB(170, 120, 255), RGB(235, 235, 235)};

/* ------------------------------------------------------------ Karen's look --- */
/* Everything about how Karen looks is here: change a colour and she changes everywhere (the game and the opening).
 * 1 eyes, 2 hair, 3 skin, 4 chef's coat, 5 its buttons, 6 the coat's shade, 7 trousers, 8 shoes, 9 the curls' light.
 * Her hair's shape (the curls and the bun) is the first rows of KAREN_HEAD. */
static const uint16_t KAREN_PAL[10] = {0, RGB(30, 20, 24), RGB(104, 60, 34), RGB(228, 178, 142), RGB(250, 250, 246),
                                       RGB(60, 60, 76), RGB(190, 196, 212), RGB(44, 44, 58), RGB(24, 22, 28),
                                       RGB(156, 100, 56)};
/* 11 x 16, two pixels a pixel, facing right: the head (curly hair in a bun), the coat, then the legs */
static const char *const KAREN_HEAD[7] = {
    "..929......",
    ".29292.....",
    "..2929292..",
    ".22923333..",
    ".22233133..",
    "..92333333.",
    "...2.333...",
};
static const char *const KAREN_COAT[2][5] = {
    {"...44444...", "..4454544..", "..64444443.", "..6454544..", "..6666666.."},   /* running */
    {"...44444.3.", "..44545444.", "..6444444..", "..6454544..", "..6666666.."},   /* throwing */
};
static const char *const KAREN_LEGS[4][4] = {
    {"..77..77...", ".77....77..", ".7......7..", "88......88."},   /* stride */
    {"...7777....", "...7777....", "...777.....", "...8888...."},   /* passing */
    {"..77..77...", "..77..77...", ".77....7...", ".88....88.."},   /* the other stride */
    {"...7777....", "....777....", "...77.7....", "..88......."},   /* passing, a foot up */
};

/* ------------------------------------------------------------- the others --- */
/* the cats: 2 coat, 3 and 4 patches, 5 white (bib, paws, muzzle), 6 eyes, 7 nose. 14 x 7, one pixel a pixel */
static const char *const CAT[2][7] = {
    {"..........2..2", "2.........4422", "2.........2622", ".2.22333322257", "..2223332225..", ".22.......55..",
     "25.........5.."},
    {"..........2..2", "2.........4422", "2.........2622", ".2.22333322257", "..2223332225..", "....25...52...",
     "....5....5...."},
};
/* the two big fluffy ones, 18 x 10 */
static const char *const BIGCAT[2][10] = {
    {"............2..2..", ".3.........32223..", "323........226223.", ".23.3.3.3.3222257.", "..23232323222255..",
     "..22222222222255..", "..3222222222225...", "...32323232323....", "..22.........55...", ".25...........5..."},
    {"............2..2..", ".3.........32223..", "323........226223.", ".23.3.3.3.3222257.", "..23232323222255..",
     "..22222222222255..", "..3222222222225...", "...32323232323....", ".....22....55.....", ".....5.....5......"},
};
#define C_BLK RGB(30, 28, 36)
#define C_WHT RGB(238, 236, 232)
#define C_ORA RGB(232, 136, 50)
#define C_ORA2 RGB(186, 92, 30)
#define C_CRM RGB(250, 222, 170)
#define C_GRY RGB(130, 130, 140)
#define C_GRY2 RGB(188, 188, 196)
#define C_EYE RGB(170, 230, 90)
#define C_EYE2 RGB(250, 210, 60)
#define C_NOSE RGB(240, 140, 150)
/* the 18 cats' coats: twelve black-and-white ones (tuxedos, cow cats, a few mostly white), two calicos, two
 * orange ones, a big fluffy black one and a big fluffy grey-and-white one */
static const uint16_t CAT_PAL[18][8] = {
    {0, G_INK, C_BLK, C_BLK, C_BLK, C_WHT, C_EYE, C_NOSE},     /* tuxedos */
    {0, G_INK, C_BLK, C_BLK, C_BLK, C_WHT, C_EYE2, C_NOSE},
    {0, G_INK, C_BLK, C_WHT, C_BLK, C_WHT, C_EYE, C_NOSE},
    {0, G_INK, C_WHT, C_BLK, C_BLK, C_WHT, C_EYE2, C_NOSE},     /* cow cats */
    {0, G_INK, C_WHT, C_BLK, C_WHT, C_WHT, C_EYE, C_NOSE},
    {0, G_INK, C_BLK, C_BLK, C_WHT, C_WHT, C_EYE2, C_NOSE},
    {0, G_INK, C_WHT, C_WHT, C_BLK, C_WHT, C_EYE, C_NOSE},      /* mostly white */
    {0, G_INK, C_BLK, C_WHT, C_WHT, C_WHT, C_EYE, C_NOSE},
    {0, G_INK, C_WHT, C_BLK, C_WHT, C_BLK, C_EYE2, C_NOSE},
    {0, G_INK, C_BLK, C_BLK, C_BLK, C_WHT, C_EYE2, C_NOSE},
    {0, G_INK, C_WHT, C_BLK, C_BLK, C_BLK, C_EYE, C_NOSE},
    {0, G_INK, C_BLK, C_WHT, C_BLK, C_BLK, C_EYE, C_NOSE},
    {0, G_INK, C_WHT, C_ORA, C_BLK, C_WHT, C_EYE2, C_NOSE},     /* calicos */
    {0, G_INK, C_WHT, C_BLK, C_ORA, C_WHT, C_EYE, C_NOSE},
    {0, G_INK, C_ORA, C_ORA2, C_ORA2, C_CRM, C_EYE, C_NOSE},    /* orange */
    {0, G_INK, C_ORA, C_ORA2, C_ORA, C_CRM, C_EYE2, C_NOSE},
    {0, G_INK, C_BLK, RGB(64, 60, 72), C_BLK, RGB(64, 60, 72), C_EYE2, C_NOSE},   /* big fluffy black */
    {0, G_INK, C_GRY, C_GRY2, C_GRY, C_WHT, C_EYE, C_NOSE},     /* big fluffy grey and white */
};
/* where each cat runs: x, the row (0 behind Karen, 1 in front), which cat */
#define NCAT 18
#define CAT_BIG(i) ((i) >= 16)
static const uint8_t CAT_SLOT[NCAT][3] = {
    {0, 0, 16}, {24, 0, 0}, {42, 0, 1}, {68, 0, 2}, {90, 0, 12}, {106, 0, 3}, {122, 0, 14}, {138, 0, 4}, {152, 0, 5},
    {2, 1, 6}, {18, 1, 13}, {34, 1, 17}, {58, 1, 7}, {80, 1, 8}, {98, 1, 15}, {114, 1, 9}, {130, 1, 10}, {146, 1, 11},
};

/* the rat (10 x 4) and the pigeon (10 x 5): 2 coat, 3 pink or wing tips, 4 neck, 5 beak and feet, 6 eye */
static const char *const RAT[2][4] = {
    {".......3..", "...2222263", "332222222.", "...2..2..."},
    {".......3..", "...2222263", "332222222.", "....2..2.."},
};
static const uint16_t RAT_PAL[7] = {0, G_INK, RGB(120, 108, 108), RGB(236, 150, 160), 0, 0, G_INK};
/* 0.3.5: the rats were hard to see on the grey sidewalk: now twice the size, a lighter coat, an ink outline, and a lane
 * of their own along the curb */
static const uint16_t RAT_PAL2[7] = {0, G_INK, RGB(196, 176, 160), RGB(255, 150, 170), 0, 0, G_INK};
#define RAT_Y (GROUND_Y + 6)                   /* the rats' lane: the sidewalk's edge, over the curb */
static const char *const PIGEON[2][5] = {
    {"..33......", "...332.22.", "3222222465", ".22222224.", "....55...."},
    {"..........", ".......22.", "3222222465", ".22233224.", "....33...."},
};
static const uint16_t PIGEON_PAL[7] = {0, G_INK, RGB(150, 156, 176), RGB(84, 88, 108), RGB(110, 170, 140),
                                       RGB(236, 140, 70), RGB(240, 100, 60)};
/* what gets thrown: a croissant (Karen) and a pizza slice (the rats and pigeons) */
static const char *const CROISSANT[2][4] = {
    {"..323..", ".23232.", "232.232", "2.....2"},
    {"2.....2", "232.232", ".23232.", "..323.."},
};
static const uint16_t CROI_PAL[4] = {0, 0, RGB(222, 156, 64), RGB(150, 86, 32)};
static const char *const PIZZA[6] = {"222222", "343343", ".3343.", ".3433.", "..34..", "..3..."};
static const uint16_t PIZZA_PAL[5] = {0, 0, RGB(196, 128, 60), RGB(250, 210, 90), RGB(210, 50, 40)};
static const char *const HEART[4] = {".2.2.", "22222", ".222.", "..2.."};
/* 0.3.5: a chicken set free (6 x 5, facing left): 1 eye, 2 feathers, 3 comb, 4 beak and feet; wings down, wings up */
static const char *const CHICKEN[2][5] = {
    {".3....", "412...", ".22222", "..222.", "..4.4."},
    {".3....", "412.2.", ".2222.", "..222.", ".4..4."},
};
static const uint16_t CHICKEN_PAL[5] = {0, G_INK, RGB(250, 248, 240), RGB(230, 40, 40), RGB(240, 160, 40)};
static const uint16_t HEART_PAL[3] = {0, 0, RGB(255, 90, 140)};

/* the villains, facing left, two pixels a pixel */
static const char *const LANDLORD[2][16] = {   /* 1 ink, 2 skin, 3 suit, 4 shirt, 5 tie, 6 briefcase, 8 shoes */
    {"...2222...", "..222222..", ".11122222.", ".2122222..", "..112222..", "...2222...", "..334433..", ".3334533..",
     ".3334533..", ".2334533..", "66333333..", "66.33333..", "..33..33..", ".33....33.", ".3......3.", "88......88"},
    {"...2222...", "..222222..", ".11122222.", ".2122222..", "..112222..", "...2222...", "..334433..", ".3334533..",
     ".3334533..", ".2334533..", "66333333..", "66.33333..", "...3333...", "...3333...", "....333...", "....8888.."},
};
static const uint16_t LANDLORD_PAL[9] = {0, G_INK, RGB(226, 176, 150), RGB(84, 92, 100), RGB(236, 236, 236),
                                         RGB(200, 30, 40), RGB(120, 72, 40), 0, RGB(20, 18, 22)};
static const char *const DIGGER[2][10] = {   /* 1 exhaust, 2 paint, 3 tracks, 4 glass, 5 blade, 6 stripe */
    {"..........3333..", "..........3443.1", "..........3443.1", "......2222222221", "5....22222222222.",
     "55..222222222222", "55.2226262626222", "5553333333333333", "55.3131313131313", "...3333333333333"},
    {"..........3333..", "..........3443.1", "..........3443.1", "......2222222221", "5....22222222222.",
     "55..222222222222", "55.2226262626222", "5553333333333333", "55.1313131313131", "...3333333333333"},
};
static const uint16_t DIGGER_PAL[7] = {0, RGB(70, 70, 76), RGB(240, 190, 40), RGB(40, 38, 44), RGB(150, 210, 230),
                                       RGB(170, 170, 180), G_INK};
static const char *const CAR[2][7] = {   /* 2 body, 3 glass, 4 tyres, 5 hubs, 6 headlight, 7 tail light */
    {".....2222222....", "....233323332...", "..222222222222..", "6222222222222227", "2222222222222222",
     "..454......454..", "...4.......4...."},
    {".....2222222....", "....233323332...", "..222222222222..", "6222222222222227", "2222222222222222",
     "..444......444..", "..4.4.....4.4..."},
};
static const uint16_t CAR_BODY[3] = {RGB(196, 40, 44), RGB(50, 90, 190), RGB(110, 110, 120)};
/* 0.3.5: the chicken truck, cages of hens on its back (24 x 9, two pixels a pixel): 2 paint, 3 glass, 4 tyres,
 * 5 the cages, 6 the hens, 7 their combs, 8 the headlight */
static const char *const COOP[2][9] = {
    {".........5555555555555..", ".........5.75.75.75.75..", "..22222..5665665665665..", ".2333322.5665665665665..",
     ".23332222555555555555522", "822222222222222222222222", "222222222222222222222222", "..444.............444...",
     "...4...............4...."},
    {".........5555555555555..", ".........57.57.57.57.5..", "..22222..5665665665665..", ".2333322.5665665665665..",
     ".23332222555555555555522", "822222222222222222222222", "222222222222222222222222", "..4.4............4.4....",
     "...4.............4......"},
};
static const uint16_t COOP_PAL[9] = {0, G_INK, RGB(70, 140, 90), RGB(150, 200, 230), RGB(20, 18, 22),
                                     RGB(176, 130, 70), RGB(250, 248, 240), RGB(230, 40, 40), RGB(255, 240, 160)};
/* 0.3.5: the man who catcalls (10 x 16, as the landlord): 1 ink, 2 skin, 3 jeans, 4 his vest, 6 his cap on backwards,
 * 8 trainers. A whistle bubble over his head, no words */
static const char *const CATCALL[2][16] = {
    {"...6666...", "..66666666", ".11122222.", ".2122222..", "..122222..", "...2222...", "..244442..", ".22444422.",
     ".2.4444.2.", "...4444...", "...3333...", "...3333...", "..33..33..", ".33....33.", ".3......3.", "88......88"},
    {"...6666...", "..66666666", ".11122222.", ".2122222..", "..122222..", "...2222...", "..244442..", ".22444422.",
     ".2.4444.2.", "...4444...", "...3333...", "...3333...", "...3333...", "...3333...", "....333...", "....8888.."},
};
static const uint16_t CATCALL_PAL[9] = {0, G_INK, RGB(214, 160, 120), RGB(60, 84, 150), RGB(240, 240, 236),
                                        0, RGB(230, 60, 50), 0, RGB(240, 240, 240)};
static const char *const HORSE[2][11] = {   /* 2 coat, 3 mane, 4 hooves, 5 harness, 6 eye; 16 x 11 */
    {"..33............", ".32233..........", "2262233.........", "22222233........", "222.22233.......",
     ".2...22223......", ".....22222222223", "....522222222223", ".....2222222222.", ".....22.....22..",
     ".....44.....44.."},
    {"..33............", ".32233..........", "2262233.........", "22222233........", "222.22233.......",
     ".2...22223......", ".....22222222223", "....522222222223", ".....2222222222.", ".....2.2...2.2..",
     ".....4.4...4.4.."},
};
static const uint16_t HORSE_PAL[7] = {0, G_INK, RGB(236, 230, 222), RGB(150, 140, 136), RGB(60, 52, 50),
                                      RGB(200, 40, 50), G_INK};
static const char *const CARRIAGE[12] = {   /* 2 body, 3 wheels, 4 spokes, 5 driver's coat, 6 skin, 7 hat, 8 whip, 9 trim */
    ".......77.....", ".......77.....", "......7777....", ".8.....66.....", "..8...5555....", "...8.555555...",
    "..99999999999.", "..22222222222.", "..22222222222.", "...333....333.", "..34443..34443", "...333....333.",
};
static const uint16_t CARRIAGE_PAL[10] = {0, G_INK, RGB(120, 30, 44), RGB(24, 20, 24), RGB(220, 180, 80),
                                          RGB(46, 46, 66), RGB(226, 176, 150), RGB(20, 18, 22), RGB(150, 110, 60),
                                          RGB(220, 180, 80)};

/* ------------------------------------------------------------- the camera --- */
/* The scene is 240 x 120 scene px; the camera looks at part of it, zoomed. Everything is drawn in scene px and
 * g_rect turns it into screen px: x' = (x - left) * zoom + shake. Each edge is rounded down on its own, so
 * neighbouring rectangles still meet with no gap. Banners are drawn straight onto the screen (g_scr). */
static int32_t g_oy;                           /* the band being drawn: its top row on the screen (0 or 60) */
static int32_t cam_X, cam_Y, cam_Z = 256;      /* the camera: its left and top in 1/256 scene px, the zoom in 1/256 */
static int32_t cam_sx, cam_sy;                 /* the shake, screen px */
static uint8_t g_scr;                          /* 1: drawing straight onto the screen */
static uint8_t g_pix;                          /* the crush power-up: everything in blocks this big (0 off) */
static uint8_t g_tint;                         /* a power-up's colour: 1 grey, 2 ice, 3 old film, 4 murky, 5 bright, 6 green */
static uint8_t g_wave;                         /* a power-up's wobble: rows sway */
static uint8_t g_dark;                         /* the night: the backdrop darkened, its lights left bright */
static uint32_t g_nrect;                       /* rectangles drawn (the simulator counts them) */
static int32_t g_tx(int32_t x) { return (((x << 8) - cam_X) * cam_Z >> 16) + cam_sx; }
static int32_t g_ty(int32_t y) { return (((y << 8) - cam_Y) * cam_Z >> 16) + cam_sy; }
static uint16_t g_col(uint16_t c)
{
    int32_t r = c >> 11 & 31, g = c >> 6 & 31, b = c & 31, l = (r * 5 + g * 9 + b * 2) >> 4;   /* 0..31 */
    switch (g_tint) {
    case 1: r = g = b = l; break;                                          /* tape stop: the colour drains */
    case 2: r = l >> 1; g = ((l * 3) >> 2) + 4; b = l + 10 > 31 ? 31 : l + 10; break;   /* freeze: ice */
    case 3: r = l + 4 > 31 ? 31 : l + 4; g = l; b = l >> 1; break;      /* an old film */
    case 4: r >>= 1; g = (g * 3) >> 2; b = (b * 3) >> 2; break;          /* the low-pass: under water */
    case 5: r = (r + 31) >> 1; g = (g + 31) >> 1; b = (b + 31) >> 1; break;   /* the high-pass: bleached */
    case 6: r = 0; g = (l * 3) >> 2; b = l >> 3; break;                    /* 0.3.5: the code rain: dark green */
    }
    return (uint16_t)(r << 11 | g << 6 | b);
}
static void g_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    static const int8_t WAVE[16] = {0, 1, 2, 3, 3, 3, 2, 1, 0, -1, -2, -3, -3, -3, -2, -1};
    int32_t x0, y0, x1, y1;
    if (g_scr) { x0 = x; y0 = y; x1 = x + w; y1 = y + h; }
    else {
        x0 = g_tx(x); x1 = g_tx(x + w); y0 = g_ty(y); y1 = g_ty(y + h);
        if (g_pix) {                                /* crush: snap to the blocks */
            int32_t m = ~(int32_t)(g_pix - 1);
            x0 &= m; y0 &= m; x1 = (x1 + g_pix - 1) & m; y1 = (y1 + g_pix - 1) & m;
        }
        if (g_wave) { int32_t o = WAVE[((y0 >> 2) + (int32_t)g_wave) & 15]; x0 += o; x1 += o; }
        if (g_dark) {                               /* night: dark and blue, except what is lit (bright already) */
            int32_t r = c >> 11 & 31, g = c >> 6 & 31, b = c & 31;
            if (r * 5 + g * 9 + b * 2 < 22 * 16) c = (uint16_t)((r * 2 / 5) << 11 | (g * 2 / 5) << 6 | (b * 3 / 5 + 2));
        }
        if (g_tint) c = g_col(c);
    }
    if (y1 <= g_oy || y0 >= g_oy + 60 || x1 <= 0 || x0 >= 240 || x1 <= x0 || y1 <= y0) return;
    g_nrect++;
    cv_rect(x0, y0 - g_oy, x1 - x0, y1 - y0, c);
}
/* a sprite drawn from text: each digit a colour from pal ('.' none), s pixels a pixel, mirrored when flip */
static void g_spr(const char *const *rows, int nrow, int32_t x, int32_t y, int s, const uint16_t *pal, int flip)
{
    int r, i, w = 0;
    if (g_ty(y + nrow * s) <= g_oy - 8 || g_ty(y) >= g_oy + 68) return;   /* not in this band (a shake's margin) */
    while (rows[0][w]) w++;
    if (g_tx(x + w * s) <= -8 || g_tx(x) >= 248) return;                   /* off the side */
    for (r = 0; r < nrow; r++) {
        int32_t ry = y + r * s;
        if (g_ty(ry + s) <= g_oy - 8 || g_ty(ry) >= g_oy + 68) continue;
        for (i = 0; rows[r][i]; i++) {
            char ch = rows[r][i];
            int j = i;
            if (ch < '1' || ch > '9') continue;
            while (rows[r][j + 1] == ch) j++;  /* a run of one colour: one rectangle */
            g_rect(flip ? x + (w - 1 - j) * s : x + i * s, ry, (j - i + 1) * s, s, pal[ch - '0']);
            i = j;
        }
    }
}

/* ------------------------------------------------------ the pixel letters --- */
/* 5 x 7, for the banners: A-Z, 0-9, space, ! - . : / + < > */
static const uint8_t PX_FONT[][7] = {
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {14, 17, 16, 16, 16, 17, 14}, {30, 17, 17, 17, 17, 17, 30},
    {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16}, {14, 17, 16, 23, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17},
    {14, 4, 4, 4, 4, 4, 14}, {7, 2, 2, 2, 2, 18, 12}, {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17}, {14, 17, 17, 17, 17, 17, 14}, {30, 17, 17, 30, 16, 16, 16},
    {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17}, {15, 16, 16, 14, 1, 1, 30}, {31, 4, 4, 4, 4, 4, 4},
    {17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 17, 10, 4}, {17, 17, 17, 21, 21, 21, 10}, {17, 17, 10, 4, 10, 17, 17},
    {17, 17, 10, 4, 4, 4, 4}, {31, 1, 2, 4, 8, 16, 31},
    {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14}, {14, 17, 1, 2, 4, 8, 31}, {31, 2, 4, 2, 1, 17, 14},
    {2, 6, 10, 18, 31, 2, 2}, {31, 16, 30, 1, 1, 17, 14}, {6, 8, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
    {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 2, 12},
    {0, 0, 0, 0, 0, 0, 0}, {4, 4, 4, 4, 4, 0, 4}, {0, 0, 0, 31, 0, 0, 0}, {0, 0, 0, 0, 0, 12, 12}, {0, 12, 12, 0, 12, 12, 0},
    {1, 1, 2, 4, 8, 16, 16}, {0, 4, 4, 31, 4, 4, 0}, {1, 2, 4, 8, 4, 2, 1}, {16, 8, 4, 2, 4, 8, 16},
};
static int px_index(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a';
    if (c >= '0' && c <= '9') return 26 + c - '0';
    if (c == '!') return 37;
    if (c == '-') return 38;
    if (c == '.') return 39;
    if (c == ':') return 40;
    if (c == '/') return 41;
    if (c == '+') return 42;
    if (c == '<') return 43;
    if (c == '>') return 44;
    return 36;
}
static int32_t px_width(const char *s, int sc) { int32_t n = 0; while (*s++) n++; return n ? n * 6 * sc - sc : 0; }
/* pixel text at scene x, y, sc pixels a dot; a shadow one dot down and right when sh */
static void px_text(int32_t x, int32_t y, const char *s, int sc, uint16_t c, uint16_t sh)
{
    if (y + 8 * sc <= g_oy || y >= g_oy + 60) return;
    for (; *s; s++, x += 6 * sc) {
        const uint8_t *g = PX_FONT[px_index(*s)];
        int r, b;
        for (r = 0; r < 7; r++)
            for (b = 0; b < 5; b++)
                if (g[r] >> (4 - b) & 1) {
                    if (sh) g_rect(x + b * sc + sc, y + r * sc + sc, sc, sc, sh);
                    g_rect(x + b * sc, y + r * sc, sc, sc, c);
                }
    }
}

/* -------------------------------------------------------------- the state --- */
#define KAREN_X 62
#define GROUND_Y 100                   /* the sidewalk's top; the cats behind run at +3, Karen at +6, in front +9 */
#define STREET_Y 118                   /* the feet of what drives (cars, the carriage) */
#define FOE_STOP 166                   /* where a villain squares up to the pack */
enum { O_NONE, O_CROI, O_PIZZA, O_POUNCE, O_RAT, O_PIGEON, O_FOE, O_HORSE, O_CHICKEN, O_BOOM, O_SLASH, O_SPARK, O_HEART };
/* the six villains, then the two bosses (a landlord and a digger three times the size). 0.3.5: the man who catcalls,
 * and the truck with the hens in cages */
enum { F_LANDLORD, F_DIGGER, F_CAR, F_CARRIAGE, F_CATCALL, F_COOP, NFOE, F_BOSS1 = NFOE, F_BOSS2, NFOE_ALL };
#define IS_BOSS(k) ((k) >= F_BOSS1)
#define ON_STREET(k) ((k) == F_CAR || (k) == F_CARRIAGE || (k) == F_COOP)
static const uint8_t FOE_W[NFOE_ALL] = {20, 32, 32, 64, 20, 48, 30, 48}, FOE_H[NFOE_ALL] = {32, 20, 14, 24, 32, 18, 48, 30},
                     FOE_HP[NFOE_ALL] = {2, 4, 3, 3, 2, 3, 16, 16};
#define BOSS_STOP 150                  /* where a boss plants itself */
#define NOBJ 32
typedef struct {
    uint8_t kind, sub, hp, hurt;       /* what, its kind of villain or cat or frame, its strength, its hit flash */
    uint16_t t, life;                  /* frames since it came, frames it lasts */
    int16_t x, y;                      /* scene px (the top left) */
    int8_t vx, vy;
    uint8_t c, back;                   /* a colour or a target; a pouncing cat on its way back */
} gobj_t;
static struct {
    uint32_t hits[NPART];
    uint32_t n;                        /* frames */
    float scroll;                      /* how far they have run, px */
    int frame;                         /* the legs */
    int shake, flash, kick_glow;
    float stars;                       /* the pad: the stars' and windows' light */
    int stage_t, stage;                /* the banner: frames left, the section */
    int thanks_t;                      /* the horse's THANK YOU */
    int sect_was, play_was;
    int foe_next, foe_wait, cat_next, big_next;
    int bass_idle, kicks;                          /* no bass line (gabber, speedcore): the kick brings the villains */
    uint32_t away;                     /* the cats out pouncing (bit = slot) */
    uint32_t rnd;
    /* 0.3.3: the stages, the power-ups, the camera */
    int scene;                         /* the backdrop: 0 dusk, 1 night, 2 building site, 3 boardwalk, 4 subway */
    uint8_t mutes_was, pi_was, fill_was, style_was;
    int pi_t;                          /* frames the power-up has been held */
    float speed, acc;                  /* the game's clock: 1 normal, 0.5 half time, 0 frozen */
    int shake_amp, shake_t, shake_x;   /* the shake: how far (screen px), frames left, sideways too */
    int punch_t, pull_t;               /* the camera: punched in on a hit, pulled back for a section or a boss */
    int32_t punch_x;                   /* where it punches in */
    float cam_x, cam_z;                /* where the camera looks (its left, scene px) and its zoom */
    int boss_t;                        /* BOSS! banner frames */
    int down_t;                        /* BOSS DOWN banner frames */
    int power_t;                       /* the power-up's sparkle */
    float cat_off[NCAT];               /* the cats walking off (a muted part) and back */
    int pw;                            /* the power-up showing (PW_*) */
    uint8_t settling;                  /* the camera still moving */
    /* 0.3.4: the weather, by section: A clear, B rain, C snow, D night (a stage already at night: rain) */
    uint8_t wx, night;                 /* WX_*; 1: the night's lights (the street dark, the windows and lamps lit) */
    int wx_t;                          /* frames since the weather changed (it comes in over a second and a half) */
    float wclk;                        /* the weather's own clock: the power-ups bend it (freeze: the rain hangs) */
    float wx_e;                        /* how hard it comes down: the hats (rain), the pad (snow), a fill */
    int bolt_t, bolt_x;                /* lightning in the rain: a hard FX hit */
    int drops;                         /* rain drops or snowflakes drawn in the last frame (the simulator) */
    /* 0.3.5 */
    int train_t;                       /* the subway: frames into the train's visit (in, standing, out, gone) */
    int32_t train_p;                   /* where on the platform its front stops */
    int freed;                         /* hens let out of their cages (the simulator) */
    int code;                          /* glyphs of the green code drawn in the last frame (the simulator) */
    uint32_t seen;                     /* the villains that have come (bit = F_*; the simulator) */
    gobj_t o[NOBJ];
} G;
/* 0.3.5: D brings rain and snow together (and the night where the stage is not dark already) */
enum { WX_CLEAR, WX_RAIN, WX_SNOW, WX_MIX };
#define WX_RAINS(w) ((w) == WX_RAIN || (w) == WX_MIX)
#define WX_SNOWS(w) ((w) == WX_SNOW || (w) == WX_MIX)
static const uint8_t WX_SECT[4] = {WX_CLEAR, WX_RAIN, WX_SNOW, WX_MIX};
#define NSCENE 5
#define SC_SUBWAY 4
/* 0.3.5: the live view's game events (app.c's live feed sends them to a phone or a Mac; kept only while one watches) */
enum { GE_FOE = 1, GE_HIT, GE_DOWN, GE_LEAVE, GE_BOSS, GE_BOSS_DOWN, GE_STAGE, GE_WEATHER, GE_POWER, GE_HENS, GE_HERE };   /* (GE_HERE: one already on the street, at a full send) */
typedef struct { uint8_t ev, kind, x, y, hp, id; uint32_t t; } gev_t;
#define NGEV 16
static gev_t gev[NGEV];
static uint8_t gev_w, gev_n, gev_on;
static void g_ev(int ev, int kind, int x, int y, int hp, int id)
{
    gev_t *e;
    if (!gev_on) return;
    e = &gev[gev_w];
    gev_w = (uint8_t)((gev_w + 1u) % NGEV);
    if (gev_n < NGEV) gev_n++;                     /* (full: the oldest goes) */
    e->ev = (uint8_t)ev; e->kind = (uint8_t)kind; e->hp = (uint8_t)hp; e->id = (uint8_t)id;
    e->x = (uint8_t)(x < 0 ? 0 : x > 255 ? 255 : x); e->y = (uint8_t)(y < 0 ? 0 : y > 255 ? 255 : y);
    e->t = plat_ms();
}
static int game_ev_peek(gev_t *e)                  /* the oldest event not yet sent: 1 */
{
    if (!gev_n) return 0;
    *e = gev[(gev_w + NGEV - gev_n) % NGEV];
    return 1;
}
static int game_ev_get(gev_t *e) { if (!game_ev_peek(e)) return 0; gev_n--; return 1; }   /* ... and it gone */
#define G_OBJ_ID(p) ((int)((p) - G.o))

/* which part each cat runs with: two small ones a part, the two big fluffy ones with the FX part */
static int cat_part(int s)
{
    int k, n = 0;
    if (CAT_BIG(CAT_SLOT[s][2])) return PT_FX;
    for (k = 0; k < s; k++) if (!CAT_BIG(CAT_SLOT[k][2])) n++;
    return (n >> 1) % NPART;
}

static uint32_t g_rand(void) { G.rnd ^= G.rnd << 13; G.rnd ^= G.rnd >> 17; G.rnd ^= G.rnd << 5; return G.rnd; }
static gobj_t *g_spawn(int kind)
{
    int i, old = -1;
    for (i = 0; i < NOBJ; i++) {
        if (!G.o[i].kind) break;
        if (G.o[i].kind >= O_BOOM && (old < 0 || G.o[i].t > G.o[old].t)) old = i;   /* an effect can go, a villain not */
    }
    if (i == NOBJ) {
        if (old < 0) return 0;
        i = old;
    }
    memset(&G.o[i], 0, sizeof G.o[i]);
    G.o[i].kind = (uint8_t)kind;
    return &G.o[i];
}
static void g_boom(int x, int y, int big)
{
    gobj_t *o = g_spawn(O_BOOM);
    if (!o) return;
    o->x = (int16_t)x; o->y = (int16_t)y; o->life = (uint16_t)(big ? 14 : 9); o->c = (uint8_t)big;
}
static void g_slash(int x, int y)
{
    gobj_t *o = g_spawn(O_SLASH);
    if (!o) return;
    o->x = (int16_t)x; o->y = (int16_t)y; o->life = 9;
}
static void g_throw(int kind, int x, int y, int vx, int vy, int life)
{
    gobj_t *o = g_spawn(kind);
    if (!o) return;
    o->x = (int16_t)x; o->y = (int16_t)y; o->vx = (int8_t)vx; o->vy = (int8_t)vy; o->life = (uint16_t)life;
}
static int32_t cat_x(int s) { return CAT_SLOT[s][0]; }
static int32_t cat_y(int s)                    /* a cat's top */
{
    return GROUND_Y + (CAT_SLOT[s][1] ? 9 : 3) - (CAT_BIG(CAT_SLOT[s][2]) ? 10 : 7);
}
static int foe_top(const gobj_t *o) { return o->y; }
/* the villain nearest the pack, or -1 */
static int g_nearest(void)
{
    int i, best = -1;
    for (i = 0; i < NOBJ; i++)
        if (G.o[i].kind == O_FOE && G.o[i].hp && G.o[i].x < 236 && (best < 0 || G.o[i].x < G.o[best].x)) best = i;
    return best;
}
/* a cat (or, big, one of the two fluffy ones) leaps at a villain */
static void g_pounce(int foe, int big)
{
    int s, k;
    gobj_t *o;
    for (k = 0; k < NCAT; k++) {
        s = big ? (G.big_next++ & 1 ? 0 : 11) : (G.cat_next++ % NCAT);
        if (!big && CAT_BIG(CAT_SLOT[s][2])) continue;
        if (!(G.away >> s & 1u) && G.cat_off[s] > -2.0f) break;
        if (big) return;
    }
    if (k == NCAT) return;
    o = g_spawn(O_POUNCE);
    if (!o) return;
    o->sub = (uint8_t)s; o->c = (uint8_t)foe; o->hp = (uint8_t)(big ? 2 : 1);
    o->x = (int16_t)cat_x(s); o->y = (int16_t)cat_y(s); o->vx = 9; o->vy = -5; o->life = 40;
    G.away |= 1u << s;
}
/* 0.3.5: hens out of the truck's cages, as many as the hit opened (sub 1: the last ones, who say thank you) */
static void g_hens(const gobj_t *f, int n, int last)
{
    while (n-- > 0) {
        gobj_t *c = g_spawn(O_CHICKEN);
        if (!c) return;
        c->x = (int16_t)(f->x + 18 + (int)(g_rand() % 24u)); c->y = (int16_t)(f->y - 4);
        c->vx = (int8_t)(-1 - (int)(g_rand() % 3u)); c->vy = (int8_t)(-3 - (int)(g_rand() % 3u));
        c->life = 170; c->c = (uint8_t)(g_rand() & 31u); c->sub = (uint8_t)last;
        G.freed++;
    }
    g_ev(GE_HENS, f->sub, f->x, f->y, last ? 3 : 1, G_OBJ_ID(f));
}
static void g_hurt(gobj_t *f, int dmg)
{
    if (!f->hp) return;
    f->hurt = 3;
    f->hp = (uint8_t)(f->hp > dmg ? f->hp - dmg : 0);
    if (f->sub == F_COOP) g_hens(f, f->hp ? 1 : 3, !f->hp);   /* each hit opens a cage; the last one, the rest */
    g_ev(f->hp ? GE_HIT : IS_BOSS(f->sub) ? GE_BOSS_DOWN : GE_DOWN, f->sub, f->x, f->y, f->hp, G_OBJ_ID(f));
    if (f->hp) return;
    g_boom(f->x + FOE_W[f->sub] / 2, f->y + FOE_H[f->sub] / 2, 1);
    G.punch_t = 12; G.punch_x = f->x + FOE_W[f->sub] / 2;   /* the camera punches in on the explosion */
    if (IS_BOSS(f->sub)) {                         /* a boss goes up in a string of them, and the street shakes */
        g_boom(f->x + 4, f->y + 6, 1);
        g_boom(f->x + FOE_W[f->sub] - 4, f->y + FOE_H[f->sub] - 6, 1);
        g_boom(f->x + FOE_W[f->sub] / 2, f->y - 4, 1);
        G.shake_amp = 5; G.shake_t = 14; G.shake_x = 1;
        G.punch_t = 24; G.down_t = 50; G.boss_t = 0;
    }
    if (f->sub == F_LANDLORD) {                    /* his papers go everywhere */
        int k;
        for (k = 0; k < 4; k++) {
            gobj_t *p = g_spawn(O_SPARK);
            if (!p) break;
            p->x = (int16_t)(f->x + 6 + k * 3); p->y = (int16_t)(f->y + 14); p->c = 1; p->life = 16;
            p->vx = (int8_t)((int)(g_rand() % 7u) - 2); p->vy = (int8_t)(-3 - (int)(g_rand() % 3u));
        }
    }
    if (f->sub == F_COOP) G.thanks_t = 0;
    if (f->sub == F_CARRIAGE) {                    /* the horse goes free */
        gobj_t *h = g_spawn(O_HORSE);
        if (h) { h->x = f->x; h->y = STREET_Y - 22; h->life = 150; }
        g_boom(f->x + 48, f->y + 10, 1);
        G.thanks_t = 0;
    }
    f->kind = O_NONE;
}
static void g_foe(void)
{
    int i, n = 0, k;
    gobj_t *o;
    for (i = 0; i < NOBJ; i++) if (G.o[i].kind == O_FOE) n++;
    if (n >= 3 || G.foe_wait || G.speed < 0.05f) return;
    k = G.foe_next++ % NFOE;
    if (G.scene == SC_SUBWAY) k = k == F_CARRIAGE ? F_LANDLORD : k == F_CAR || k == F_COOP ? F_CATCALL : k;   /* no street */
    if (k == F_CARRIAGE) for (i = 0; i < NOBJ; i++) if (G.o[i].kind == O_HORSE || (G.o[i].kind == O_FOE && G.o[i].sub == F_CARRIAGE)) k = F_LANDLORD;
    if (k == F_COOP) for (i = 0; i < NOBJ; i++) if (G.o[i].kind == O_FOE && G.o[i].sub == F_COOP) k = F_CATCALL;   /* one truck */
    o = g_spawn(O_FOE);
    if (!o) return;
    o->sub = (uint8_t)k; o->hp = FOE_HP[k]; o->x = 244; o->life = 600;
    G.seen |= 1u << k;
    o->y = (int16_t)((ON_STREET(k) ? STREET_Y : GROUND_Y + 6) - FOE_H[k]);
    o->vx = (int8_t)(k == F_CAR ? -5 : k == F_LANDLORD || k == F_CATCALL ? -2 : -3);
    o->c = (uint8_t)(g_rand() % 3u);
    G.foe_wait = 20;
    g_ev(GE_FOE, k, o->x, o->y, o->hp, G_OBJ_ID(o));
}
/* a boss walks in: the big landlord at dusk, on the boardwalk and in the subway, the big digger at night and on the
 * building site */
static void g_boss(void)
{
    int i;
    gobj_t *o;
    for (i = 0; i < NOBJ; i++) if (G.o[i].kind == O_FOE && IS_BOSS(G.o[i].sub)) return;   /* one at a time */
    o = g_spawn(O_FOE);
    if (!o) return;
    o->sub = (uint8_t)(G.scene == 1 || G.scene == 2 ? F_BOSS2 : F_BOSS1);
    o->hp = FOE_HP[o->sub]; o->x = 250; o->life = 900; o->vx = -2;
    o->y = (int16_t)(GROUND_Y + 6 - FOE_H[o->sub]);
    G.boss_t = 90;
    g_ev(GE_BOSS, o->sub, o->x, o->y, o->hp, G_OBJ_ID(o));
}
/* does a thrown thing at x, y (w x h) hit a villain? the first it hits takes dmg */
static int g_hits(int32_t x, int32_t y, int32_t w, int32_t h, int dmg)
{
    int j;
    for (j = 0; j < NOBJ; j++) {
        gobj_t *f = &G.o[j];
        if (f->kind != O_FOE) continue;
        if (x + w >= f->x && x <= f->x + FOE_W[f->sub] && y + h >= foe_top(f) && y <= f->y + FOE_H[f->sub]) {
            g_hurt(f, dmg);
            return 1;
        }
    }
    return 0;
}

/* the punch-ins as power-ups */
enum { PW_NONE, PW_STUTTER, PW_TAPE, PW_FREEZE, PW_REV, PW_HALF, PW_PIXEL, PW_FOG, PW_WAVE, PW_JUMP, PW_STOMP,
       PW_THROW, PW_MURK, PW_BRIGHT, PW_FILM, PW_CLOSE, PW_WIDE, PW_CODE };
static int g_power(int pi)
{
    switch (pi) {
    case PI_RPT4: case PI_RPT8: case PI_RPT16: case PI_RPT32: case PI_RPT8T: case PI_RPT16T: case PI_ROLL:
    case PI_RPTDN: case PI_TGATE: case PI_SCATTER: case PI_SPIN: return PW_STUTTER;
    case PI_TAPE: return PW_TAPE;
    case PI_FREEZE: return PW_FREEZE;
    case PI_REV: return PW_REV;
    case PI_HALF: return PW_HALF;
    case PI_CRUSH: return PW_PIXEL;
    case PI_BITS: return PW_CODE;                  /* 0.3.5: the green code rain */
    case PI_WASH: return PW_FOG;
    case PI_COMB: case PI_PHASE: case PI_FLANGE: case PI_WOBBLE: case PI_RING: case PI_BAND: return PW_WAVE;
    case PI_OCTUP: return PW_JUMP;
    case PI_OCTDN: return PW_STOMP;
    case PI_THROW: return PW_THROW;
    case PI_LPSW: return PW_MURK;
    case PI_HPSW: return PW_BRIGHT;
    case PI_VINYL: return PW_FILM;
    case PI_DRUMS: return PW_CLOSE;
    case PI_NODRUM: return PW_WIDE;
    }
    return PW_NONE;
}
#define BIG_SHAKE(n) do { G.shake_amp = 4; G.shake_t = (n); G.shake_x = 1; } while (0)

static void g_step(void);
/* a look at the engine, 30 times a second */
static void game_feed(const eng_watch_t *w, int playing, float bpm)
{
    int p, i, pw = playing ? g_power(eng_live.pi) : PW_NONE;
    float zw = G.cam_z, xw = G.cam_x;
    uint8_t mutes = eng_live.mutes, unmuted;
    int fx_hit = w->hits[PT_FX] != G.hits[PT_FX];
    float run;
    if (!G.rnd) G.rnd = 625341649u;
    if (G.cam_z < 1.0f) { G.cam_z = 1.4f; G.cam_x = 30.0f; }
    G.n++;
    /* the game's clock: the power-ups bend it */
    G.speed = pw == PW_HALF ? 0.5f : pw == PW_FREEZE ? 0.0f
            : pw == PW_TAPE ? viz_clampf(1.0f - (float)G.pi_t / 24.0f, 0.0f, 1.0f) : 1.0f;
    run = (bpm > 200.0f ? 200.0f : bpm) * (1.0f / 120.0f) * 2.0f;   /* speedcore: the street stays readable */
    if (playing) G.scroll += pw == PW_REV ? -run : run * G.speed;
    if (G.speed > 0.05f) G.frame = playing ? ((int)(w->beat * 4.0f)) & 3 : 1;
    /* a new section: the backdrop changes (and each style starts on its own), the camera pulls back, a boss */
    if (playing && (!G.play_was || w->sect != G.sect_was || eng_song.sg[SG_GENRE] != G.style_was)) {
        /* 0.3.5: five stages now, so each style shows four of them; every style passes through the subway */
        G.scene = (w->sect + eng_song.sg[SG_GENRE]) % NSCENE;
        if (eng_song.sg[SG_GENRE] % NSCENE == 0 && (w->sect & 3) == 3) G.scene = SC_SUBWAY;
        G.stage = w->sect; G.stage_t = 45;
        g_ev(GE_STAGE, G.scene, 0, 0, w->sect & 3, 0);
        G.train_t = 0;                             /* the subway: a train pulls in */
        {                                          /* the weather: by section; D is rain and snow, and night where it isn't */
            int sd = w->sect & 3, wx = WX_SECT[sd], night = sd == 3 && G.scene != 1 && G.scene != 3;
            if (wx != G.wx || night != G.night) {
                G.wx = (uint8_t)wx; G.night = (uint8_t)night; G.wx_t = 0;
                g_ev(GE_WEATHER, wx, 0, 0, night, 0);
            }
        }
        if (G.play_was && w->sect != G.sect_was) { G.pull_t = 60; BIG_SHAKE(10); g_boss(); }
    }
    G.sect_was = w->sect; G.play_was = playing; G.style_was = eng_song.sg[SG_GENRE];
    /* mutes: a part's cats walk off; unmuted, they run back in a puff of smoke (the kick or the bass back: a drop) */
    unmuted = (uint8_t)(G.mutes_was & ~mutes);
    if (playing && unmuted) {
        for (i = 0; i < NCAT; i++) if (unmuted >> cat_part(i) & 1u) g_boom(cat_x(i) + 7, cat_y(i) + 3, 0);
        if (unmuted & (1u << PT_KICK | 1u << PT_BASS)) { BIG_SHAKE(10); G.punch_t = 10; G.punch_x = KAREN_X + 40; }
    }
    G.mutes_was = mutes;
    /* the power-ups: a sparkle when one starts; letting go of a long one is a drop */
    if (eng_live.pi && !G.pi_was) G.power_t = 14;
    if (!eng_live.pi && G.pi_was && G.pi_t > 15 && playing) BIG_SHAKE(8);
    G.pi_t = eng_live.pi ? G.pi_t + 1 : 0;
    G.pi_was = eng_live.pi;
    /* a fill: a gang of villains; its end, a drop */
    if (playing && eng_live.fill && !G.fill_was) { G.foe_wait = 0; g_foe(); G.foe_wait = 0; g_foe(); }
    if (playing && !eng_live.fill && G.fill_was) BIG_SHAKE(8);
    G.fill_was = eng_live.fill;
    for (p = 0; p < NPART; p++) {
        int hit = w->hits[p] != G.hits[p];
        G.hits[p] = w->hits[p];
        if (!hit || !playing || (mutes >> p & 1u)) continue;   /* a muted part brings nothing */
        switch (p) {
        case PT_KICK: {
            int f = g_nearest(), a = 1 + (w->vel[PT_KICK] >= 96) + (w->vel[PT_KICK] >= 120);
            if (G.shake_t <= 2 || G.shake_amp <= a) { G.shake_amp = a; G.shake_t = 2; G.shake_x = 0; }   /* by its velocity */
            G.shake = 3; G.kick_glow = 4;
            if (f >= 0 && G.o[f].x < 214) g_pounce(f, 0);
            if (G.bass_idle > 60 && (++G.kicks & 3) == 0) g_foe();
            break;
        }
        case PT_SNARE:                             /* Karen throws a croissant */
            g_throw(O_CROI, KAREN_X + 20, GROUND_Y + 6 - 32, 8, -3, 36);
            G.flash = 4;
            break;
        case PT_HATS:                              /* the paws kick up dust */
            for (i = 0; i < 2; i++) {
                gobj_t *o = g_spawn(O_SPARK);
                if (!o) break;
                o->x = (int16_t)(10 + (int)(g_rand() % 140u)); o->y = GROUND_Y + 8;
                o->vx = (int8_t)(-2 - (int)(g_rand() % 3u)); o->vy = (int8_t)(-1 - (int)(g_rand() % 2u)); o->life = 7;
            }
            break;
        case PT_PERC:                              /* a rat runs up with a pizza slice */
            g_throw(O_RAT, -24, RAT_Y, 7, 0, 50);
            break;
        case PT_BASS:
            G.bass_idle = 0;
            g_foe();
            break;
        case PT_LEAD: {                            /* a pigeon flies over and drops one */
            int note = w->note[PT_LEAD] < 0 ? 60 : w->note[PT_LEAD];
            gobj_t *o = g_spawn(O_PIGEON);
            if (o) { o->x = -12; o->y = (int16_t)(58 - (note % 24)); o->vx = 6; o->life = 50; o->c = (uint8_t)(10 + (g_rand() & 7u)); }
            break;
        }
        case PT_PAD: break;
        case PT_FX: {                              /* the big fluffy cats; a hard hit with nothing to fight: a blast */
            int f = g_nearest();
            if (f >= 0) g_pounce(f, 1);
            else {
                int32_t bx = 130 + (int)(g_rand() % 100u);
                g_boom(bx, 20 + (int)(g_rand() % 30u), 1);
                if (w->vel[PT_FX] >= 110) { G.punch_t = 8; G.punch_x = bx; }
            }
            break;
        }
        }
    }
    if (pw == PW_THROW && playing && (G.n & 3) == 0) g_throw(O_CROI, KAREN_X + 20, GROUND_Y + 6 - 32, 8, -3 - (int)(G.n >> 2 & 1u), 36);
    G.stars += (w->env[PT_PAD] * 1.6f - G.stars) * 0.25f;
    if (!playing) G.wx_e *= 0.9f;                  /* the weather: the hats bring the rain on, the pad the snow */
    else {
        float to = G.wx == WX_SNOW ? 0.45f + w->env[PT_PAD] * 0.8f
                 : G.wx == WX_MIX ? 0.45f + (w->env[PT_HATS] + w->env[PT_PAD]) * 0.45f : 0.45f + w->env[PT_HATS] * 0.9f;
        if (eng_live.fill) to += 0.5f;
        G.wx_e += (viz_clampf(to, 0.0f, 1.0f) - G.wx_e) * 0.08f;
    }
    if (G.wx_t < 1000) G.wx_t++;
    if (G.bolt_t) G.bolt_t--;
    else if (playing && WX_RAINS(G.wx) && fx_hit && w->vel[PT_FX] >= 100 && !(mutes >> PT_FX & 1u)) {
        G.bolt_t = 5; G.bolt_x = 30 + (int)(g_rand() % 180u);
    }
    /* real-time things: the banners, the shake, the camera */
    if (G.shake) G.shake--;
    if (G.shake_t) G.shake_t--;
    if (G.flash) G.flash--;
    if (G.kick_glow) G.kick_glow--;
    if (G.stage_t) G.stage_t--;
    if (G.thanks_t) G.thanks_t--;
    if (G.boss_t) G.boss_t--;
    if (G.down_t) G.down_t--;
    if (G.power_t) G.power_t--;
    if (G.punch_t) G.punch_t--;
    if (G.pull_t) G.pull_t--;
    if (G.foe_wait) G.foe_wait--;
    if (playing && G.bass_idle < 1000) G.bass_idle++;
    for (i = 0; i < NCAT; i++) {                   /* the cats of a muted part walk off left, and come back */
        float to = (mutes >> cat_part(i) & 1u) && playing ? -(float)(cat_x(i) + 30) : 0.0f;
        if (G.cat_off[i] > to) G.cat_off[i] = G.cat_off[i] - 5.0f < to ? to : G.cat_off[i] - 5.0f;
        else if (G.cat_off[i] < to) G.cat_off[i] = G.cat_off[i] + 7.0f > to ? to : G.cat_off[i] + 7.0f;
    }
    {
        int f = g_nearest(), boss = 0;
        float z, focus, vw, k;
        for (i = 0; i < NOBJ; i++) if (G.o[i].kind == O_FOE && IS_BOSS(G.o[i].sub) && G.o[i].x < 240) boss = 1;
        /* a section or a boss pulls back; a blast punches in (a boss's last one even while it is pulled back) */
        int punch = G.punch_t && (G.down_t || !(G.pull_t || boss));
        z = punch ? 1.8f : (G.pull_t || boss || pw == PW_WIDE) ? 1.15f : pw == PW_CLOSE ? 1.9f : 1.4f;
        focus = punch ? (float)G.punch_x
              : pw == PW_CLOSE ? (float)KAREN_X + 11.0f
              : f >= 0 ? ((float)KAREN_X + 11.0f + (float)(G.o[f].x + FOE_W[G.o[f].sub] / 2)) * 0.5f
              : (float)KAREN_X + 30.0f;
        k = punch ? 0.35f : 0.12f;
        G.cam_z += (z - G.cam_z) * k;
        vw = 240.0f / G.cam_z;
        G.cam_x += (focus - vw * 0.5f - G.cam_x) * k;
        if (G.cam_x > 240.0f - vw) G.cam_x = 240.0f - vw;
        if (G.cam_x > (float)KAREN_X - 6.0f) G.cam_x = (float)KAREN_X - 6.0f;   /* Karen always in the picture */
        if (G.cam_x < 0.0f) G.cam_x = 0.0f;
        G.settling = (uint8_t)((G.cam_z - zw) * (G.cam_z - zw) > 1e-5f || (G.cam_x - xw) * (G.cam_x - xw) > 0.01f);
    }
    if (pw != G.pw) g_ev(GE_POWER, pw, 0, 0, 0, 0);
    G.pw = pw;
    if (pw == PW_STOMP && (G.n & 1)) { G.shake_amp = 1; G.shake_t = 2; G.shake_x = 0; }
    /* the game's own clock: a power-up slows it, stops it, or plays it in jerks */
    if (pw == PW_STUTTER) { if ((G.n % 3u) == 0) for (i = 0; i < 3; i++) g_step(); }
    else {
        G.acc += G.speed;
        while (G.acc >= 1.0f) { G.acc -= 1.0f; g_step(); }
    }
}

/* everything that moves, one frame on */
static void g_step(void)
{
    int i;
    G.wclk += 1.0f;
    if (G.wclk > 1.0e6f) G.wclk = 0.0f;
    if (G.scene == SC_SUBWAY) {                    /* the subway: a train pulls in, stands, pulls out, and another */
        if (!G.train_t) G.train_p = (int32_t)(G.scroll * 0.55f) + 110;
        if (++G.train_t >= 600) G.train_t = 0;
    }
    for (i = 0; i < NOBJ; i++) {
        gobj_t *o = &G.o[i];
        if (!o->kind) continue;
        o->t++;
        if (o->hurt) o->hurt--;
        if (o->t >= o->life) {
            if (o->kind == O_POUNCE) G.away &= ~(1u << o->sub);
            if (o->kind == O_FOE) g_ev(GE_LEAVE, o->sub, o->x, o->y, o->hp, i);
            o->kind = O_NONE;
            continue;
        }
        switch (o->kind) {
        case O_CROI:
        case O_PIZZA:
            o->x = (int16_t)(o->x + o->vx); o->y = (int16_t)(o->y + o->vy);
            if (o->t & 1) o->vy = (int8_t)(o->vy + 1);
            if (g_hits(o->x, o->y, 7, 5, 1)) { g_boom(o->x + 3, o->y + 2, 0); o->kind = O_NONE; }
            else if (o->y > GROUND_Y + 8) { g_boom(o->x + 3, GROUND_Y + 8, 0); o->kind = O_NONE; }
            break;
        case O_RAT:
            o->x = (int16_t)(o->x + o->vx);
            if (o->t == 9) g_throw(O_PIZZA, o->x + 16, o->y - 4, 7, -4, 40);
            if (!o->back) {                        /* 0.3.5: a rat that reaches the hens' truck chews a cage open */
                int j;
                for (j = 0; j < NOBJ; j++) {
                    gobj_t *f = &G.o[j];
                    if (f->kind == O_FOE && f->sub == F_COOP && f->hp && o->x + 20 >= f->x + 16 && o->x <= f->x + 44) {
                        g_slash(f->x + 24, f->y + 2);
                        g_hurt(f, 1);
                        o->back = 1;
                        break;
                    }
                }
            }
            break;
        case O_PIGEON:
            o->x = (int16_t)(o->x + o->vx);
            o->y = (int16_t)(o->y + ((G.n >> 2) & 1 ? 1 : -1));
            if (o->t == o->c) g_throw(O_PIZZA, o->x + 4, o->y + 5, 4, 0, 40);
            break;
        case O_FOE:
            if (IS_BOSS(o->sub) ? (o->x > BOSS_STOP || o->t > 750) : (o->x > FOE_STOP || o->t > 360))
                o->x = (int16_t)(o->x + o->vx);   /* squares up, then gives up */
            break;
        case O_POUNCE: {
            gobj_t *f = &G.o[o->c];
            int big = o->hp == 2;
            if (!o->back) {
                int32_t tx = f->kind == O_FOE ? f->x + 4 : 250;
                o->x = (int16_t)(o->x + (tx > o->x ? o->vx : -o->vx));
                o->y = (int16_t)(o->y + o->vy);
                if (o->y < GROUND_Y - 30) o->vy = 2;
                if (f->kind == O_FOE && o->x + 14 >= f->x && o->x <= f->x + FOE_W[f->sub]) {
                    g_slash(f->x + FOE_W[f->sub] / 2 - 6, f->y + FOE_H[f->sub] / 2 - 8);
                    if (big) g_slash(f->x + FOE_W[f->sub] / 2, f->y + FOE_H[f->sub] / 2 - 4);
                    g_hurt(f, big ? 2 : 1);
                    o->back = 1;
                } else if (f->kind != O_FOE || o->x > 236) o->back = 1;
            } else {
                int32_t hx = cat_x(o->sub), hy = cat_y(o->sub);
                o->x = (int16_t)(o->x - 10);
                o->y = (int16_t)(o->y + (hy > o->y ? 2 : hy < o->y ? -2 : 0));
                if (o->x <= hx) { G.away &= ~(1u << o->sub); o->kind = O_NONE; }
            }
            break;
        }
        case O_HORSE:                              /* trots up beside the pack, thanks them, gallops off free */
            if (o->t < 30) { if (o->x > 150) o->x = (int16_t)(o->x - 3); }
            else if (o->t == 30) {
                gobj_t *h = g_spawn(O_HEART);
                G.thanks_t = 60;
                if (h) { h->x = (int16_t)(o->x + 4); h->y = (int16_t)(o->y - 10); h->life = 40; h->vy = -1; }
            } else if (o->t > 90) o->x = (int16_t)(o->x + 6);
            if (o->x > 250) o->kind = O_NONE;
            break;
        case O_CHICKEN:                            /* 0.3.5: flaps down off the truck, hops to the pack, runs off free */
            if (o->vy || o->y < GROUND_Y + 1) {
                o->y = (int16_t)(o->y + o->vy);
                if (o->t & 1) o->vy = (int8_t)(o->vy + 1);
                if (o->y >= GROUND_Y + 1) { o->y = GROUND_Y + 1; o->vy = 0; }
            }
            if (o->t < 70) { if (o->x > 120 + (o->c & 31)) o->x = (int16_t)(o->x + (o->vy ? o->vx : -2)); }
            else if (o->t == 70) {
                if (o->sub && !G.thanks_t) G.thanks_t = 60;
                if ((o->c & 3) == 0 || o->sub) {
                    gobj_t *h = g_spawn(O_HEART);
                    if (h) { h->x = (int16_t)(o->x); h->y = (int16_t)(o->y - 10); h->life = 30; h->vy = -1; }
                }
            } else if (o->t > 90) o->x = (int16_t)(o->x + 5);
            if (o->x > 250) o->kind = O_NONE;
            break;
        case O_HEART:
            if (o->t & 1) o->y = (int16_t)(o->y + o->vy);
            break;
        case O_SPARK:
            o->x = (int16_t)(o->x + o->vx); o->y = (int16_t)(o->y + o->vy);
            if (o->t & 1) o->vy = (int8_t)(o->vy + 1);
            break;
        }
        if (o->kind && (o->x < -80 || o->x > 262)) {
            if (o->kind == O_POUNCE) G.away &= ~(1u << o->sub);
            o->kind = O_NONE;
        }
    }
}

static int game_moving(void)
{
    int i;
    if (G.play_was || G.shake || G.stage_t || G.thanks_t || G.stars > 0.02f || G.bolt_t) return 1;
    if (G.shake_t || G.punch_t || G.pull_t || G.boss_t || G.down_t || G.power_t || G.settling) return 1;
    for (i = 0; i < NCAT; i++) if (G.cat_off[i] != 0.0f) return 1;
    for (i = 0; i < NOBJ; i++) if (G.o[i].kind) return 1;
    return 0;
}

/* ------------------------------------------------------------- the drawing --- */
static uint32_t g_hash(uint32_t x) { x ^= x >> 16; x *= 73244475u; x ^= x >> 16; x *= 73244475u; x ^= x >> 16; return x; }
static const int8_t SIN16[16] = {0, 38, 71, 92, 100, 92, 71, 38, 0, -38, -71, -92, -100, -92, -71, -38};

/* the five backdrops: 0 dusk, 1 night, 2 the building site (a hazy day), 3 the boardwalk (neon night), 4 the subway
 * (an elevated platform at sundown, 0.3.5) */
static const char *const SCENE_NAME[NSCENE] = {"DUSK", "NIGHT", "BUILDING SITE", "BOARDWALK", "SUBWAY"};
static const uint16_t SKY_COL[NSCENE][6] = {
    {G_SKY0, G_SKY1, G_SKY2, G_SKY3, G_SKY4, G_SKY5},
    {RGB(4, 4, 16), RGB(8, 10, 30), RGB(12, 16, 44), RGB(18, 24, 60), RGB(26, 32, 74), RGB(36, 40, 86)},
    {RGB(70, 112, 172), RGB(96, 138, 190), RGB(128, 164, 204), RGB(160, 188, 214), RGB(196, 204, 210), RGB(224, 212, 190)},
    {RGB(18, 4, 28), RGB(38, 8, 54), RGB(66, 12, 78), RGB(104, 18, 94), RGB(150, 28, 100), RGB(210, 56, 110)},
    {RGB(20, 30, 60), RGB(30, 50, 90), RGB(50, 80, 120), RGB(90, 110, 140), RGB(160, 130, 120), RGB(230, 150, 90)},
};
static const uint16_t FAR_COL[NSCENE] = {G_FAR, RGB(18, 20, 42), RGB(118, 126, 146), RGB(36, 10, 48), RGB(40, 46, 70)};

/* a disc of radius r at cx, cy; cut by the haze (lines missing near its foot) when haze */
static void g_disc(int32_t cx, int32_t cy, int32_t r, uint16_t top, uint16_t foot, int haze)
{
    int32_t yy;
    for (yy = -r; yy <= (haze ? 2 : r); yy++) {
        int32_t h = r;
        if (haze && ((yy > -6 && (yy & 3) == 0) || (yy > -2 && (yy & 1) == 0))) continue;
        while (h > 0 && h * h > r * r - yy * yy) h--;
        g_rect(cx - h, cy + yy, 2 * h + 1, 1, yy < -r / 3 ? top : foot);
    }
}

static void g_sky(int32_t pc)
{
    static const uint8_t SKY_Y[7] = {0, 40, 50, 58, 66, 74, 104};   /* the bands where the camera sees them */
    const uint16_t *sky = SKY_COL[G.night ? 1 : G.scene];
    int i, k, dark = G.scene == 1 || G.scene == 3 || G.night, cloud = G.wx != WX_CLEAR && G.wx_t > 20;
    int32_t sx = pc * 9 / 10;                      /* the sky hardly moves with the camera */
    for (i = 0; i < 6; i++) {
        uint16_t c = sky[i];
        if (G.bolt_t >= 3) c = RGB(200, 196, 236);                                  /* lightning: the sky flashes */
        else if (cloud) {                          /* rain or snow: an overcast sky, grey (lighter for snow) */
            int32_t r = c >> 11 & 31, g = c >> 6 & 31, b = c & 31, l = (r * 5 + g * 9 + b * 2) >> 4;
            l += WX_SNOWS(G.wx) ? (dark ? 3 : 4) : 0;
            r = (r + l * 3) >> 2; g = (g + l * 3) >> 2; b = (b + l * 3) >> 2;
            if (G.wx == WX_RAIN) { r = r * 4 / 5; g = g * 4 / 5; b = b * 4 / 5 + 1; }
            c = (uint16_t)((r > 31 ? 31 : r) << 11 | (g > 31 ? 31 : g) << 6 | (b > 31 ? 31 : b));
        }
        g_rect(-8, SKY_Y[i], 260, SKY_Y[i + 1] - SKY_Y[i], c);
        if (i)                                     /* an 8-bit dither on each edge */
            for (k = (i & 1) * 2 - 8; k < 252; k += 4) g_rect(k, SKY_Y[i] - 1, 2, 1, c);
    }
    if (cloud) {                                   /* rain or snow: no sun, moon or stars; low clouds drift */
        int32_t off = (int32_t)(G.wclk * 0.3f);
        uint16_t cc = WX_SNOWS(G.wx) ? (dark ? RGB(96, 100, 120) : RGB(214, 216, 224)) : (dark ? RGB(40, 42, 56) : RGB(110, 112, 128));
        for (i = 0; i < 5; i++) {
            int32_t cx = (int32_t)((uint32_t)(i * 71 + 500 - off) % 340u) - 50 + sx, cy = 24 + (i & 1) * 8;
            g_rect(cx, cy, 44, 5, cc);
            g_rect(cx + 8, cy - 3, 22, 3, cc);
        }
        return;
    }
    if (G.scene != 2 || G.night) {                /* the stars: the pad lights them (always some at night) */
        int lit = (int)(viz_clampf(G.stars, 0.0f, 1.0f) * 3.0f) + (G.scene == 1 || G.night);
        for (i = 0; i < 26; i++) {
            uint32_t h = g_hash((uint32_t)i * 7919u + 3u);
            int32_t x = (int32_t)(h % 240u) + sx, y = 22 + (int32_t)(h >> 8 & 63u) % 44;
            int tw = (int)((G.n + h) >> 3 & 3u);
            uint16_t c = lit + (tw == 0) >= 3 ? RGB(255, 250, 220) : lit + (tw == 0) >= 2 ? RGB(190, 180, 230)
                       : lit + (tw == 0) >= 1 ? RGB(120, 100, 170) : RGB(70, 56, 110);
            g_rect(x, y, 1, 1, c);
            if (lit >= 2 && (h & 3u) == 0) { g_rect(x - 1, y, 3, 1, c); g_rect(x, y - 1, 1, 3, c); }
        }
    } else {                                       /* the building site: a hazy day, a few slow clouds */
        int32_t off = (int32_t)(G.scroll * 0.05f);
        for (i = 0; i < 4; i++) {
            int32_t cx = (int32_t)((uint32_t)(i * 83 + 400 - off) % 320u) - 40 + sx, cy = 38 + i * 7;
            g_rect(cx, cy, 30, 4, RGB(236, 238, 240));
            g_rect(cx + 6, cy - 3, 14, 3, RGB(236, 238, 240));
            g_rect(cx + 2, cy + 4, 26, 1, RGB(200, 208, 218));
        }
    }
    switch (G.night ? 1 : G.scene) {
    case 0: g_disc(190 + sx, 68, 16, G_SUN, G_SUN2, 1); break;                 /* the sun, low, in the haze */
    case 1:                                                                    /* the moon */
        g_disc(176 + sx, 50, 9, RGB(236, 234, 214), RGB(214, 212, 196), 0);
        g_rect(172 + sx, 47, 3, 2, RGB(190, 188, 176));
        g_rect(179 + sx, 52, 2, 2, RGB(190, 188, 176));
        break;
    case 2: g_disc(56 + sx, 46, 7, RGB(255, 250, 220), RGB(255, 240, 190), 0); break;   /* a high white sun */
    case 3: g_disc(200 + sx, 66, 13, RGB(255, 130, 190), RGB(255, 90, 150), 1); break;  /* a big pink moon */
    case 4: g_disc(70 + sx, 70, 12, RGB(255, 210, 150), RGB(240, 150, 90), 1); break;   /* the subway: a low sun */
    }
}

/* a tower crane: its mast, its jib, the counterweight, the hook swinging */
static void g_crane(int32_t x, int32_t base, uint16_t c)
{
    int32_t top = base - 30, k, sw = SIN16[(G.n >> 2) & 15] / 40;
    g_rect(x, top, 3, 40, c);
    for (k = top + 2; k < base; k += 5) g_rect(x - 1, k, 5, 1, c);           /* the lattice */
    g_rect(x - 16, top - 2, 70, 3, c);                                        /* the jib */
    g_rect(x - 16, top + 1, 8, 5, RGB(90, 90, 96));                           /* the counterweight */
    g_rect(x + 1, top - 7, 1, 5, c);
    g_rect(x + 40 + sw, top + 1, 1, 16, RGB(60, 60, 64));                     /* the cable */
    g_rect(x + 38 + sw, top + 17, 5, 3, RGB(60, 60, 64));                     /* the hook */
}
/* the big wheel on the pier: the rim, the spokes and the cars turning, its lights blinking with the hats */
static void g_wheel(int32_t cx, int32_t cy, int32_t r)
{
    int k, rot = (int)(G.n >> 3);
    uint16_t leg = RGB(70, 30, 90);
    for (k = 0; k < 10; k++) {                                                /* the legs */
        g_rect(cx - k * 2 - 1, cy + k * 4, 2, 4, leg);
        g_rect(cx + k * 2, cy + k * 4, 2, 4, leg);
    }
    for (k = 0; k < 16; k++) {
        int32_t px = cx + SIN16[k] * r / 100, py = cy + SIN16[(k + 4) & 15] * r / 100;
        int lit = ((uint32_t)k + G.hits[PT_HATS]) % 3u == 0;
        g_rect(px - 1, py - 1, 3, 3, lit ? RGB(255, 240, 160) : RGB(150, 60, 160));
        if ((k & 1) == 0) {                                                   /* a spoke, in dots */
            int j;
            for (j = 1; j < 4; j++) g_rect(cx + SIN16[k] * r * j / 400, cy + SIN16[(k + 4) & 15] * r * j / 400, 1, 1, leg);
        }
    }
    for (k = 0; k < 8; k++) {                                                 /* the cars */
        int a = (k * 2 + rot) & 15;
        int32_t px = cx + SIN16[a] * r / 100, py = cy + SIN16[(a + 4) & 15] * r / 100;
        g_rect(px - 2, py + 1, 5, 4, k & 1 ? RGB(60, 220, 255) : RGB(255, 70, 190));
    }
    g_rect(cx - 2, cy - 2, 5, 5, RGB(255, 240, 160));
}

/* the skyline far off, with its water towers (cranes on the building site, the big wheel on the boardwalk) */
static void g_far(int32_t pc)
{
    int32_t off = (int32_t)(G.scroll * 0.2f), base = 86, x, sx = pc * 3 / 5;
    int32_t b0 = off / 22;
    uint16_t fc = FAR_COL[G.scene];
    for (x = -(off % 22) - 22; x < 262; x += 22) {
        uint32_t h = g_hash((uint32_t)(b0 + (x + off % 22) / 22) * 2654435761u);
        int32_t ht = 16 + (int32_t)(h % 30u), w = 16 + (int32_t)(h >> 8 & 7u);
        int32_t top = base - ht, k, bx = x + sx;
        if (G.scene == 3) ht = ht / 2;             /* the boardwalk: low and wide */
        top = base - ht;
        g_rect(bx, top, w, ht + 34, fc);
        if ((G.scene < 2 || G.scene == SC_SUBWAY) && (h >> 16 & 1u)) {       /* a water tower: the tank, its cone, its legs */
            int32_t tx = bx + 3 + (int32_t)(h >> 20 & 3u);
            g_rect(tx + 1, top - 3, 1, 3, fc);
            g_rect(tx + 5, top - 3, 1, 3, fc);
            g_rect(tx, top - 9, 7, 6, fc);
            g_rect(tx + 1, top - 11, 5, 2, fc);
            g_rect(tx + 3, top - 12, 1, 1, fc);
        }
        if (G.scene == 2 && (h >> 16 & 3u) == 0) g_crane(bx + 8, top, RGB(232, 176, 40));
        for (k = 0; k < 4; k++) {                  /* a few lit windows, flickering with the hats */
            uint32_t hw = g_hash(h + (uint32_t)k);
            uint16_t wc = G.scene == 3 ? (hw & 16u ? RGB(255, 60, 200) : RGB(60, 230, 255))
                        : G.scene == 2 && !G.night ? RGB(180, 196, 214) : G.scene == 1 || G.night ? RGB(255, 222, 120) : G_FARW;
            if ((hw & 3u) == 0 && ((hw >> 4) + G.hits[PT_HATS]) % 5u)
                g_rect(bx + 3 + (int32_t)(hw >> 8) % (w - 6), top + 3 + (int32_t)(hw >> 16) % (ht - 3 > 1 ? ht - 3 : 1), 2, 2, wc);
        }
    }
    if (G.scene == 3) {                            /* the big wheel comes past now and then */
        int32_t wx = 300 - (off * 2 % 420);
        g_wheel(wx + sx, 58, 20);
    }
}

/* the row of brownstones the pack runs past: cornices, windows lit by the pad, stoops, street lamps.
 * The building site puts scaffolding and a plywood fence in front of some; the boardwalk is shops with neon signs */
/* 0.3.5: the subway: an elevated platform. A silver train pulls in behind it, stands, and pulls out; the green steel
 * canopy on its columns, a sign hanging from it, its lamps */
static void g_subway(int32_t pc, int lit, int snow)
{
    int32_t off = (int32_t)(G.scroll * 0.55f), x, sx = pc * 3 / 10, span = 44, k;
    uint16_t steel = RGB(46, 110, 80), steel2 = RGB(30, 76, 56);
    g_rect(-8, GROUND_Y - 6, 300, 6, RGB(54, 50, 56));                      /* the far track's girder */
    if (G.train_t < 420) {                                                   /* the train */
        int32_t t = G.train_t, d;
        if (t < 120) { int32_t u = 120 - t; d = 600 * u * u / 14400; }       /* pulling in, slowing */
        else if (t < 300) d = 0;
        else { int32_t v = t - 300; d = -700 * v * v / 14400; }              /* pulling out, faster */
        for (k = 0; k < 8; k++) {
            int32_t cx = G.train_p + d - off + sx + k * 64, w;
            if (cx > 250 || cx + 62 < -10) continue;
            g_rect(cx, GROUND_Y - 32, 62, 27, RGB(176, 180, 188));           /* the car, steel */
            g_rect(cx, GROUND_Y - 32, 62, 2, RGB(214, 218, 224));            /* its roof */
            g_rect(cx, GROUND_Y - 13, 62, 2, RGB(170, 40, 150));             /* a stripe along it */
            for (w = 0; w < 4; w++) {
                int32_t wx = cx + 4 + w * 15;
                if (w == 1 || w == 3) g_rect(wx, GROUND_Y - 27, 8, 19, RGB(140, 144, 152));   /* the doors */
                g_rect(wx + 1, GROUND_Y - 26, 6, 7, lit >= 1 || G.night ? RGB(255, 236, 170) : RGB(70, 80, 96));
            }
            if (!k) g_rect(cx, GROUND_Y - 24, 2, 4, RGB(255, 240, 200));     /* its light, in front */
        }
    }
    for (x = -(off % span) - span; x < 290; x += span) {                    /* the canopy's columns, the platform's lamps */
        int32_t bx = x + sx;
        uint32_t h = g_hash((uint32_t)((off / span) + (x + off % span) / span) * 40503u + 11u);
        g_rect(bx + 20, GROUND_Y - 44, 3, 44, steel);
        g_rect(bx + 18, GROUND_Y - 44, 7, 2, steel2);                       /* its head */
        g_rect(bx + 6, GROUND_Y - 41, 4, 3, lit >= 1 ? RGB(255, 236, 160) : RGB(170, 150, 100));   /* a lamp */
        if ((h & 3u) == 0) {                                                 /* a sign, no words: a bar and a dot */
            g_rect(bx + 28, GROUND_Y - 41, 1, 4, G_INK);
            g_rect(bx + 26, GROUND_Y - 37, 16, 7, G_INK);
            g_rect(bx + 28, GROUND_Y - 35, 6, 1, RGB(240, 240, 240));
            g_rect(bx + 36, GROUND_Y - 36, 4, 4, h & 4u ? RGB(250, 160, 40) : RGB(60, 140, 230));
        }
    }
    g_rect(-8, GROUND_Y - 50, 300, 6, steel);                               /* the canopy */
    g_rect(-8, GROUND_Y - 44, 300, 1, steel2);
    if (snow) g_rect(-8, GROUND_Y - 51, 300, 2, RGB(240, 244, 250));
}
static void g_mid(int32_t pc)
{
    static const uint16_t STONE[4] = {RGB(104, 56, 46), RGB(92, 50, 46), RGB(116, 50, 42), RGB(84, 58, 52)};
    int32_t off = (int32_t)(G.scroll * 0.55f), x, span = 44, sx = pc * 3 / 10;
    int32_t b0 = off / span;
    int lit = (int)(viz_clampf(G.stars, 0.0f, 1.0f) * 3.0f) + (G.scene == 1) + 2 * G.night;
    int snow = WX_SNOWS(G.wx) && G.wx_t > 40;     /* snow settles on the cornices, the signs and the lamps */
    if (G.scene == SC_SUBWAY) { g_subway(pc, lit, snow); return; }
    for (x = -(off % span) - span; x < 290; x += span) {
        uint32_t h = g_hash((uint32_t)(b0 + (x + off % span) / span) * 40503u + 11u);
        int32_t bx = x + sx, ht = 30 + (int32_t)(h % 8u), top = GROUND_Y - ht, r, c;   /* low: the sky shows */
        uint16_t st = STONE[h >> 4 & 3u];
        if (G.scene == 1) st = (uint16_t)((st >> 1) & 0x7BEF);                   /* night: darker stone */
        if (G.scene == 3) {                                                       /* the boardwalk: a shop */
            static const uint16_t SHOP[4] = {RGB(60, 30, 80), RGB(40, 40, 90), RGB(80, 30, 60), RGB(30, 60, 80)};
            uint16_t neon = h & 32u ? RGB(255, 70, 200) : RGB(60, 230, 255);
            int on = (G.n + h) % 40u > 3u || G.kick_glow;
            top = GROUND_Y - 32;
            g_rect(bx, top, span, 32, SHOP[h >> 4 & 3u]);
            g_rect(bx + span - 1, top, 1, 32, RGB(20, 10, 30));
            g_rect(bx + 4, top + 4, span - 10, 6, on ? neon : RGB(70, 40, 80));     /* the sign */
            g_rect(bx + 6, top + 6, span - 14, 2, on ? RGB(255, 255, 240) : RGB(70, 40, 80));
            for (c = 0; c < span - 4; c += 8) {                                    /* the striped awning */
                g_rect(bx + 2 + c, top + 13, 4, 5, RGB(230, 40, 60));
                g_rect(bx + 6 + c, top + 13, 4, 5, RGB(250, 240, 230));
            }
            g_rect(bx + 4, top + 19, span - 12, 10, lit >= 1 ? RGB(255, 200, 120) : RGB(120, 80, 70));   /* the window */
            g_rect(bx + 8, top + 21, 6, 11, RGB(40, 20, 40));                         /* the door */
            if (snow) g_rect(bx, top - 1, span, 2, RGB(240, 244, 250));
            continue;
        }
        g_rect(bx, top, span, ht, st);
        g_rect(bx, top, span, 3, RGB(56, 34, 34));                  /* the cornice */
        g_rect(bx, top + 3, span, 1, RGB(150, 96, 74));
        if (snow) { g_rect(bx, top - 2, span, 2, RGB(240, 244, 250)); g_rect(bx + 3, GROUND_Y - 11, 14, 1, RGB(240, 244, 250)); }
        g_rect(bx + span - 1, top, 1, ht, RGB(60, 36, 34));         /* the party wall */
        for (r = 0; r < 2; r++)
            for (c = 0; c < 3; c++) {
                uint32_t hw = g_hash(h + (uint32_t)(r * 3 + c));
                int on = (int)(hw & 3u) < 1 + lit && ((hw >> 4) + G.hits[PT_HATS]) % 7u;
                int32_t wx = bx + 6 + c * 12, wy = top + 8 + r * 10;
                if (c == 0) continue;                              /* the door's place */
                g_rect(wx - 1, wy - 1, 8, 1, RGB(170, 120, 90));   /* the lintel */
                g_rect(wx, wy, 6, 7, on ? (lit >= 2 ? RGB(255, 214, 120) : RGB(230, 160, 80)) : RGB(46, 34, 52));
                g_rect(wx + 2, wy, 1, 7, st);                      /* the sash */
            }
        /* the door and its stoop, down to the sidewalk */
        g_rect(bx + 5, GROUND_Y - 22, 8, 12, RGB(44, 26, 26));
        g_rect(bx + 3, GROUND_Y - 10, 14, 3, RGB(130, 86, 70));
        g_rect(bx + 3, GROUND_Y - 7, 18, 3, RGB(118, 76, 62));
        g_rect(bx + 3, GROUND_Y - 4, 22, 4, RGB(106, 68, 56));
        if (G.scene == 2 && (h >> 12 & 1u)) {                      /* the building site: scaffolding and a fence */
            for (c = 2; c < span; c += 14) g_rect(bx + c, top - 6, 2, ht + 6, RGB(150, 150, 160));
            for (r = top - 2; r < GROUND_Y - 18; r += 11) {
                g_rect(bx, r, span, 2, RGB(176, 130, 70));
                for (c = (r >> 1 & 2); c < span; c += 4) g_rect(bx + c, r + 3, 2, 1, RGB(240, 120, 30));   /* the netting */
            }
            g_rect(bx - 2, GROUND_Y - 18, span + 2, 18, RGB(40, 84, 160));             /* the plywood fence */
            g_rect(bx + 10, GROUND_Y - 14, 12, 8, RGB(240, 230, 210));                  /* a notice on it */
            g_rect(bx + 12, GROUND_Y - 12, 8, 1, RGB(120, 120, 130));
            g_rect(bx + 12, GROUND_Y - 9, 6, 1, RGB(120, 120, 130));
        } else if (h >> 9 & 1u) {                                  /* a street lamp */
            int32_t lx = bx + 34;
            g_rect(lx, GROUND_Y - 30, 2, 30, RGB(34, 40, 36));
            g_rect(lx - 2, GROUND_Y - 34, 6, 4, lit >= 1 ? RGB(255, 236, 160) : RGB(170, 150, 100));
            if (snow) g_rect(lx - 2, GROUND_Y - 35, 6, 1, RGB(240, 244, 250));
            if (G.night) {                         /* night: the lamp's light, dithered, round its head */
                int k;
                for (k = 0; k < 8; k++) g_rect(lx - 6 + (k & 3) * 4 + (k >> 2) * 2, GROUND_Y - 36 + (k >> 2) * 8, 1, 1, RGB(255, 236, 160));
            }
        }
    }
}

static void g_ground(void)
{
    int32_t off = (int32_t)G.scroll, x;
    int sc = G.scene;
    uint16_t walk = sc == 3 ? RGB(150, 104, 62) : sc == 1 ? RGB(80, 76, 92) : sc == SC_SUBWAY ? RGB(150, 146, 140) : G_WALK;
    uint16_t seam = sc == 3 ? RGB(104, 70, 40) : sc == 1 ? RGB(62, 58, 72) : sc == SC_SUBWAY ? RGB(118, 114, 110) : G_WALK2;
    if (WX_RAINS(G.wx) && G.wx_t > 30)            /* rain: the sidewalk wet and dark */
        walk = (uint16_t)(((walk >> 11 & 31) * 3 / 4) << 11 | ((walk >> 6 & 31) * 3 / 4) << 6 | ((walk & 31) * 4 / 5));
    g_rect(-8, GROUND_Y, 260, 12, walk);
    g_rect(-8, GROUND_Y, 260, 1, G.kick_glow ? RGB(255, 210, 140) : seam);
    if (sc == 3) for (x = -(off % 6) - 6; x < 252; x += 6) g_rect(x, GROUND_Y + 1, 1, 11, seam);   /* the planks */
    else for (x = -(off % 20) - 20; x < 252; x += 20) g_rect(x, GROUND_Y + 1, 1, 11, seam);       /* the slabs */
    if (sc == SC_SUBWAY) {                                         /* the platform's edge, and the track below it */
        g_rect(-8, GROUND_Y + 9, 260, 3, G.kick_glow ? RGB(255, 236, 120) : RGB(236, 196, 40));
        g_rect(-8, GROUND_Y + 12, 260, 2, RGB(40, 38, 40));
        g_rect(-8, GROUND_Y + 14, 260, 20, RGB(70, 62, 58));                 /* the ballast */
        for (x = -((off * 3 / 2) % 10) - 10; x < 252; x += 10) g_rect(x, GROUND_Y + 16, 4, 4, RGB(58, 40, 32));   /* ties */
        g_rect(-8, GROUND_Y + 15, 260, 1, RGB(190, 190, 200));               /* the rails */
        g_rect(-8, GROUND_Y + 19, 260, 1, RGB(190, 190, 200));
    } else {
        g_rect(-8, GROUND_Y + 12, 260, 2, G.kick_glow ? RGB(255, 220, 160) : G_CURB);
        g_rect(-8, GROUND_Y + 14, 260, 6, G_ROAD);
        for (x = -((off * 3 / 2) % 30) - 30; x < 252; x += 30) g_rect(x + 4, GROUND_Y + 18, 12, 1, G_LINE);   /* the line */
    }
    if (WX_SNOWS(G.wx) && G.wx_t > 60) {          /* snow lying on the sidewalk and in the gutter, scuffed by the pack */
        g_rect(-8, GROUND_Y, 260, 2, RGB(240, 244, 250));
        for (x = -(off % 12) - 12; x < 252; x += 12) { g_rect(x, GROUND_Y + 2, 7, 1, RGB(222, 228, 238)); g_rect(x + 3, GROUND_Y + 11, 6, 1, RGB(240, 244, 250)); }
    }
    if (sc != SC_SUBWAY) {
        g_rect(-8, GROUND_Y + 19, 260, 1, G_ROAD2);
        g_rect(-8, GROUND_Y + 20, 260, 14, G_ROAD2);               /* the gutter, for the camera's shake */
    }
    if (sc == 2)                                                   /* the building site: cones on the curb */
        for (x = -(off % 70) - 70; x < 252; x += 70) {
            g_rect(x + 30, GROUND_Y + 5, 2, 2, RGB(255, 120, 30));
            g_rect(x + 29, GROUND_Y + 7, 4, 2, RGB(250, 250, 250));
            g_rect(x + 28, GROUND_Y + 9, 6, 2, RGB(255, 120, 30));
            g_rect(x + 27, GROUND_Y + 11, 8, 1, RGB(60, 60, 60));
        }
}

static void g_cat(int s, int32_t x, int32_t y, int fr)
{
    int k = CAT_SLOT[s][2];
    if (CAT_BIG(k)) g_spr(BIGCAT[fr], 10, x, y, 1, CAT_PAL[k], 0);
    else g_spr(CAT[fr], 7, x, y, 1, CAT_PAL[k], 0);
}
static void g_cats(int row, int dy)
{
    int s;
    for (s = 0; s < NCAT; s++) {
        int fr, bob, gone = G.cat_off[s] < -0.5f;
        if (CAT_SLOT[s][1] != row || (G.away >> s & 1u)) continue;
        fr = G.play_was ? ((G.frame + s + (gone ? (int)(G.n >> 1) : 0)) >> 1) & 1 : 1;   /* walking off: a quicker step */
        bob = G.play_was && ((G.frame + s) & 1) ? -1 : 0;
        g_cat(s, cat_x(s) + (int32_t)G.cat_off[s], cat_y(s) + dy + bob, fr);
    }
}

static void g_karen(int32_t x, int dy, int fr, int throwing)
{
    int bob = (fr & 1) ? -2 : 0;
    int32_t y = GROUND_Y + 6 - 32 + dy + bob;
    g_spr(KAREN_HEAD, 7, x, y, 2, KAREN_PAL, 0);
    g_spr(KAREN_COAT[throwing ? 1 : 0], 5, x, y + 14, 2, KAREN_PAL, 0);
    g_spr(KAREN_LEGS[fr], 4, x, GROUND_Y + 6 - 8 + dy, 2, KAREN_PAL, 0);
}

static void g_foe_draw(const gobj_t *o, int dy)
{
    int fr = (G.n >> 2) & 1;
    int32_t y = o->y + dy;
    uint16_t pal[10];
    int k;
    switch (o->sub) {
    case F_LANDLORD: memcpy(pal, LANDLORD_PAL, sizeof LANDLORD_PAL); k = 9; break;
    case F_BOSS1: memcpy(pal, LANDLORD_PAL, sizeof LANDLORD_PAL); k = 9;   /* the big landlord: a black suit, a gold tie */
        pal[3] = RGB(30, 30, 38); pal[5] = RGB(240, 190, 40); pal[6] = RGB(60, 40, 30); break;
    case F_DIGGER: memcpy(pal, DIGGER_PAL, sizeof DIGGER_PAL); k = 7; break;
    case F_BOSS2: memcpy(pal, DIGGER_PAL, sizeof DIGGER_PAL); k = 7;      /* the big digger: red */
        pal[2] = RGB(200, 46, 40); break;
    case F_CAR: pal[0] = 0; pal[1] = G_INK; pal[2] = CAR_BODY[o->c % 3u]; pal[3] = RGB(150, 200, 230);
        pal[4] = RGB(20, 18, 22); pal[5] = RGB(170, 170, 180); pal[6] = RGB(255, 240, 160); pal[7] = RGB(255, 60, 50);
        k = 8; break;
    case F_CATCALL: memcpy(pal, CATCALL_PAL, sizeof CATCALL_PAL); k = 9; break;
    case F_COOP: memcpy(pal, COOP_PAL, sizeof COOP_PAL); k = 9; break;
    default: memcpy(pal, CARRIAGE_PAL, sizeof CARRIAGE_PAL); k = 10; break;
    }
    if (o->hurt >= 2) {                            /* hit: a white flash, two frames */
        int i;
        for (i = 1; i < k; i++) pal[i] = RGB(255, 255, 255);
    }
    switch (o->sub) {
    case F_LANDLORD: g_spr(LANDLORD[fr], 16, o->x, y, 2, pal, 0); break;
    case F_DIGGER: g_spr(DIGGER[fr], 10, o->x, y, 2, pal, 0); break;
    case F_CAR: g_spr(CAR[fr], 7, o->x, y, 2, pal, 0); break;
    case F_COOP: g_spr(COOP[fr], 9, o->x, y, 2, pal, 0); break;
    case F_CATCALL:
        g_spr(CATCALL[fr], 16, o->x, y, 2, pal, 1);   /* facing the pack */
        if ((G.n >> 3) & 1) {                      /* his whistle: a bubble with a heart in it, no words */
            g_rect(o->x - 10, y - 14, 15, 10, G_INK);
            g_rect(o->x - 9, y - 13, 13, 8, RGB(250, 250, 250));
            g_rect(o->x + 1, y - 5, 2, 3, RGB(250, 250, 250));
            g_spr(HEART, 4, o->x - 5, y - 11, 1, HEART_PAL, 0);
        }
        break;
    case F_CARRIAGE:
        g_spr(HORSE[fr], 11, o->x, STREET_Y - 22 + dy, 2, HORSE_PAL, 0);
        g_rect(o->x + 30, STREET_Y - 9 + dy, 8, 1, RGB(90, 60, 40));    /* the shafts */
        g_spr(CARRIAGE, 12, o->x + 36, y, 2, pal, 0);
        break;
    case F_BOSS1: case F_BOSS2: {
        int32_t w = FOE_W[o->sub];
        if (o->sub == F_BOSS1) g_spr(LANDLORD[fr], 16, o->x, y, 3, pal, 0);
        else g_spr(DIGGER[fr], 10, o->x, y, 3, pal, 0);
        g_rect(o->x - 1, y - 7, w + 2, 4, G_INK);                       /* its health */
        g_rect(o->x, y - 6, w * o->hp / FOE_HP[o->sub], 2, RGB(255, 60, 60));
        break;
    }
    }
}

static void g_objects(int dy, int front)
{
    int i;
    for (i = 0; i < NOBJ; i++) {
        const gobj_t *o = &G.o[i];
        int32_t y = o->y + dy;
        if (!o->kind) continue;
        if (!front) {                              /* behind Karen and the front row: the villains and the horse */
            if (o->kind == O_FOE) g_foe_draw(o, dy);
            else if (o->kind == O_HORSE)
                g_spr(HORSE[o->t > 90 || o->t < 30 ? (G.n >> 1) & 1 : (G.n >> 3) & 1], 11, o->x, y, 2, HORSE_PAL, 1);
            else if (o->kind == O_CHICKEN)         /* flapping in the air and running; still when it thanks them */
                g_spr(CHICKEN[o->vy || o->t > 90 || o->t < 70 ? (o->t >> 1) & 1 : 0], 5, o->x,
                      y - (!o->vy && o->t < 70 && ((o->t >> 2) & 1)), 2, CHICKEN_PAL, o->t > 90);
            continue;
        }
        switch (o->kind) {
        case O_CROI: g_spr(CROISSANT[(o->t >> 1) & 1], 4, o->x, y, 1, CROI_PAL, 0); break;
        case O_PIZZA: g_spr(PIZZA, 6, o->x, y, 1, PIZZA_PAL, (o->t >> 1) & 1); break;
        case O_RAT: {                              /* 0.3.5: twice the size, a lighter coat, an ink outline */
            g_rect(o->x + 3, y + 1, 18, 6, G_INK);  /* the outline: one dark block behind the body */
            g_spr(RAT[(o->t >> 1) & 1], 4, o->x, y, 2, RAT_PAL2, 0);
            break;
        }
        case O_PIGEON: g_spr(PIGEON[(o->t >> 1) & 1], 5, o->x, y, 1, PIGEON_PAL, 0); break;
        case O_POUNCE: g_cat(o->sub, o->x, y, 0); break;
        case O_HEART: g_spr(HEART, 4, o->x, y, 2, HEART_PAL, 0); break;
        case O_BOOM: {                             /* a cartoon blast: a flash, a ring of smoke, a star */
            int32_t r = 3 + o->t * (o->c ? 3 : 2), k;
            uint16_t c = o->t < 3 ? G_DUST1 : o->t < 7 ? G_DUST2 : G_DUST3;
            for (k = 0; k < 8; k++) {
                static const int8_t DX[8] = {10, 7, 0, -7, -10, -7, 0, 7}, DY[8] = {0, 7, 10, 7, 0, -7, -10, -7};
                int32_t px = o->x + DX[k] * r / 10, py = y + DY[k] * r / 10, s = o->t < 6 ? 4 : 2;
                g_rect(px - s / 2, py - s / 2, s, s, c);
            }
            if (o->c && o->t < 5) {                /* a big one: a fireball first */
                g_rect(o->x - 7, y - 5, 14, 10, RGB(255, 120, 40));
                g_rect(o->x - 5, y - 7, 10, 14, RGB(255, 120, 40));
                g_rect(o->x - 4, y - 4, 8, 8, RGB(255, 230, 120));
            } else if (o->t < 4) g_rect(o->x - 4, y - 4, 8, 8, G_DUST1);
            if (o->c && o->t < 8) g_rect(o->x - 1 + (o->t & 1) * 6, y - 6, 2, 2, G_SHOT);   /* a star in it */
            break;
        }
        case O_SLASH: {                            /* three claw marks, drawn in */
            int32_t len = o->t < 4 ? 4 + o->t * 3 : 13, k, j;
            uint16_t c = o->t < 6 ? RGB(255, 255, 255) : RGB(255, 120, 120);
            for (k = 0; k < 3; k++)
                for (j = 0; j < len; j++) g_rect(o->x + k * 4 + j / 2, y + j, 2, 1, c);
            break;
        }
        case O_SPARK:
            g_rect(o->x, y, 2, 2, o->c ? RGB(240, 240, 230) : o->t < 4 ? RGB(220, 210, 200) : G_DUST3);
            break;
        }
    }
}

/* a banner across the screen: flashes as it goes */
static void g_banner(const char *t, int32_t y, int sc, int left, uint16_t c)
{
    if (left > 6 || (left & 1)) px_text(120 - px_width(t, sc) / 2, y, t, sc, c, G_INK);
}

/* the weather, on the screen: rain in slanted streaks with splashes on the sidewalk, snow drifting down, lightning.
 * Every drop is where a hash of its number and the weather's clock puts it (nothing kept), so it costs no memory; it
 * comes in over the first second and a half and comes down harder with the hats (rain) or the pad (snow) and a fill */
static void g_weather(int32_t oy)
{
    int i, n;
    float amt;
    int32_t t = (int32_t)G.wclk;
    G.drops = 0;
    if (G.wx == WX_CLEAR) return;
    amt = viz_clampf((float)G.wx_t / 45.0f, 0.0f, 1.0f) * (0.35f + 0.65f * G.wx_e);
    if (WX_RAINS(G.wx)) {                         /* 0.3.5: rain and snow together on D: fewer of each */
        uint16_t c = G.scene == 2 && !G.night ? RGB(120, 136, 170) : RGB(150, 170, 214);
        n = (int)((G.wx == WX_MIX ? 30.0f : 52.0f) * amt);
        for (i = 0; i < n; i++) {
            uint32_t h = g_hash((uint32_t)i * 977u + 13u);
            int32_t sp = 9 + (int32_t)(h >> 8 & 3u), y = (int32_t)(((h >> 12) % 132u + (uint32_t)(t * sp)) % 132u) - 8;
            int32_t x = (int32_t)(h % 276u) - 12 - y / 4;
            if (y + 7 <= oy || y >= oy + 60) continue;
            if (G.wx == WX_MIX) g_rect(x, y, 1, 6, c);      /* with the snow: a plain streak (half the drawing) */
            else { g_rect(x, y, 1, 4, c); g_rect(x - 1, y + 4, 1, 3, c); }
            G.drops++;
        }
        g_scr = 0;                                 /* splashes on the sidewalk (in the scene: the camera's zoom) */
        for (i = 0; i < (int)(10.0f * amt); i++) {
            uint32_t h = g_hash((uint32_t)i * 7841u + 5u), ph = ((uint32_t)t + h) % 9u;
            int32_t sx = (int32_t)(h % 240u), sy = GROUND_Y + 1 + (int32_t)(h >> 8) % 10;
            if (ph < 2u) { g_rect(sx - 1 - (int32_t)ph, sy, 1, 1, c); g_rect(sx + 1 + (int32_t)ph, sy, 1, 1, c); g_rect(sx, sy - 1 - (int32_t)ph, 1, 1, c); }
        }
        g_scr = 1;
        if (G.bolt_t >= 2) {                       /* the bolt: down from the clouds in steps */
            int32_t x = G.bolt_x, y = 0;
            for (i = 0; i < 7; i++) {
                int32_t dx = (int32_t)(g_hash((uint32_t)G.bolt_x + (uint32_t)i) % 7u) - 3;
                g_rect(x, y, 2, 9, RGB(255, 255, 240));
                g_rect(x + (dx < 0 ? dx : 0), y + 9, (dx < 0 ? -dx : dx) + 2, 2, RGB(255, 255, 240));
                x += dx; y += 11;
            }
        }
    }
    if (WX_SNOWS(G.wx)) {
        n = (int)((G.wx == WX_MIX ? 26.0f : 46.0f) * amt);
        for (i = 0; i < n; i++) {
            uint32_t h = g_hash((uint32_t)i * 2741u + 7u);
            int32_t sp = 2 + (int32_t)(h >> 8 & 3u), y = (int32_t)(((h >> 12) % 126u + (uint32_t)(t * sp / 3)) % 126u) - 4;
            int32_t x = (int32_t)(h % 250u) - 5 + SIN16[(uint32_t)(t / 4 + (int32_t)(h & 15u)) & 15u] * 3 / 100, s = 1 + (int32_t)(h >> 20 & 1u);
            if (y + s <= oy || y >= oy + 60) continue;
            g_rect(x, y, s, s, h & 4u ? RGB(250, 250, 255) : RGB(214, 220, 236));
            G.drops++;
        }
    }
}

/* 0.3.5: the BITS punch-in: green code raining down the screen over a scene turned green. Each column's head is
 * bright and its trail fades; low on the screen the glyphs stretch and drip, the longer the punch-in is held (the
 * melting). Nothing kept: a hash of the column and the clock puts every glyph */
static void g_code(int32_t oy)
{
    int col, j;
    int32_t melt = G.pi_t > 60 ? 30 : G.pi_t / 2;
    for (col = 0; col < 20; col++) {
        uint32_t h = g_hash((uint32_t)col * 6151u + 17u);
        int32_t sp = 2 + (int32_t)(h & 3u), len = 4 + (int32_t)(h >> 4 & 3u) + (int32_t)(h >> 8 & 1u) * 3;
        int32_t head = (int32_t)(((h >> 12) % 200u + G.n * (uint32_t)sp) % (uint32_t)(130 + len * 9)) - 8;
        int32_t x = col * 12 + 2 + (int32_t)(h >> 20 & 3u);
        for (j = 0; j < len; j++) {
            int32_t gy = head - j * 9, gh = 6, low = gy - 64;
            uint32_t gl = g_hash(h + (uint32_t)j * 31u + ((G.n + (uint32_t)j) >> 3));
            uint16_t c;
            if (gy > 124 || gy < -8) continue;
            if (low > 0) gh += low * melt / 60;    /* melting: stretched low down */
            if (gy + gh <= oy || gy >= oy + 60) continue;
            c = j == 0 ? RGB(220, 255, 220) : j < 3 ? RGB(80, 250, 120)
              : (uint16_t)(((uint32_t)(len - j) * 24u / (uint32_t)len + 6u) << 6);
            /* a glyph: a stroke and a bar, placed by its hash */
            g_rect(x + (int32_t)(gl & 3u), gy, 2 + (int32_t)(gl >> 5 & 1u), gh, c);
            if (j < 3) g_rect(x + (int32_t)(gl >> 2 & 1u) * 3, gy + (int32_t)(gl >> 3 & 3u) * (gh / 4 + 1), 5, 1, c);   /* its bar */
            if (j == 0 && low > 0 && melt && (col & 1)) g_rect(x + 1, gy + gh, 1, low * melt / 30, RGB(60, 200, 90));   /* a drip */
            G.code++;
        }
    }
}

/* the whole scene, into the band whose top is screen row oy (0 or 60) */
static void game_draw(int32_t oy)
{
    int pw = G.pw, dy = 0;
    int32_t pc = (int32_t)G.cam_x;
    g_oy = oy;
    /* the camera: zoomed in, its foot on the street; the shake on top */
    cam_Z = (int32_t)(G.cam_z * 256.0f);
    if (cam_Z < 256) cam_Z = 256;
    cam_X = (int32_t)(G.cam_x * 256.0f);
    cam_Y = (122 << 8) - (int32_t)((120 << 16) / cam_Z);
    cam_sx = cam_sy = 0;
    if (G.shake_t) {
        int a = G.shake_amp;
        cam_sy = (G.shake_t & 1) ? a : -(a + 1) / 2;
        if (G.shake_x) cam_sx = (G.shake_t & 2) ? a / 2 : -(a / 2);
    }
    g_scr = 0;
    g_pix = pw == PW_PIXEL ? 4 : 0;
    g_tint = (uint8_t)(pw == PW_TAPE ? 1 : pw == PW_FREEZE ? 2 : pw == PW_FILM ? 3 : pw == PW_MURK ? 4 : pw == PW_BRIGHT ? 5
                     : pw == PW_CODE ? 6 : 0);
    g_wave = (uint8_t)(pw == PW_WAVE ? (G.n & 15u) | 16u : 0);
    if (pw == PW_JUMP) dy = -(SIN16[(G.n << 1) & 15] > 0 ? SIN16[(G.n << 1) & 15] : -SIN16[(G.n << 1) & 15]) / 12;   /* the pack hops */
    g_sky(pc);
    g_dark = G.night;                              /* the night darkens the street, not the pack */
    g_far(pc);
    g_mid(pc);
    g_ground();
    g_dark = 0;
    g_cats(0, dy);
    g_objects(0, 0);
    g_karen(KAREN_X, dy, G.frame, G.flash > 0 || pw == PW_THROW);
    g_cats(1, dy);
    g_objects(0, 1);
    if (G.power_t) {                               /* a power-up: stars burst around Karen */
        int k, r = 4 + (14 - G.power_t) * 2;
        for (k = 0; k < 8; k++)
            g_rect(KAREN_X + 11 + SIN16[k * 2] * r / 100, GROUND_Y - 18 + SIN16[(k * 2 + 4) & 15] * r / 100, 2, 2,
                   k & 1 ? G_SHOT : RGB(120, 240, 255));
    }
    /* straight onto the screen from here */
    g_scr = 1; g_pix = 0; g_tint = 0; g_wave = 0;
    g_weather(oy);
    if (!oy) G.code = 0;
    if (pw == PW_CODE) g_code(oy);
    if (pw == PW_FOG) {                            /* the wash: a fog drifting through */
        int32_t y, x, d = (int32_t)(G.n & 7u);
        for (y = oy + (int32_t)(G.n >> 2 & 3u); y < oy + 60; y += 5)
            for (x = -8 + ((y >> 2 & 1) ? 4 : 0) + d; x < 240; x += 8) g_rect(x, y, 4, 1, RGB(214, 206, 236));
    }
    if (pw == PW_FILM && (G.n % 9u) < 2u) g_rect(40 + (int32_t)(G.n * 37u % 160u), oy, 1, 60, RGB(250, 240, 210));   /* a scratch */
    if (G.down_t) g_banner("BOSS DOWN!", 30, 2, G.down_t, RGB(255, 230, 120));
    else if (G.stage_t) {                          /* the section's banner first, then the boss's */
        char t[10] = "BLOCK A";
        t[6] = (char)('A' + (G.stage & 3));
        g_banner(t, 26, 3, G.stage_t, G_TXT);
        {                                          /* the stage, and its weather: DUSK IN THE RAIN, BOARDWALK BY NIGHT */
            char b[48];
            const char *a = SCENE_NAME[G.scene % NSCENE], *wx = G.wx == WX_MIX ? (G.night ? " BY NIGHT IN RAIN AND SNOW"
                          : " IN RAIN AND SNOW") : G.night ? " BY NIGHT" : G.wx == WX_RAIN ? " IN THE RAIN"
                          : G.wx == WX_SNOW ? " IN THE SNOW" : "";
            int k = 0;
            while (*a && k < 46) b[k++] = *a++;
            while (*wx && k < 47) b[k++] = *wx++;
            b[k] = 0;
            g_banner(b, 52, 1, G.stage_t, G_TXT2);
        }
    } else if (G.boss_t) g_banner("BOSS!", 28, 3, G.boss_t, RGB(255, 90, 80));
    else if (G.thanks_t) g_banner("THANK YOU!", 30, 2, G.thanks_t, RGB(255, 200, 220));
}

/* ------------------------------------------------------------ the opening --- */
#define INTRO_MS 2600u
#define INTRO_FRAME_MS 40u
static void intro_band(uint32_t ms, int32_t oy)
{
    float run = viz_clampf((float)ms / 1500.0f, 0.0f, 1.0f);
    int32_t rx = -40 + (int32_t)(run * (float)(KAREN_X + 40)), s;
    int fr;
    g_oy = oy;
    cam_X = cam_Y = 0; cam_Z = 256; cam_sx = cam_sy = 0;   /* the opening: the whole scene, no camera */
    g_scr = 0; g_pix = 0; g_tint = 0; g_wave = 0;
    G.scene = 0;
    G.scroll = (float)ms * 0.12f;
    fr = ms < 1500u ? (int)(ms / 70u) & 3 : 1;
    g_sky(0);
    g_far(0);
    g_mid(0);
    g_ground();
    for (s = 0; s < NCAT; s++) {                   /* the cats come in with her */
        int32_t cx = cat_x(s) - (int32_t)((1.0f - run) * 200.0f);
        g_cat(s, cx, cat_y(s) - (ms < 1500u && ((ms / 70u + (uint32_t)s) & 1) ? 1 : 0), ms < 1500u ? (int)((ms / 140u + (uint32_t)s) & 1) : 1);
        if (s == 8) g_karen(rx, 0, fr, 0);
    }
    if (ms > 600u) {
        int32_t ty = 12 - (ms < 900u ? (int32_t)(900u - ms) / 10 : 0);
        px_text(120 - px_width("PROTECTOR", 3) / 2, ty, "PROTECTOR", 3, G_TXT2, G_INK);
    }
    if (ms > 1500u && ((ms / 250u) & 1))
        px_text(120 - px_width("READY", 2) / 2, 40, "READY", 2, G_TXT, G_INK);
}
static void intro_draw(uint32_t ms)
{
    int b;
    for (b = 0; b < 2; b++) {
        cv_begin(240, 60, G_SKY0);
        intro_band(ms, b * 60);
        cv_blit(0, (uint32_t)b * 60u);
    }
    for (b = 2; b < 4; b++) {                      /* the panel under it: the name of the game */
        cv_begin(240, 60, RGB(14, 12, 20));
        if (b == 2) {
            const char *s = "AN EIGHT-PART GROOVEBOX";
            cv_text(120 - text_w(&FONT_XS, s) / 2, 18, &FONT_XS, s, RGB(150, 140, 160));
        } else {
            const char *s = ms > 1500u ? "PRESS PLAY" : "";
            cv_text(120 - text_w(&FONT_B, s) / 2, 6, &FONT_B, s, G_TXT2);
        }
        cv_blit(0, (uint32_t)b * 60u);
    }
}
