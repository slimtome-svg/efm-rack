/* PROTECTOR's live view (0.3.5): what the FM-1 is doing, sent as words and numbers over USB MIDI, so a phone, an iPad
 * or a computer can draw it big. No pictures go out: the viewer draws its own screen from this. The FM-1 is the
 * only one that decides anything (a random roll, a villain), and it sends what came of it.
 *
 * Nothing is sent until a viewer asks (HELLO), and the sending stops 8 s after its last HELLO, at BYE, or when the
 * cable comes out. Everything here runs in the main loop, never in the sound's interrupt, and a frame goes out only
 * when the USB ring has room for it now and holds little else, so nothing here ever waits.
 *
 * The format, written out for the apps that read it: LIVE-VIEW.md (beside this file).
 * Framing (fm1-base's update framing, its own command byte): F0 pack7(00 59 70 len_lo len_hi 00 body.. ~sum8(body)) F7
 *
 * Copyright (C) Tim Cox. GPL-3.0-only (as the rest of PROTECTOR's own code). */

#define LIVE_CMD 0x70u
#define LIVE_PROTO 1u
#define LIVE_TIMEOUT_MS 8000u          /* no HELLO for this long: the viewer has gone */
#define LIVE_FULL_MS 2500u             /* everything again, this often (a message lost is mended within it) */
#define LIVE_SCAN_MS 20u               /* how often what is shown is looked at for changes */
#define LIVE_Q_MAX 160u                /* send only while the ring holds no more than this (the notes and the clock
                                        * over USB wait behind what is in it: at most about 3 ms) */
#define LIVE_BODY 200u

enum { LV_INFO = 0x10, LV_PAGE, LV_KNOB, LV_STATE, LV_MSG, LV_GAME, LV_PART, LV_POS, LV_NAMES };
enum { LQ_HELLO = 1, LQ_SNAP = 2, LQ_BYE = 0 };
#define NLK 12                         /* the page's 8 knobs, then EDIT's 4 */

static struct {
    uint8_t on, want_game, want_pos, info, names;
    uint32_t session, last_hello, full_t, scan_t;
    int8_t turned;                     /* the knob turned last (0..11), -1 */
    uint32_t turned_t;
    uint32_t h_page, h_knob[NLK], h_state, h_part[NPART], h_msg, h_pos;
    uint32_t bytes, frames, waits;     /* (for the measurements) */
    uint32_t us_max, us_sum, steps;
} lv;
static uint8_t lv_body[LIVE_BODY], lv_frame[LIVE_BODY * 8 / 7 + 24];
static uint32_t lv_n;

static void live_turn(int k) { lv.turned = (int8_t)k; lv.turned_t = plat_ms(); }

static uint32_t lv_hash(const uint8_t *p, uint32_t n)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h | 1u;                     /* (0: not sent yet) */
}
static void lv_b(int v) { if (lv_n < LIVE_BODY) lv_body[lv_n++] = (uint8_t)v; }
static void lv_s(const char *s)        /* a word: its letters, then a 0 */
{
    uint32_t i;
    for (i = 0; s && s[i] && i < 31u; i++) lv_b((uint8_t)s[i] < 0x80u ? s[i] : '?');
    lv_b(0);
}
/* the frame around lv_body: 00 59 70 len16 00 body ~sum, packed 7 bits at a time (LSB first) between F0 and F7 */
static uint32_t lv_pack(void)
{
    uint32_t acc = 0, i, o = 0, nb = 0, sum = 0, n = lv_n + 7u;
    for (i = 0; i < n; i++) {
        uint32_t b;
        if (i < 6u) b = i == 1 ? 0x59u : i == 2 ? LIVE_CMD : i == 3 ? (lv_n & 0xFFu) : i == 4 ? (lv_n >> 8) : 0u;
        else if (i < n - 1u) { b = lv_body[i - 6u]; sum += b; }
        else b = ~sum & 0xFFu;
        acc |= b << nb;
        nb += 8;
        while (nb >= 7) {
            if (!o) lv_frame[o++] = 0xF0;
            lv_frame[o++] = (uint8_t)(acc & 0x7Fu);
            acc >>= 7;
            nb -= 7;
        }
    }
    if (nb) lv_frame[o++] = (uint8_t)(acc & 0x7Fu);
    lv_frame[o++] = 0xF7;
    return o;
}
/* send lv_body if it changed since *h (h 0: always); 0: no room now (try again later, *h kept) */
static int lv_send(uint32_t *h)
{
    uint32_t nh = lv_hash(lv_body, lv_n), n, q;
    if (h && *h == nh) return 1;
    n = lv_pack();
    q = plat_sysex_queued();
    if (plat_sysex_room() < n || (q && q + n > LIVE_Q_MAX)) { lv.waits++; return 0; }
    if (plat_sysex_send(lv_frame, n) != 0) { lv.waits++; return 0; }
    if (h) *h = nh;
    lv.bytes += n;
    lv.frames++;
    return 1;
}

