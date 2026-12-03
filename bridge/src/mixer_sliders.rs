use super::{baud_fx, Engine, SLIDER_DETENTS_PER_SECOND};
use fm1_soc::Action;

const DUNGEON_MIXER_FOOTER: u32 = 0x2c38ccb1;
const BLACK_KEYS: [u8; 11] = [15, 17, 19, 22, 24, 27, 29, 31, 34, 36, 39];

#[derive(Clone, Copy)]
pub enum Mixer {
    Polly,
    X0x,
    Skiff,
    OberVave,
    Fm106,
    Tribe,
    MiniJu08,
    Baile,
    Bubba,
    Clatter,
    Melodee,
    Fm1Amy,
    Hera,
    Manifold,
    Hortator,
    Maku,
    Nebula,
    Prism,
    MutableDreams,
    Choppah,
    Felucca,
    Ghoulbox,
    April,
    Dungeon,
    SloopDx,
    BGirl,
}

pub struct Drag {
    page: u8,
    strip: u8,
    knob: u8,
    detents: i32,
    key: Option<u8>,
    next: u64,
    select_attempts: u8,
    select_encoder: Option<u8>,
    step_wait: Option<(u16, u64)>,
    modifier: Option<u8>,
    token: u16,
}

pub fn identify(len: usize, fingerprint: impl Fn(u32) -> bool) -> Option<Mixer> {
    match len {
        661268 if fingerprint(3917220472) => Some(Mixer::Polly),
        609682 if fingerprint(162496426) => Some(Mixer::X0x),
        610429 if fingerprint(2767395301) => Some(Mixer::Skiff),
        612223 if fingerprint(595871587) => Some(Mixer::OberVave),
        611486 if fingerprint(1038692685) => Some(Mixer::Fm106),
        609680 if fingerprint(395711161) => Some(Mixer::Tribe),
        610086 if fingerprint(918465383) => Some(Mixer::MiniJu08),
        699956 if fingerprint(0x3877cc2d) => Some(Mixer::Bubba),
        610280 if fingerprint(2122693999) => Some(Mixer::Baile),
        492084 if fingerprint(809506970) => Some(Mixer::Clatter),
        668948 if fingerprint(333661976) => Some(Mixer::Melodee),
        609684 if fingerprint(2341896975) => Some(Mixer::Fm1Amy),
        610110 if fingerprint(2915788852) => Some(Mixer::Hera),
        611496 if fingerprint(3496808177) => Some(Mixer::Manifold),
        609649 if fingerprint(1421552236) => Some(Mixer::Hortator),
        610086 if fingerprint(1534382318) => Some(Mixer::Maku),
        616003 if fingerprint(0x2a912d48) => Some(Mixer::Nebula),
        616003 if fingerprint(0x6bac05ca) => Some(Mixer::Prism),
        614944 if fingerprint(0x09776a50) => Some(Mixer::MutableDreams),
        616015 if fingerprint(0xe88fd3e4) => Some(Mixer::Choppah),
        610286 if fingerprint(1912491546) => Some(Mixer::Felucca),
        610086 if fingerprint(2890899263) => Some(Mixer::Ghoulbox),
        610147 if fingerprint(3541022952) => Some(Mixer::April),
        610090 if fingerprint(726947695) => Some(Mixer::Dungeon),
        610154 if fingerprint(3693755363) => Some(Mixer::SloopDx),
        610286 if fingerprint(455328894) => Some(Mixer::BGirl),
        _ => None,
    }
}

