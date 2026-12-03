use fm1_soc::Action;
use super::{Engine, SLIDER_DETENTS_PER_SECOND};

pub struct Drag {
    track: u16,
    knob: u8,
    detents: i32,
    next: u64,
    delay_position: Option<i32>,
}

pub struct Profile {
    pub layout: u8,
    page_at: u32,
    first_page: u8,
    selected_at: u32,
    tracks: u8,
    footer: u32,
}

const FELUCCA: Profile = Profile {
    layout: 1, page_at: 0x17081, first_page: 6, selected_at: 0x15bfa, tracks: 4,
    footer: 0x6df7c772,
};
const SLOOP: Profile = Profile {
    layout: 2, page_at: 0x16091, first_page: 5, selected_at: 0x8765, tracks: 4,
    footer: 0x69eb7461,
};
const JANGADA: Profile = Profile {
    layout: 2, page_at: 0x198c1, first_page: 10, selected_at: 0x182e9, tracks: 4,
    footer: 0xa378e7a3,
};
const SKIFF: Profile = Profile {
    layout: 3, page_at: 0x1ca94, first_page: 6, selected_at: 0x1b254, tracks: 6,
    footer: 0xc7ec39f5,
};

const CLIPPER: Profile = Profile {
    layout: 2, page_at: 0x19611, first_page: 12, selected_at: 0, tracks: 1,
    footer: 0x1875ad74,
};
const DUNGEON: Profile = Profile {
    layout: 1, page_at: 0x12801, first_page: 6, selected_at: 0x110be, tracks: 4,
    footer: 0x29670881,
};
const BGIRL: Profile = Profile {
    layout: 5, page_at: 0x1aec1, first_page: 6, selected_at: 0x1978a, tracks: 6,
    footer: 0x9ff75322,
};
const GHOULBOX: Profile = Profile {
    layout: 1, page_at: 0x1c7d1, first_page: 6, selected_at: 0x1b3de, tracks: 4,
    footer: 0xe2775386,
};
const ZP12: Profile = Profile {
    layout: 4, page_at: 0x10872, first_page: 0, selected_at: 0x10874, tracks: 2, footer: 0,
};

pub fn profile(len: usize, fingerprint: impl Fn(u32) -> bool) -> Option<&'static Profile> {
    match len {
        610286 if fingerprint(1912491546) => Some(&FELUCCA),
        610286 if fingerprint(455328894) => Some(&BGIRL),
        610076 if fingerprint(646186864) => Some(&SLOOP),
        610133 if fingerprint(2483102952) => Some(&JANGADA),
        610429 if fingerprint(2767395301) => Some(&SKIFF),
        610105 if fingerprint(1712255208) => Some(&CLIPPER),
        610090 if fingerprint(726947695) => Some(&DUNGEON),
        610086 if fingerprint(2890899263) => Some(&GHOULBOX),
        612919 if fingerprint(1596357153) => Some(&ZP12),
        _ => None,
    }
}

fn context(e: &Engine) -> u16 {
    let Some(profile) = e.felucca_fx else { return 0 };
    let ram = &e.m.soc.ram;
    let selected = if profile.tracks == 1 { 0 } else { ram.read8(profile.selected_at) };
    let page = ram.read8(profile.page_at);
    if (profile.layout != 5 && page != profile.first_page) || selected >= profile.tracks ||
        (profile.layout == 4 && ram.read8(0x10875) != 0) ||
        e.m.soc.periph.keys_down[..14].iter().any(|&held| held)
    {
        return 0;
    }
    if (profile.page_at == FELUCCA.page_at && ram.read8(0x26e22) & 32 != 0) ||
        (profile.page_at == GHOULBOX.page_at && ram.read8(0x16936) & 32 != 0) ||
        (profile.page_at == DUNGEON.page_at && ram.read8(0x27a12) & 32 != 0) ||
        (profile.page_at == SKIFF.page_at && ram.read8(0x11b5e) & 32 != 0)
    {
        return 0; // The Large page uses ordinary knob cards in place of the FX faders.
    }
    if profile.layout == 5 {
        let large = if ram.read8(0x2f3d2) & 32 != 0 { 0x8000 } else { 0 };
        let view = if page == profile.first_page {
            1 + u16::from(selected)
        } else {
            7 + u16::from(page) * 6 + u16::from(selected)
        };
        return large | view;
    }
    u16::from(selected) + 1
}