/* ------------------------------------------------------------ the messages --- */
static void lv_info(void)
{
    lv_n = 0;
    lv_b(LV_INFO); lv_b(LIVE_PROTO);
    lv_b(NPAGE); lv_b(NPART); lv_b(NSCENE);
    lv_s("PROTECTOR"); lv_s("0.3.5");
}
static void lv_names(int table)
{
    static const char *const FOE[NFOE_ALL] = {"LANDLORD", "DIGGER", "CAR", "CARRIAGE", "CATCALLER", "HEN TRUCK",
                                              "BIG LANDLORD", "BIG DIGGER"};
    static const char *const WX[4] = {"CLEAR", "RAIN", "SNOW", "RAIN AND SNOW"};
    static const char *const PW[PW_CODE + 1] = {"", "STUTTER", "TAPE STOP", "FREEZE", "REVERSE", "HALF TIME", "PIXELS",
                                                "FOG", "WAVES", "JUMP", "STOMP", "THROW", "MURK", "BRIGHT", "FILM",
                                                "CLOSE UP", "WIDE", "CODE RAIN"};
    int i, n = table == 0 ? NFOE_ALL : table == 1 ? NSCENE : table == 2 ? 4 : PW_CODE + 1;
    lv_n = 0;
    lv_b(LV_NAMES); lv_b(table); lv_b(n);
    for (i = 0; i < n; i++)
        lv_s(table == 0 ? FOE[i] : table == 1 ? SCENE_NAME[i] : table == 2 ? WX[i] : PW[i]);
}
static int lv_flags(void)
{
    return (knob_row2() ? 1 : 0) | ((ui.btn >> B_EDIT & 1u) ? 2 : 0) | (ui.sel_t ? 4 : 0) | (ui.saving ? 8 : 0)
           | (PAGES[ui.page].perform ? 16 : 0) | (ui.held_step >= 0 ? 32 : 0);
}
static void lv_page(void)
{
    lv_n = 0;
    lv_b(LV_PAGE); lv_b(ui.page); lv_b(ui.part); lv_b(lv_flags());
    lv_b(lv.turned >= 0 && plat_ms() - lv.turned_t < 900u ? lv.turned : 0x7F);
    lv_b(ui.held_step >= 0 ? ui.held_step : 0x7F);
    lv_s(PAGES[ui.page].title);
}
static void lv_knob(int k)
{
    char t[24];
    int pos = 0, fl = 0;
    const char *lbl;
    lv_n = 0;
    if (k >= 8) {                       /* EDIT held: the four knobs move everything at once */
        int v = *edit_knob(k - 8);
        edit_text(k - 8, t);
        lbl = EDIT_NAME[k - 8];
        pos = v + 64;
        fl = 1 | ((ui.btn >> B_EDIT & 1u) ? 4 : 0);
    } else {
        int s = PAGES[ui.page].k[k], lo, hi, v, lit = (k >= 4) == (knob_row2() != 0);
        if (!s) { lbl = ""; text_cpy(t, "-"); fl = 2; }
        else {
            lbl = slot_name(s);
            v = slot_get(s);
            slot_text(s, v, t);
            slot_range(s, &lo, &hi);
            pos = hi > lo ? (v - lo) * 127 / (hi - lo) : 0;
            fl = (slot_bip(s) ? 1 : 0) | (lit ? 4 : 0);
            {
                uint16_t c = slot_tint(s);
                if (c == P_B) fl |= 8;
                if (c == P_LOCK) fl |= 16;
            }
        }
    }
    if (lv.turned == k && plat_ms() - lv.turned_t < 900u) fl |= 32;
    lv_b(LV_KNOB); lv_b(k); lv_b(pos < 0 ? 0 : pos > 127 ? 127 : pos); lv_b(fl);
    lv_s(lbl); lv_s(t);
}
static void lv_state(void)
{
    char c[8];
    int bpm = eng_song.sg[SG_BPM], slot = cur_slot < 0 ? 0x7F : cur_slot;
    lv_n = 0;
    lv_b(LV_STATE);
    lv_b(playing() ? 1 : 0);
    lv_b(cur_sect());
    lv_b(eng_live.want_sect < 4 ? eng_live.want_sect : 0x7F);
    lv_b(eng_song.sg[SG_SCENE]); lv_b(eng_song.sg[SG_MORPH]);
    lv_b(bpm & 0xFF); lv_b(bpm >> 8); lv_b(eng_song.sg[SG_SPEED]);
    lv_b(eng_live.clock_in); lv_b(eng_live.clock_out);
    lv_b(eng_song.sg[SG_GENRE] % NGENRE);
    lv_b(song_dirty);
    lv_b(ui.shown_load);
    lv_b(G.scene % NSCENE); lv_b(G.wx); lv_b(G.night); lv_b(G.pw);
    lv_b(eng_live.pi); lv_b(ui.part);
    lv_b(slot & 0xFF); lv_b(slot >> 8 & 0xFF);
    lv_b(eng_live.song_mode);
    slot_code(cur_slot, c);
    lv_s(c); lv_s(eng_song.name); lv_s(GENRE_NAME[eng_song.sg[SG_GENRE] % NGENRE]);
    lv_s(eng_live.pi < NPI ? PI_NAME[eng_live.pi] : "");
    lv_s(SCENE_NAME[G.scene % NSCENE]);
}
static void lv_part(int p)
{
    int m = eng_live.mutes >> p & 1, fl = m | (ui.solo >> p & 1) << 1 | (ui.part == p) << 2 | (eng_song.mutes >> p & 1) << 3;
    lv_n = 0;
    lv_b(LV_PART); lv_b(p); lv_b(fl);
    lv_b(eng_song.pp[p][PP_MODEL] % NMODEL);
    lv_s(PART_NAME[p]); lv_s(MODEL_NAME[eng_song.pp[p][PP_MODEL] % NMODEL]);
}
static void lv_msg(void)
{
    uint32_t now = plat_ms(), left = ui.msg_until && ui.msg_until > now ? ui.msg_until - now : 0;
    lv_n = 0;
    lv_b(LV_MSG); lv_b(left ? 1 : 0);
    lv_s(left ? ui.msg[0] : ""); lv_s(left ? ui.msg[1] : "");
}
static void lv_pos(void)
{
    int b = (int)W.bar, s = (int)(W.beat * 4.0f);
    lv_n = 0;
    lv_b(LV_POS); lv_b(playing() ? 1 : 0); lv_b(b & 0x7F); lv_b(b >> 7 & 0x7F); lv_b(s < 0 ? 0 : s > 15 ? 15 : s);
    lv_b(W.sect & 3);
    for (s = 0; s < NPART; s++) lv_b(W.pos[s] < 0 ? 0x7F : W.pos[s]);   /* each part's step (its own length) */
}
static void lv_game(const gev_t *e, uint32_t now)
{
    uint32_t age = now - e->t;
    lv_n = 0;
    lv_b(LV_GAME); lv_b(e->ev); lv_b(e->kind); lv_b(e->x); lv_b(e->y); lv_b(e->hp); lv_b(e->id);
    lv_b(age > 65535u ? 0xFF : age & 0xFF); lv_b(age > 65535u ? 0xFF : age >> 8);
}