fn page(e: &Engine) -> u8 {
    if baud_fx::slider_token(e) != 0 { return 90; }
    let ram = &e.m.soc.ram;
    match e.mixer {
        Some(Mixer::Bubba) if bubba_mixer(e) => 99,
        Some(Mixer::Polly) => match ram.read8(0x18804) {
            10 => 6,
            11 => 7,
            _ => 0,
        },
        Some(Mixer::X0x) if ram.read8(0x9d00) == 4 => match ram.read8(0x9d19) {
            0 => 8,
            1 => 9,
            2 => 10,
            _ => 0,
        },
        Some(Mixer::Skiff) => match (ram.read8(0x1ca84), ram.read8(0x1b254)) {
            (31, _) if ram.read8(0x11b5e) & 32 != 0 => 48,
            (31, _) => 11,
            (19, track @ 0..=5) => 140 + track,
            (21, track @ 0..=5) => 146 + track,
            _ => 0,
        },
        Some(Mixer::OberVave) if ram.read8(0x198e4) == 19 && ram.read8(0x19a50) == 0 => 12,
        Some(Mixer::Melodee) => melodee_page(e),
        Some(Mixer::Fm1Amy) => {
            let current = ram.read8(0x11870);
            if current < 11 && current != 9 { 160 + current } else { 0 }
        }
        Some(Mixer::Manifold) => {
            const PAGES: [u8; 9] = [2, 4, 5, 25, 4, 7, 8, 4, 9];
            match ram.read8(0x1c3d0) {
                0 => 179,
                group @ 1..=9 => {
                    let index = usize::from(group - 1);
                    let sub = ram.read8(0x1c3d4 + u32::from(group) * 4);
                    if sub >= PAGES[index] || (group == 9 && matches!(sub, 2 | 3)) {
                        return 0;
                    }
                    180 + PAGES[..index].iter().sum::<u8>() + sub
                }
                _ => 0,
            }
        }
        Some(Mixer::Nebula) if ram.read8(0xff2c) == 2 && ram.read8(0xff99) == 0 => 32,
        Some(Mixer::Prism) if ram.read8(0xff2c) == 3 && ram.read8(0xff99) == 0 => 32,
        Some(Mixer::MutableDreams) => dream_page(e),
        Some(Mixer::Choppah) => choppah_page(e),
        Some(Mixer::BGirl) => {
            let large = u8::from(ram.read8(0x2f3d2) & 32 != 0);
            match ram.read8(0x1aec1) {
                48 => 91 + large * 2 + u8::from(ram.read8(0x1978a) >= 4),
                22 | 23 => 95 + large * 2 + (ram.read8(0x1aec1) - 22),
                _ => 0,
            }
        },
        Some(Mixer::SloopDx) if ram.read8(0x1a4d1) == 15 => 49,
        Some(Mixer::Dungeon) if ram.read8(0x12801) == 51 && ram.read8(0x27a12) & 32 != 0 => 47,
        Some(Mixer::April) => match ram.read8(0x1eae9) { p @ 5..=8 => 43 + p - 5, _ => 0 },
        Some(Mixer::Felucca) if ram.read8(0x17081) == 43 && ram.read8(0x26e22) & 32 != 0 => 41,
        Some(Mixer::Ghoulbox) if ram.read8(0x1c7d1) == 41 && ram.read8(0x16936) & 32 != 0 => 42,
        Some(Mixer::Maku) => match maku_context(e) { Some(0) => 18, Some(_) => 19, None => 0 },
        Some(Mixer::Hortator) if ram.read8(0x9179) == 1 && hortator_tracks(e) => 17,
        Some(Mixer::Hera) if ram.read8(0x144c4) == 6 => 16,
        Some(Mixer::Tribe) if ram.read8(0x101d0) == 6 => 13,
        Some(Mixer::Baile) if ram.read8(0x8014) == 4 => 14,
        Some(Mixer::Clatter) => {
            let voice = ram.read8(0x1fb00);
            if voice >= 7 { return 0; }
            match ram.read8(0x1fb01) {
                2 => 100 + voice,
                3 => 110 + voice,
                _ => 0,
            }
        }
        Some(Mixer::MiniJu08) => {
            let (group, lengths, address) = match ram.read8(0x8038) {
                1 => (0, &JU_PANEL[..], 0x8044),
                2 => (JU_PANEL.len(), &JU_PERF[..], 0x8048),
                _ => return 0,
            };
            let mut focus = ram.read8(address);
            for (section, &columns) in lengths.iter().enumerate() {
                if focus < columns {
                    let layer = ram.read8(0xc03a);
                    return if layer < 2 { (50 + group + section) as u8 + 20 * layer } else { 0 };
                }
                focus -= columns;
            }
            0
        }
        Some(Mixer::Fm106) => {
            let current = ram.read8(0x14e38);
            if current < 12 && !(current == 11 && (ram.read8(0x14e42) | ram.read8(0x14e43)) != 0) {
                20 + current
            } else {
                0
            }
        }
        _ => 0,
    }
}

fn glyph_mask(e: &Engine, bg: u16, rows: std::ops::Range<usize>, columns: std::ops::Range<usize>) -> u32 {
    let lcd = &e.m.soc.lcd.fb;
    let mut mask = 2166136261u32;
    for y in rows {
        for x in columns.clone() {
            mask = (mask ^ u32::from(lcd[y * 240 + x] != bg)).wrapping_mul(16777619);
        }
    }
    mask
}

const DREAM_PAGE: u32 = 0x12c50;
const DREAM_TRACK: u32 = 0x12c54;

fn dream_page(e: &Engine) -> u8 {
    let ram = &e.m.soc.ram;
    let native = ram.read8(DREAM_PAGE);
    if native >= 46 || ram.read8(DREAM_PAGE + 8) != 0xff {
        return 0;
    }
    let lcd = &e.m.soc.lcd.fb;
    let background = lcd[0];
    let inverse = if background == 0xffbe { 0xffff } else { 0 };
    if native == 12 && glyph_mask(e, background, 4..23, 8..69) == 0xc16931ca {
        // The last two columns have no faders in native four-track Kit mode.
        let last_stem = (77..117).all(|y| {
            matches!(lcd[y * 240 + 204] ^ inverse, 0x3165 | 0xcd12 | 0x39e8 | 0xe77d)
        });
        return if last_stem { 37 } else { 38 };
    }
    if native == 0 && ram.read8(0x12cd4) == 1 {
        if glyph_mask(e, background, 5..26, 8..92) != 0xf96049db {
            return 0;
        }
        let trailing_track = matches!(lcd[179 * 240 + 180] ^ inverse, 0x6c32 | 0xcd9b | 0x9d5f) &&
            matches!(lcd[207 * 240 + 180] ^ inverse, 0x6c32 | 0xcd12 | 0x9d5f);
        return if trailing_track { 35 } else { 36 };
    }
    if (0..4).any(|slot| dream_leaf(e, slot)) { 34 } else { 0 }
}

fn dream_layout(page: u8) -> bool {
    (34..=38).contains(&page)
}

fn dream_leaf(e: &Engine, slot: u8) -> bool {
    let x = usize::from(slot % 2) * 116 + 8;
    let y = usize::from(slot / 2) * 36 + 182;
    let lcd = &e.m.soc.lcd.fb;
    let inverse = if lcd[0] == 0xffbe { 0xffff } else { 0 };
    let end = lcd[y * 240 + x + 100] ^ inverse;
    // Numeric leaves end in an exposed rail or the cream-colored handle at maximum.
    matches!(end, 0x6c32 | 0xfffe)
}

fn choppah_page(e: &Engine) -> u8 {
    match glyph_mask(e, 0, 30..44, 24..106) {
        0x4307df00 => 39,
        0x5cbef135 => 40,
        _ => 0,
    }
}