fn bgirl_cap(e: &Engine, knob: u8) -> Option<usize> {
    let lcd = &e.m.soc.lcd.fb;
    let row_height = if e.m.soc.ram.read8(0x2f3d2) & 32 != 0 { 18 } else { 23 };
    let y = 59 + row_height * usize::from(knob);
    let pixel = |x, y| lcd[y * 240 + x];
    // The native LAB renderer draws an outlined 5-by-8 cap. Check the
    // complete outline and its interior rather than matching a theme color.
    (82..=216).find(|&x| {
        let ink = pixel(x, y - 3);
        ink != pixel(x + 2, y - 1) &&
            (0..5).all(|dx| pixel(x + dx, y - 3) == ink && pixel(x + dx, y + 4) == ink) &&
            (y - 2..y + 4).all(|row| pixel(x, row) == ink && pixel(x + 4, row) == ink)
    })
}

pub fn view(e: &Engine) -> u16 {
    let token = context(e);
    if token == 0 {
        return 0;
    }
    // Match the native FX footer's glyphs independently of theme color.
    let lcd = &e.m.soc.lcd.fb;
    let profile = e.felucca_fx.unwrap();
    if profile.layout == 5 {
        return if (0..4).any(|knob| bgirl_cap(e, knob).is_some()) { token } else { 0 };
    }
    if profile.layout == 4 {
        // The eight zp12 HOME rails have a fixed dark line above every cap.
        return if (0..8).all(|i| lcd[104 * 240 + 18 + 29 * i] == 0x0862) { token } else { 0 };
    }
    let (bg, rows, columns) = if profile.page_at == GHOULBOX.page_at {
        (lcd[218 * 240 + 236], 223..235, 187..235)
    } else {
        (lcd[239 * 240 + 239], 220..238, 190..240)
    };
    let mut mask = 2166136261u32;
    for y in rows {
        for x in columns.clone() {
            mask = (mask ^ u32::from(lcd[y * 240 + x] != bg)).wrapping_mul(16777619);
        }
    }
    if mask == profile.footer || (profile.page_at == SKIFF.page_at && mask == 0xd0d9c56f) { token } else { 0 }
}

pub fn drag(e: &mut Engine, token: u16, knob: u8, detents: i32) -> bool {
    if token == 0 || view(e) != token || knob >= 4 ||
        (e.felucca_fx.is_some_and(|p| p.layout == 5) && bgirl_cap(e, knob).is_none())
    {
        e.felucca_drag = None;
        return false;
    }
    if detents == 0 {
        return true;
    }
    let delay = e.felucca_fx.is_some_and(|p| p.layout == 5) && knob == 0 &&
        e.m.soc.ram.read8(BGIRL.page_at) == 14;
    let position = if delay { bgirl_cap(e, knob).map(|x| x as i32 - 82) } else { None };
    if e.felucca_drag.as_ref().is_some_and(|d| d.track != token || d.knob != knob) {
        e.felucca_drag = None;
    }
    let d = e.felucca_drag.get_or_insert(Drag {
        track: token, knob, detents: 0, next: e.m.soc.periph.cycles, delay_position: position,
    });
    if let Some(position) = &mut d.delay_position {
        *position = position.saturating_add(detents).clamp(0, 134);
        return true;
    }
    if d.detents.signum() != detents.signum() {
        d.detents = 0;
    }
    d.track = token;
    d.knob = knob;
    d.detents = d.detents.saturating_add(detents).clamp(-192, 192);
    true
}

pub fn advance(e: &mut Engine) {
    let Some(mut d) = e.felucca_drag.take() else { return };
    if context(e) != d.track {
        return;
    }
    if let Some(position) = d.delay_position {
        // LAB draws Delay Time in storage order, while the physical knob follows
        // duration order. Work toward the division at the drawn position.
        const ORDER: [i32; 13] = [9, 8, 7, 6, 12, 0, 10, 1, 11, 4, 2, 5, 3];
        if e.m.soc.periph.cycles >= d.next {
            let Some(cap) = bgirl_cap(e, d.knob) else { return };
            let current = ((cap as i32 - 82) * 12 + 67) / 134;
            let target = (position * 12 + 67) / 134;
            let rank = |x| ORDER.iter().position(|&value| value == x).unwrap_or(0) as i32;
            let direction = (rank(target) - rank(current)).signum();
            if direction == 0 { return; }
            let io = &mut e.m.soc.periph;
            io.apply(&Action::Enc { enc: 2, clicks: direction });
            d.next = io.cycles + io.hz / 20;
        }
        e.felucca_drag = Some(d);
        return;
    }
    let io = &mut e.m.soc.periph;
    if io.cycles >= d.next {
        let direction = d.detents.signum();
        io.apply(&Action::Enc { enc: 2 + d.knob, clicks: direction });
        d.detents -= direction;
        d.next = io.cycles + io.hz / SLIDER_DETENTS_PER_SECOND;
    }
    if d.detents != 0 {
        e.felucca_drag = Some(d);
    }
}