/* ----------------------------------------------------------- the requests --- */
/* a frame from USB (APP_SYSEX): the viewer's HELLO, SNAPSHOT or BYE; any other frame is not ours (0) */
int app_sysex(const uint8_t *p, uint32_t n)
{
    uint8_t u[24];
    uint32_t acc = 0, nb = 0, i, k = 0, len, sum = 0;
    if (n < 8u || n > 27u) return 0;
    for (i = 0; i < n && k < sizeof u; i++) {
        if (p[i] & 0x80u) return 0;
        acc |= (uint32_t)p[i] << nb;
        nb += 7;
        if (nb >= 8) { u[k++] = (uint8_t)acc; acc >>= 8; nb -= 8; }
    }
    if (k < 8u || u[0] != 0 || u[1] != 0x59u || u[2] != LIVE_CMD || u[5] != 0) return 0;
    len = u[3] | (uint32_t)u[4] << 8;
    if (len < 1u || 6u + len + 1u > k) return 0;
    for (i = 0; i < len; i++) sum += u[6 + i];
    if (u[6 + len] != (uint8_t)~sum) return 1;          /* ours, but damaged: dropped */
    switch (u[6]) {
    case LQ_HELLO: {
        uint8_t want = len > 2u ? u[8] : 3u;            /* (bit 0: the game's events, bit 1: the play position) */
        if (!lv.on || lv.session != plat_usb_session()) { lv.info = lv.names = 1; lv.full_t = 0; }
        lv.on = 1;
        lv.session = plat_usb_session();
        lv.last_hello = plat_ms();
        lv.want_game = want & 1u;
        lv.want_pos = want >> 1 & 1u;
        gev_on = lv.want_game;
        break;
    }
    case LQ_SNAP: if (lv.on) { lv.info = 1; lv.full_t = 0; } break;
    case LQ_BYE: lv.on = 0; gev_on = 0; break;
    default: break;
    }
    return 1;
}