fn maku_context(e: &Engine) -> Option<u8> {
    let ram = &e.m.soc.ram;
    if ram.read8(0x11d84) != 1 {
        return None;
    }
    let lcd = &e.m.soc.lcd.fb;
    let divider = lcd[50 * 240 + 119];
    if divider == lcd[0] ||
        ![12, 56, 105, 135, 196, 230].into_iter().all(|p| {
            lcd[119 * 240 + p] == divider && lcd[p * 240 + 119] == divider
        })
    {
        return None;
    }
    let title = glyph_mask(e, lcd[0], 4..20, 188..237);
    let held = &e.m.soc.periph.keys_down;
    let verb = ram.read8(0x11d8e);
    let layer = ram.read8(0x1a186);
    match (verb, layer, title) {
        (0, 0, 0x3f07b505) if !held[..14].iter().any(|&down| down) => Some(0),
        (1, 0, 0xd5c163fc) if held[2] => Some(1), // Sink
        (0, 8, 0x95cf0829) if held[11] => Some(2), // Tempo
        (0, 6, 0x4d2069b4) if held[10] => Some(3), // Key
        (4, 0, 0x049f6420) if held[7] => Some(4), // Scramble
        (5, 0, 0x2c684a6e) if held[3] => Some(5), // Cascade
        (6, 0, 0xd180aed0 | 0x9b041430) if held[12] => Some(6), // Drift
        (7, 0, 0xbc4078d0) if held[6] => Some(7), // Lift
        (8, 0, 0x46f8b1b1) if held[4] => Some(8), // Swell
        (9, 0, 0x0c604a87) if held[5] => Some(9), // Wobble
        _ => None,
    }
}

fn maku_layout(page: u8) -> bool {
    matches!(page, 18 | 19)
}

pub fn token(e: &Engine, page: u8) -> u16 {
    if page == 90 { return baud_fx::slider_token(e); }
    if (95..=98).contains(&page) { return 1 + u16::from(e.m.soc.ram.read8(0x1978a)); }
    if page == 49 {
        let ram = &e.m.soc.ram;
        return 1 + u16::from(ram.read8(DX_VOICE_GROUP)) * 192 +
            u16::from(ram.read8(DX_VOICE_OPERATOR)) * 32 +
            u16::from(ram.read8(DX_VOICE_FIRST_ROW));
    }
    if dream_layout(page) {
        let ram = &e.m.soc.ram;
        let native = u16::from(ram.read8(DREAM_PAGE));
        let track = u16::from(ram.read8(DREAM_TRACK));
        return 200 + native * 8 + track.min(5);
    }
    if !maku_layout(page) {
        return 1;
    }
    let lcd = &e.m.soc.lcd.fb;
    let track = (0..4).find(|&track| lcd[116 * 240 + 8 + 29 * track] != lcd[0]);
    100 + u16::from(maku_context(e).unwrap_or(0)) * 4 + track.unwrap_or(0) as u16
}

fn hortator_tracks(e: &Engine) -> bool {
    let lcd = &e.m.soc.lcd.fb;
    glyph_mask(e, lcd[17 * 240 + 1], 18..29, 6..232) == 0x8fedae10
}

fn hortator_rail(e: &Engine, strip: u8) -> bool {
    let lcd = &e.m.soc.lcd.fb;
    let y = 66 + usize::from(strip) * 14;
    let border = &lcd[y * 240 + 203..y * 240 + 237];
    border[0] != lcd[y * 240 + 202] && border.iter().all(|&p| p == border[0])
}

fn melodee_page(e: &Engine) -> u8 {
    let track = e.m.soc.ram.read8(0x1baef);
    if track >= 4 { return 0; }
    let lcd = &e.m.soc.lcd.fb;
    match glyph_mask(e, lcd[0], 3..28, 150..239) {
        0x0716a40f => 15,
        0x56bcb45d => 130 + 2 * track,
        0xd5b05db3 => 131 + 2 * track,
        0xd713614f => 152 + track,
        _ => 0,
    }
}

fn melodee_rack(page: u8) -> bool {
    (130..138).contains(&page)
}

fn melodee_row_picker(page: u8) -> bool {
    melodee_rack(page) || (152..156).contains(&page)
}

fn melodee_fx_rail(e: &Engine, row: u8) -> bool {
    let lcd = &e.m.soc.lcd.fb;
    let y = 111 + usize::from(row) * 39;
    [42, 75, 116].into_iter().all(|x| {
        let ink = lcd[y * 240 + x];
        ink != lcd[(y - 4) * 240 + x] &&
            ink == lcd[(y + 1) * 240 + x] && ink == lcd[(y + 2) * 240 + x]
    })
}

const JU_PANEL: [u8; 9] = [3, 5, 3, 5, 4, 4, 3, 6, 5];
const JU_PERF: [u8; 11] = [4, 3, 4, 2, 5, 5, 4, 3, 6, 4, 1];

fn ju08_section(page: u8) -> (u8, u8, u32) {
    let index = ((page - 50) % 20) as usize;
    let (table, section, focus) = if index < JU_PANEL.len() {
        (&JU_PANEL[..], index, 0x8044)
    } else {
        (&JU_PERF[..], index - JU_PANEL.len(), 0x8048)
    };
    (table[..section].iter().sum(), table[section], focus)
}

pub fn columns(page: u8) -> u8 {
    if (50..90).contains(&page) { ju08_section(page).1 } else { 0 }
}

fn ju08_cap(e: &Engine, page: u8, strip: u8) -> bool {
    let n = usize::from(columns(page));
    let strip = usize::from(strip);
    let x0 = strip * 240 / n;
    let x1 = (strip + 1) * 240 / n;
    let width = (x1 - x0 - 14).min(32);
    let x = x0 + (x1 - x0) / 2 - width / 2;
    let lcd = &e.m.soc.lcd.fb;
    (50..=170).any(|y| {
        let pixels = &lcd[y * 240 + x..y * 240 + x + width];
        matches!(pixels[0], 0xfe25 | 0xef18) && pixels.iter().all(|&p| p == pixels[0]) &&
            lcd[(y + 4) * 240 + x + width / 2] == 0x0841
    })
}

fn manifold_rail(e: &Engine, page: u8, slot: u8) -> bool {
    let lcd = &e.m.soc.lcd.fb;
    let slot = usize::from(slot);
    let (x, y, stride) = if page == 179 {
        (46 + slot % 2 * 120, 153 + slot / 2 * 16, 11)
    } else {
        (38, 60 + slot * 36, 30)
    };
    // The item renderer draws editable ranges as a three-pixel rail and
    // categorical or unavailable rows with a one-pixel separator instead.
    (0..6).all(|i| {
        let x = x + stride * i;
        let ink = lcd[y * 240 + x];
        ink != 0 && lcd[(y + 1) * 240 + x] == ink && lcd[(y + 2) * 240 + x] == ink &&
            lcd[(y - 1) * 240 + x] == 0 && lcd[(y + 3) * 240 + x] == 0
    })
}
fn bgirl_stage_rails(e: &Engine, page: u8) -> bool {
    let lcd = &e.m.soc.lcd.fb;
    let pan_y = if page >= 93 { 110 } else { 130 };
    (0..if page % 2 == 1 { 4 } else { 2 }).all(|strip| {
        let x = 8 + 56 * strip;
        let level = lcd[95 * 240 + x + 46];
        level == lcd[96 * 240 + x + 46] &&
            level != lcd[94 * 240 + x + 50] &&
            lcd[pan_y * 240 + x + 32] != lcd[pan_y * 240 + x + 50]
    })
}

fn bgirl_cut_rails(e: &Engine, page: u8) -> bool {
    let lcd = &e.m.soc.lcd.fb;
    let stride = if page >= 97 { 9 } else { 11 };
    (0..8).all(|lane| {
        let y = 57 + stride * lane;
        lcd[y * 240 + 171] == lcd[(y + 1) * 240 + 171] &&
            lcd[y * 240 + 171] != lcd[y * 240 + 175]
    })
}

const DX_VOICE_GROUP: u32 = 0x18148;
const DX_VOICE_OPERATOR: u32 = 0x1814a;
const DX_VOICE_SELECTION: u32 = 0x1814e;
const DX_VOICE_FIRST_ROW: u32 = 0x18150;

fn dx_voice_rail(e: &Engine, slot: u8) -> bool {
    let ram = &e.m.soc.ram;
    let row = ram.read8(DX_VOICE_FIRST_ROW).saturating_add(slot);
    let ranged = match ram.read8(DX_VOICE_GROUP) {
        // Algorithm opens a diagram on its first turn.
        0 => (3..=5).contains(&row),
        1 => (2..22).contains(&row),
        2 => row < 8,
        3 => row < 7,
        _ => false,
    };
    if !ranged { return false; }
    let lcd = &e.m.soc.lcd.fb;
    let y = 63 + usize::from(slot) * 30;
    let ink = lcd[y * 240 + 109];
    // Each editable range has a two-pixel trough which ends at x109.
    // This also rejects the Algorithm diagram and nearby action/name rows.
    ink == lcd[(y + 1) * 240 + 109] &&
        ink != lcd[(y - 1) * 240 + 109] &&
        ink != lcd[y * 240 + 110]
}

fn skiff_lanes(page: u8) -> bool {
    (140..152).contains(&page)
}

fn skiff_lane_control(e: &Engine, page: u8, lane: u8) -> bool {
    let lcd = &e.m.soc.lcd.fb;
    let left = 3 + usize::from(lane) * 29;
    let bottom = if page >= 146 { 157 } else { 178 };
    // Empty user-kit lanes draw just the four-pixel trough. Full lanes have
    // a wider capsule, torch or segmented column, including at minimum.
    (99..=bottom).any(|y| {
        [(8, 12), (8, 10), (9, 10), (11, 6)].into_iter().any(|(offset, width)| {
            let x = left + offset;
            let cap = &lcd[y * 240 + x..y * 240 + x + width];
            cap[0] != lcd[y * 240 + x - 1] && cap[0] != lcd[y * 240 + x + width] &&
                cap.iter().all(|&p| p == cap[0])
        })
    })
}

fn skiff_mixer_control(e: &Engine, strip: u8) -> bool {
    let lcd = &e.m.soc.lcd.fb;
    let left = 4 + usize::from(strip) * 39;
    let uniform = |y: usize, x: usize, width: usize| {
        let start = y * 240 + left + x;
        let ink = lcd[start];
        ink != lcd[start - 1] && ink != lcd[start + width] &&
            lcd[start..start + width].iter().all(|&p| p == ink)
    };
    // Capsule, torch and the two segmented themes share the same native LEVEL
    // control. Muted NEON and QUARK strips replace the fader with a badge.
    (126..=179).any(|y| uniform(y, 10, 12) || uniform(y, 13, 6)) ||
        (128..=175).filter(|&y| uniform(y, 8, 9) || uniform(y, 10, 14)).count() >= 9
}

fn tribe_cap(e: &Engine, strip: u8) -> bool {
    let x = 1 + 24 * usize::from(strip);
    let lcd = &e.m.soc.lcd.fb;
    (38..=128).any(|y| {
        lcd[y * 240 + x..y * 240 + x + 15].iter().all(|&p| p == 0xffff)
    })
}

// These masks are the firmware's SLOT_FADER columns, excluding switches.
fn fm106_faders(page: u8) -> u8 {
    const MASKS: [u8; 12] = [15, 13, 0, 15, 15, 3, 4, 8, 14, 14, 14, 15];
    MASKS[(page - 20) as usize]
}