/* ------------------------------------------------------------- each frame --- */
static void live_step(uint32_t now)
{
    uint32_t t0;
    int i, k;
    if (!lv.on) return;
    if (now - lv.last_hello > LIVE_TIMEOUT_MS || plat_usb_session() != lv.session) { lv.on = 0; gev_on = 0; return; }
    if (now - lv.scan_t < LIVE_SCAN_MS && !(lv.turned >= 0 && now - lv.turned_t < 5u)) return;
    lv.scan_t = now;
    t0 = plat_ticks24();
    if (lv.info) { lv_info(); if (!lv_send(0)) goto done; lv.info = 0; }
    while (lv.names) {                  /* the name lists, once a connection: tables 0..3, lv.names = next + 1 */
        lv_names(lv.names - 1);
        if (!lv_send(0)) goto done;
        lv.names = lv.names >= 4 ? 0 : (uint8_t)(lv.names + 1);
    }
    if (!lv.full_t || now - lv.full_t >= LIVE_FULL_MS) {   /* everything again: forget what was sent */
        lv.full_t = now;
        lv.h_page = lv.h_state = lv.h_msg = lv.h_pos = 0;
        memset(lv.h_knob, 0, sizeof lv.h_knob);
        memset(lv.h_part, 0, sizeof lv.h_part);
        if (lv.want_game)               /* the villains on the street now, as if they had just come */
            for (i = 0; i < NOBJ; i++)
                if (G.o[i].kind == O_FOE) g_ev(GE_HERE, G.o[i].sub, G.o[i].x, G.o[i].y, G.o[i].hp, i);
    }
    if (lv.turned >= 0) { lv_knob(lv.turned); if (!lv_send(&lv.h_knob[lv.turned])) goto done; }   /* the one turned, first */
    lv_page(); if (!lv_send(&lv.h_page)) goto done;
    for (k = 0; k < NLK; k++) { lv_knob(k); if (!lv_send(&lv.h_knob[k])) goto done; }
    lv_state(); if (!lv_send(&lv.h_state)) goto done;
    for (i = 0; i < NPART; i++) { lv_part(i); if (!lv_send(&lv.h_part[i])) goto done; }
    lv_msg(); if (!lv_send(&lv.h_msg)) goto done;
    if (lv.want_pos) { lv_pos(); if (!lv_send(&lv.h_pos)) goto done; }
    if (lv.want_game) {
        gev_t e;
        while (gev_n) {
            game_ev_peek(&e);
            lv_game(&e, now);
            if (!lv_send(0)) goto done;
            game_ev_get(&e);
        }
    }
    if (lv.turned >= 0 && now - lv.turned_t >= 900u) lv.turned = -1;   /* (its "just turned" mark sent off too) */
done:
    t0 = (plat_ticks24() - t0) / PLAT_TICKS_PER_US;
    if (t0 > lv.us_max) lv.us_max = t0;
    lv.us_sum += t0;
    lv.steps++;
}