fn fm106_cap(e: &Engine, page: u8, fader: u8) -> bool {
    if fm106_faders(page) & (1 << fader) == 0 {
        return false;
    }
    let lcd = &e.m.soc.lcd.fb;
    let x = 25 + 58 * usize::from(fader);
    let rows = if page == 31 { 200..225 } else { 92..122 };
    rows.into_iter().any(|y| {
        lcd[y * 240 + x..y * 240 + x + 18].iter().all(|&p| p == 0xf363)
    })
}

fn direct(page: u8) -> bool {
    matches!(page, 12 | 16 | 95..=98 | 18 | 19 | 20..=32 | 34 | 39 | 40 | 43..=46 | 100..=106 | 110..=116 | 160..=170 | 179..=247)
}

pub fn view(e: &Engine) -> u8 {
    let page = page(e);
    if page == 99 {
        let lcd = &e.m.soc.lcd.fb;
        return if lcd[25 * 240 + 2] == 0x079f { page } else { 0 };
    }
    if (34..=40).contains(&page) { return page; }
    if page == 49 {
        return if (0..6).any(|row| dx_voice_rail(e, row)) { page } else { 0 };
    }
    if page == 90 { return if baud_fx::slider_view(e) { page } else { 0 }; }
    if (91..=94).contains(&page) { return if bgirl_stage_rails(e, page) { page } else { 0 }; }
    if (95..=98).contains(&page) { return if bgirl_cut_rails(e, page) { page } else { 0 }; }
    if skiff_lanes(page) {
        return if (0..8).any(|lane| skiff_lane_control(e, page, lane)) { page } else { 0 };
    }
    if page == 48 {
        let lcd = &e.m.soc.lcd.fb;
        return if (0..6).all(|strip| {
            let x = 20 + 39 * strip;
            let ink = lcd[182 * 240 + x];
            ink != lcd[180 * 240 + x] && ink == lcd[183 * 240 + x] && ink == lcd[184 * 240 + x]
        }) { page } else { 0 };
    }
    if matches!(page, 41 | 42 | 47) {
        let lcd = &e.m.soc.lcd.fb;
        let expected = match page { 41 => 0x2c38ccb1, 42 => 0x10285e3b, _ => DUNGEON_MIXER_FOOTER };
        return if glyph_mask(e, lcd[239 * 240 + 239], 223..237, 161..238) == expected &&
            (0..4).all(|strip| {
                let x = 24 + 59 * strip;
                let ink = lcd[176 * 240 + x];
                ink == lcd[177 * 240 + x] && ink == lcd[178 * 240 + x] &&
                    ink != lcd[173 * 240 + x]
            }) { page } else { 0 };
    }
    if (43..=46).contains(&page) {
        const TABS: [u32; 4] = [0xe0c49a09, 0x3f699163, 0x861c5e13, 0xe1fa5cf1];
        let lcd = &e.m.soc.lcd.fb;
        return if glyph_mask(e, lcd[0], 20..47, 0..240) == TABS[usize::from(page - 43)] { page } else { 0 };
    }
    if page == 32 {
        let lcd = &e.m.soc.lcd.fb;
        let expected = if matches!(e.mixer, Some(Mixer::Prism)) { 0xc94afdae } else { 0x558c9029 };
        return if glyph_mask(e, lcd[107 * 240 + 44], 106..117, 7..202) == expected { page } else { 0 };
    }
    if (50..90).contains(&page) {
        return if (0..columns(page)).any(|strip| ju08_cap(e, page, strip)) { page } else { 0 };
    }
    if (179..=247).contains(&page) {
        return if (0..4).any(|slot| manifold_rail(e, page, slot)) { page } else { 0 };
    }
    if (160..=170).contains(&page) {
        let lcd = &e.m.soc.lcd.fb;
        let bg = lcd[97 * 240 + 2];
        let active = lcd[121 * 240 + 50] != bg && lcd[121 * 240 + 160] != bg;
        return if active { page } else { 0 };
    }
    if (17..=19).contains(&page) { return page; }
    if page == 15 || melodee_row_picker(page) {
        return page;
    }
    if page == 14 {
        let lcd = &e.m.soc.lcd.fb;
        let valid = (0..6).all(|strip| {
            let x = 5 + strip * 34;
            (36..=164).any(|y| lcd[y * 240 + x..y * 240 + x + 24].iter().all(|&p| p == 0xffff))
        });
        return if valid { page } else { 0 };
    }
    if page == 13 {
        return if (0..10).all(|strip| tribe_cap(e, strip)) { page } else { 0 };
    }
    if (20..=31).contains(&page) {
        return if (0..4).any(|fader| fm106_cap(e, page, fader)) { page } else { 0 };
    }
    let expected = match page {
        6 => 0xff396873,
        7 => 0x9e551ef3,
        8 => 0x63cfac75,
        9 => 0x97fb5237,
        10 => 0xc0d6a71b,
        11 => 0xf44a41b8,
        12 => 0x15d438fe,
        16 => 0xcddacd84,
        100..=106 => 0x9ab271a6,
        110..=116 => 0x655556c6,
        _ => return 0,
    };
    // Only act when the firmware state agrees with the painted mixer title.
    let lcd = &e.m.soc.lcd.fb;
    let (bg, rows, columns) = match page {
        11 => (lcd[239 * 240 + 239], 220..238, 190..240),
        12 => (lcd[45 * 240 + 68], 47..60, 66..174),
        16 => (lcd[20 * 240 + 5], 22..44, 5..69),
        100..=116 => (lcd[0], 2..19, 164..237),
        _ => (lcd[0], 2..19, 2..95),
    };
    let actual = glyph_mask(e, bg, rows, columns);
    if actual == expected || (page == 11 && actual == 0x678c54ad) { page } else { 0 }
}

// Exact Bubba host build's fm1_scan state. Its native panel loop consumes
// these signed scanner detents and performs normal edit and save handling.
const BUBBA_SCAN: u32 = 0x3809c;
const BUBBA_MAP: u32 = 0x02060a33;

pub fn bubba_encoder(e: &mut Engine, encoder: u8, detents: i32) -> bool {
    let ram = &mut e.m.soc.ram;
    if !matches!(e.mixer, Some(Mixer::Bubba)) || encoder >= 7 ||
        ram.read32(BUBBA_SCAN) != BUBBA_MAP || ram.read8(BUBBA_SCAN + 152) != 1 {
        return false;
    }
    let accumulator = BUBBA_SCAN + 154 + 2 * u32::from(encoder);
    let pending = i32::from(ram.read16(accumulator) as i16);
    let next = pending.saturating_sub(detents).clamp(i16::MIN.into(), i16::MAX.into());
    ram.write16(accumulator, next as u16);
    true
}

const BUBBA_VIEW: u32 = 0x33e50;
const BUBBA_TRACK: u32 = BUBBA_VIEW + 2;
const BUBBA_ORDER: [u8; 6] = [0, 2, 3, 5, 4, 1];

fn bubba_mixer(e: &Engine) -> bool {
    let ram = &e.m.soc.ram;
    ram.read32(BUBBA_SCAN) == BUBBA_MAP &&
        ram.read8(BUBBA_VIEW) == 1 && ram.read8(BUBBA_VIEW + 1) == 0 &&
        ram.read8(BUBBA_VIEW + 21) == 0
}

pub fn bubba_panel_ready(e: &mut Engine) -> bool {
    const READY: u32 = 0x5241434b;
    if e.bubba_boot_probe == Some(true) {
        return true;
    }
    let Some((address, count)) = e.factory_mailbox else { return false };
    let ram = &mut e.m.soc.ram;
    if !matches!(e.mixer, Some(Mixer::Bubba)) ||
        ram.read32(BUBBA_SCAN) != BUBBA_MAP ||
        ram.read8(BUBBA_VIEW) == 0 ||
        ram.read32(address) != READY {
        return false;
    }
    if e.bubba_boot_probe.is_none() {
        // A request above the factory range is acknowledged by the native
        // app loop without changing the song, track, or preset.
        ram.write32(address, count + 1);
        e.bubba_boot_probe = Some(false);
        false
    } else {
        e.bubba_boot_probe = Some(true);
        true
    }
}

pub fn bubba_fast_silence(e: &mut Engine) -> bool {
    const CONTEXT: u32 = 0x16124;
    const LIVE_HELD: u32 = CONTEXT + 0xb50;
    let ram = &e.m.soc.ram;
    if !matches!(e.mixer, Some(Mixer::Bubba)) ||
        ram.read32(CONTEXT + 8) != 0x01c15920 || ram.read8(CONTEXT + 0xb48) != 0 {
        e.bubba_note_wait = None;
        return false;
    }
    if let Some((track, note, deadline)) = e.bubba_note_wait {
        let offset = u32::from(track) * 16 + u32::from(note / 32) * 4;
        let hit = ram.read32(LIVE_HELD + offset) & (1 << (note % 32)) != 0;
        if hit || e.m.soc.periph.audio_frames_so_far() >= deadline {
            e.bubba_note_wait = None;
        }
    }
    true
}

pub fn bubba_track(e: &Engine) -> Option<u8> {
    let ram = &e.m.soc.ram;
    if !matches!(e.mixer, Some(Mixer::Bubba)) || ram.read32(BUBBA_SCAN) != BUBBA_MAP {
        return None;
    }
    let track = ram.read8(BUBBA_TRACK);
    (track < 6).then_some(track)
}

fn bubba_row(e: &Engine) -> u8 {
    // Display order is the firmware's BM_ORDER, independent of its
    // partially painted LCD cursor during a track selection.
    let track = e.m.soc.ram.read8(BUBBA_TRACK);
    BUBBA_ORDER.iter().position(|&slot| slot == track).map_or(u8::MAX, |row| row as u8)
}

fn selection(e: &Engine, page: u8) -> u8 {
    if page == 90 { return baud_fx::slider_selection(e); }
    if page == 99 { return bubba_row(e); }
    if page == 49 {
        let ram = &e.m.soc.ram;
        return ram.read8(DX_VOICE_SELECTION).wrapping_sub(ram.read8(DX_VOICE_FIRST_ROW));
    }
    if (50..90).contains(&page) {
        let (first, _, address) = ju08_section(page);
        return e.m.soc.ram.read8(address).wrapping_sub(first);
    }
    let address = match page {
        6 | 7 => 0x8ba0,
        8 => 0x9d34,
        9 => 0x9d03,
        10 => 0x9d04,
        11 | 48 => 0x1b254,
        140..=151 => 0x1ca93,
        13 => 0x101d1,
        14 => 0x1509f,
        15 => 0x1baef,
        17 => 0x917b,
        35..=38 => DREAM_TRACK,
        41 => 0x15bfa,
        42 => 0x1b3de,
        47 => 0x110be,
        91..=94 => return e.m.soc.ram.read8(0x1978a) % 4,
        130..=137 => 0x1ae66 + u32::from(page & 1),
        152..=155 => 0x1ae31,
        _ => return u8::MAX,
    };
    e.m.soc.ram.read8(address)
}

pub fn cancel(e: &mut Engine) {
    if let Some(d) = e.mixer_drag.take() {
        for id in [d.key, d.modifier].into_iter().flatten() {
            e.m.soc.periph.apply(&Action::Key { id, down: false });
        }
    }
}

pub fn drag(e: &mut Engine, current: u8, rendered_token: u16, strip: u8, knob: u8, detents: i32) -> bool {
    let (strips, knobs) = match current {
        6 | 7 => (10, 2),
        8 => (5, 1),
        9 | 10 => (11, 2),
        11 => (6, 1),
        12 | 20..=31 => (4, 1),
        13 => (10, 1),
        14 => (7, 4),
        15 | 130..=137 | 152..=155 => (4, 1),
        16 => (3, 1),
        17 => (8, 1),
        18 | 19 => (7, 1),
        32 => (5, 1),
        34 => (4, 1),
        35 => (6, 1),
        36 => (4, 1),
        37 | 38 => (if current == 37 { 6 } else { 4 }, 5),
        39 => (2, 1),
        40 => (1, 1),
        41..=47 => (4, 1),
        48 | 49 | 99 => (6, 1),
        90 => (5, 1),
        91 | 93 => (4, 3),
        92 | 94 => (2, 3),
        95..=98 => (4, 1),
        140..=145 => (8, 1),
        146..=151 => (8, 2),
        160..=165 | 179..=247 => (4, 1),
        166..=168 | 170 => (3, 1),
        100..=106 => (4, 1),
        110..=116 => (2, 1),
        50..=89 => (columns(current), 1),
        _ => return false,
    };
    let current_token = token(e, current);
    let tim_select = (current == 32 && strip == 4).then_some(3);
    let held_select = e.m.soc.periph.keys_down[3];
    if current == 32 && strip < 4 && (held_select || e.m.soc.ram.read8(0xff95) != 0) {
        cancel(e);
        return false;
    }
    let owned_modifier = e.mixer_drag.as_ref().and_then(|d| d.modifier);
    let april_rail = match current {
        44 => strip >= 1,
        45 => (1..3).contains(&strip),
        46 => strip < 2,
        _ => true,
    };
    let baud_drag_in_flight = current == 90 && detents != 0 && e.mixer_drag.as_ref()
        .is_some_and(|drag| drag.strip == strip && drag.token == rendered_token);
    let bubba_drag_in_flight = current == 99 && detents != 0 && page(e) == 99;
    if !april_rail || (!baud_drag_in_flight && !bubba_drag_in_flight && current != view(e)) || strip >= strips || knob >= knobs ||
        (maku_layout(current) && (detents == 0 || strip >= 4) && rendered_token != current_token) ||
        (dream_layout(current) && rendered_token / 8 != current_token / 8) ||
        (current == 34 && (rendered_token != current_token || !dream_leaf(e, strip))) ||
        (matches!(current, 37 | 38) && knob == 4 &&
            (rendered_token != current_token || !dream_leaf(e, strip))) ||
        (current == 17 && detents == 0 && !hortator_rail(e, strip)) ||
        (current == 14 && strip == 6 && knob != 3) ||
        (melodee_rack(current) && !melodee_fx_rail(e, strip)) ||
        (skiff_lanes(current) && !skiff_lane_control(e, current, strip)) ||
        (current == 11 && !skiff_mixer_control(e, strip)) ||
        (current == 49 && (rendered_token != current_token || !dx_voice_rail(e, strip))) ||
        (current == 90 && (rendered_token != current_token || (!baud_drag_in_flight && !baud_fx::slider_rail(e, strip)))) ||
        ((95..=98).contains(&current) && rendered_token != current_token) ||
        ((179..=247).contains(&current) && !manifold_rail(e, current, strip)) ||
        ((20..=31).contains(&current) && !fm106_cap(e, current, strip)) ||
        ((50..90).contains(&current) && !ju08_cap(e, current, strip)) ||
        (current != 19 && e.m.soc.periph.keys_down[..14].iter().enumerate()
            .any(|(id, &held)| held && owned_modifier != Some(id as u8) && tim_select != Some(id as u8)))
    {
        cancel(e);
        return false;
    }
    if detents == 0 {
        return true;
    }
    if e.mixer_drag.as_ref().is_some_and(|d| (d.page, d.strip, d.knob) != (current, strip, knob)) {
        cancel(e);
    }
    if let Some(d) = &mut e.mixer_drag {
        if d.detents.signum() != detents.signum() {
            d.detents = 0;
        }
        d.detents = d.detents.saturating_add(detents).clamp(-192, 192);
        return true;
    }
    let selected = selection(e, current);
    let dream_mixer_card = matches!(current, 37 | 38) && knob == 4;
    let select = !direct(current) && !dream_mixer_card && selected != strip;
    let io = &mut e.m.soc.periph;
    let ju08 = (50..90).contains(&current);
    let melodee_picker = melodee_row_picker(current);
    let lane = skiff_lanes(current);
    let select_encoder = match current {
        11 | 14 | 15 | 41 | 42 | 47 | 48 | 91..=94 => Some(1),
        17 => Some(2),
        49 | 90 | 99 => Some(0),
        35..=38 if !dream_mixer_card => Some(0),
        _ if ju08 || lane => Some(2),
        _ if melodee_picker => Some(3),
        _ => None,
    };
    if select_encoder.is_some() && selected >= strips {
        return false;
    }
    let key = (select && select_encoder.is_none()).then(|| BLACK_KEYS[strip as usize]);
    if let Some(id) = key {
        if io.keys_down[id as usize] {
            return false;
        }
        io.apply(&Action::Key { id, down: true });
    }
    let modifier = (current == 16 && strip == 2).then_some(7)
        .or(tim_select.filter(|_| !held_select && e.m.soc.ram.read8(0xff95) == 0));
    if let Some(id) = modifier {
        io.apply(&Action::Key { id, down: true });
    }
    e.mixer_drag = Some(Drag {
        page: current, strip, knob, detents: detents.clamp(-192, 192), key,
        next: io.cycles + if key.is_some() || modifier.is_some() { io.hz / 30 } else { 0 },
        select_attempts: 0,
        select_encoder,
        step_wait: None,
        modifier,
        token: current_token,
    });
    true
}

pub fn advance(e: &mut Engine) {
    let Some(mut d) = e.mixer_drag.take() else { return };
    let current = page(e);
    let selected = selection(e, current);
    let visible = (!(20..=31).contains(&d.page) || fm106_cap(e, d.page, d.strip)) &&
        (d.page != 49 || dx_voice_rail(e, d.strip)) &&
        (d.page != 90 || baud_fx::slider_rail(e, d.strip));
    // The physical Step and Root encoders wrap. Keep a mouse drag within the drawn endpoints.
    let ram = &e.m.soc.ram;
    let step = if d.page == 31 && d.strip == 0 {
        Some((ram.read16(0x14b40), ram.read16(0xe794).max(1)))
    } else if d.page == 19 && d.strip == 4 && (112..116).contains(&d.token) {
        Some((u16::from(ram.read8(0x11f31)), 12))
    } else {
        None
    };
    let step_boundary = step.is_some_and(|(cursor, length)| {
        (d.detents < 0 && cursor == 0) || (d.detents > 0 && cursor.saturating_add(1) >= length)
    });
    let active_token = token(e, current);
    let baud_cursor_ready = d.page != 90 || !visible || baud_fx::slider_cursor_drawn(e, d.strip);
    let io = &mut e.m.soc.periph;
    let dream_card = current == 34 || (matches!(current, 37 | 38) && d.knob == 4);
    if current != d.page || (dream_layout(current) && active_token / 8 != d.token / 8) ||
        ((dream_card || matches!(current, 49 | 90 | 95..=98)) && active_token != d.token) || (maku_layout(current) && d.strip >= 4 && d.token != active_token) {
        for id in [d.key, d.modifier].into_iter().flatten() {
            io.apply(&Action::Key { id, down: false });
        }
        return;
    }
    if let (Some((previous, deadline)), Some((cursor, _))) = (d.step_wait, step) {
        if previous == cursor {
            if io.cycles < deadline {
                e.mixer_drag = Some(d);
            }
            return;
        }
        d.step_wait = None;
    }
    if d.detents == 0 {
        if let Some(id) = d.modifier {
            if io.cycles < d.next {
                e.mixer_drag = Some(d);
            } else {
                io.apply(&Action::Key { id, down: false });
            }
        }
        return;
    }
    if io.cycles >= d.next {
        if let Some(id) = d.key.take() {
            io.apply(&Action::Key { id, down: false });
            d.next = io.cycles + io.hz / 30;
        } else if let Some(enc) = d.select_encoder.filter(|_| selected != d.strip && d.select_attempts < 18) {
            let clicks = if d.strip > selected { 1 } else { -1 };
            if d.page == 99 {
                // HOME SELECT only changes the focused track while PLAY/REC
                // is inactive. Resolve precisely the row that was clicked.
                e.m.soc.ram.write8(BUBBA_TRACK, BUBBA_ORDER[usize::from(d.strip)]);
            } else {
                io.apply(&Action::Enc { enc, clicks });
            }
            let io = &mut e.m.soc.periph;
            d.select_attempts += 1;
            // Mini-JU08 draws its panel in slices and can take more than one
            // display frame before it consumes another focus detent.
            d.next = io.cycles + io.hz / if (50..90).contains(&d.page) { 8 }
                else if d.page == 99 { 16 } else { 30 };
        } else if d.page == 90 && !baud_cursor_ready && d.select_attempts < 18 {
            d.select_attempts += 1;
            d.next = io.cycles + io.hz / 30;
        } else {
            if !baud_cursor_ready || (!direct(d.page) && !dream_card && selected != d.strip) || !visible || step_boundary {
                return;
            }
            let direction = d.detents.signum();
            let enc = if d.page == 16 { if d.strip == 0 { 4 } else { 5 } }
                      else if d.page == 32 && d.strip == 4 { 2 }
                      else if d.page == 39 && d.strip == 1 { 5 }
                      else if d.page == 99 { 2 }
                      else if dream_card { 2 + d.strip }
                      else if (35..=38).contains(&d.page) { 2 + d.knob }
                      else if maku_layout(d.page) && d.strip >= 4 { [0, 6, 1][(d.strip - 4) as usize] }
                      else if direct(d.page) { 2 + d.strip }
                      else if d.page == 17 || (50..90).contains(&d.page) { 3 }
                      else if matches!(d.page, 49 | 90) { 1 }
                      else if melodee_row_picker(d.page) { 5 }
                      else if skiff_lanes(d.page) { 3 + d.knob }
                      else { 2 + d.knob };
            let clicks = if d.page == 99 { d.detents.clamp(-4, 4) } else { direction };
            if d.page == 99 {
                if !bubba_encoder(e, enc, clicks) { return; }
            } else {
                io.apply(&Action::Enc { enc, clicks });
            }
            let io = &mut e.m.soc.periph;
            if let Some((cursor, _)) = step {
                // Firmware can consume several queued steps on one slow LCD
                // tick. Wait for the native cursor before sending the next.
                d.step_wait = Some((cursor, io.cycles + io.hz / 3));
            }
            d.detents -= clicks;
            d.next = io.cycles + io.hz / if d.detents == 0 && d.modifier.is_some() {
                20
            } else if d.page == 99 {
                25
            } else {
                SLIDER_DETENTS_PER_SECOND
            };
        }
    }
    if d.detents != 0 || d.step_wait.is_some() || d.modifier.is_some() {
        e.mixer_drag = Some(d);
    }
}
