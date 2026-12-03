// Exact FM-1+VA 102 layout. Read the firmware's list model and confirm
// it is the one currently on the LCD before sending native encoder input.
use fm1_soc::Action;

const TITLE: u32 = 0x6a780;
const CURSOR: u32 = 0x6a51c;
const TOP: u32 = 0x6a51d;
const ROW_NAME: u32 = 0x6a9a0;
const ROW_VALUE: u32 = 0x6aaa0;
const ROW_STRIDE: u32 = 0x540;
const NAMES: [&[u8]; 7] = [
    b"Filter", b"Reverb", b"Delay", b"Distortion", b"Bitcrush", b"Chorus", b"Phaser",
];
const LABEL_MASKS: [u32; 7] = [
    0x0b34f7d4, 0x08a8efc4, 0x09664a38, 0xf35c2275, 0x5f99417d, 0x510b06d2, 0xa4294adb,
];
const TITLE_MASK: u32 = 0x1b25bee9;
const ON_MASK: u32 = 0x0136d1d4;
const OFF_MASK: u32 = 0x758c21bb;
const ON: u8 = 8;
const VALID: u32 = 1 << 31;

fn text(e: &super::Engine, address: u32, expected: &[u8]) -> bool {
    let ram = &e.m.soc.ram;
    expected.iter().enumerate().all(|(i, &byte)| ram.read8(address + i as u32) == byte)
        && ram.read8(address + expected.len() as u32) == 0
}

fn mask(lcd: &[u16], x: std::ops::Range<usize>, y: std::ops::Range<usize>, bg: u16) -> u32 {
    let mut hash = 2166136261u32;
    for y in y {
        for x in x.clone() {
            hash = (hash ^ u32::from(lcd[y * 240 + x] != bg)).wrapping_mul(16777619);
        }
    }
    hash
}

fn model(e: &super::Engine) -> Option<(usize, usize)> {
    if !e.baud_girl || e.m.soc.periph.keys_down[..14].iter().any(|&held| held) {
        return None;
    }
    let ram = &e.m.soc.ram;
    if !text(e, TITLE, b"Effects") {
        return None;
    }
    let cursor = usize::from(ram.read8(CURSOR));
    let top = usize::from(ram.read8(TOP));
    (top <= 2 && (top..top + 5).contains(&cursor)).then_some((cursor, top))
}

fn visible_row(e: &super::Engine, row: usize) -> Option<u8> {
    let at = row as u32 * ROW_STRIDE;
    let effect = NAMES.iter().position(|name| text(e, ROW_NAME + at, name))?;
    let on = text(e, ROW_VALUE + at, b"On");
    if !on && !text(e, ROW_VALUE + at, b"Off") {
        return None;
    }
    let lcd = &e.m.soc.lcd.fb;
    let y = 40 + 40 * row;
    let bg = lcd[y * 240 + 160];
    if mask(lcd, 5..150, y..y + 40, bg) != LABEL_MASKS[effect]
        || mask(lcd, 180..219, y..y + 40, bg) != if on { ON_MASK } else { OFF_MASK }
    {
        return None;
    }
    Some(effect as u8 | if on { ON } else { 0 })
}

fn cursor_drawn(e: &super::Engine, row: usize) -> bool {
    let lcd = &e.m.soc.lcd.fb;
    (0..5).all(|i| {
        let y = 56 + 40 * i;
        (lcd[y * 240] != lcd[y * 240 + 160]) == (i == row)
    })
}

pub fn view(e: &super::Engine) -> u32 {
    let Some((cursor, top)) = model(e) else { return 0 };
    let lcd = &e.m.soc.lcd.fb;
    if mask(lcd, 0..92, 0..40, lcd[239]) != TITLE_MASK || !cursor_drawn(e, cursor - top) {
        return 0;
    }
    let mut packed = VALID | cursor as u32 | ((top as u32) << 3);
    for row in 0..5 {
        let Some(effect) = visible_row(e, row) else { return 0 };
        packed |= u32::from(effect) << (5 + 4 * row);
    }
    packed
}

pub struct Click {
    target: usize,
    effect: u8,
    attempts: u8,
    retry_at: u64,
    deadline: u64,
    next_check: u64,
}

pub fn click(e: &mut super::Engine, rendered: u32, row: usize) -> bool {
    if rendered == 0 || row >= 5 || e.baud_fx_click.is_some() || view(e) != rendered {
        return false;
    }
    let cursor = (rendered & 7) as usize;
    let target = ((rendered >> 3) & 3) as usize + row;
    let effect = ((rendered >> (5 + 4 * row)) & 15) as u8;
    let periph = &mut e.m.soc.periph;
    if cursor != target {
        periph.apply(&Action::Enc { enc: 0, clicks: target as i32 - cursor as i32 });
    }
    e.baud_fx_click = Some(Click {
        target, effect, attempts: 0, retry_at: periph.cycles,
        deadline: periph.cycles + periph.hz * 3 / 4,
        next_check: periph.cycles,
    });
    true
}

pub fn advance(e: &mut super::Engine) {
    let Some(mut click) = e.baud_fx_click.take() else { return };
    let now = e.m.soc.periph.cycles;
    if now > click.deadline {
        return;
    }
    if now < click.next_check {
        e.baud_fx_click = Some(click);
        return;
    }
    let Some((cursor, top)) = model(e) else { return };
    if cursor == click.target && cursor_drawn(e, cursor - top) {
        match visible_row(e, cursor - top) {
            Some(effect) if click.attempts != 0 && effect == (click.effect ^ ON) => return,
            Some(effect) if effect == click.effect && click.attempts < 3 && now >= click.retry_at => {
                // ALGORITHM clockwise enables and counterclockwise disables.
                let clicks = if effect & ON == 0 { 1 } else { -1 };
                e.m.soc.periph.apply(&Action::Enc { enc: 1, clicks });
                // A detent can be missed by the stock matrix scanner. Retry only
                // if the same target still reports its original state.
                click.attempts += 1;
                click.retry_at = now + e.m.soc.periph.hz * 3 / 20;
            }
            Some(effect) if effect & !ON != click.effect & !ON => return,
            _ => {}
        }
    }
    click.next_check = now + e.m.soc.periph.hz / 500;
    e.baud_fx_click = Some(click);
}

const DETAIL_TITLES: [&[u8]; 7] = [
    b"Filter Settings", b"Reverb Settings", b"Delay Settings", b"Distortion Settings",
    b"Bitcrush Settings", b"Chorus Settings", b"Phaser Settings",
];

pub fn detail(e: &super::Engine) -> Option<usize> {
    if !e.baud_girl {
        return None;
    }
    DETAIL_TITLES.iter().position(|title| text(e, TITLE, title))
}

pub fn slider_selection(e: &super::Engine) -> u8 {
    let ram = &e.m.soc.ram;
    ram.read8(CURSOR).wrapping_sub(ram.read8(TOP))
}

pub fn slider_rail(e: &super::Engine, row: u8) -> bool {
    let lcd = &e.m.soc.lcd.fb;
    let y = 73 + 40 * usize::from(row);
    let bg = lcd[y * 240 + 4];
    [5, 100, 230].into_iter().all(|x| {
        let value = lcd[y * 240 + x];
        value != bg && value == lcd[(y + 1) * 240 + x] &&
            lcd[(y - 1) * 240 + x] == bg && lcd[(y + 2) * 240 + x] == bg
    }) && lcd[y * 240 + 231] == bg
}

pub fn slider_cursor_drawn(e: &super::Engine, row: u8) -> bool {
    cursor_drawn(e, row.into())
}

pub fn slider_view(e: &super::Engine) -> bool {
    let lcd = &e.m.soc.lcd.fb;
    let selected = slider_selection(e);
    // The display may lag the native row cursor by several slices.
    selected < 5 && lcd[239] != lcd[40 * 240 + 234] &&
        slider_cursor_drawn(e, selected) && (0..5).any(|row| slider_rail(e, row))
}

pub fn slider_token(e: &super::Engine) -> u16 {
    if !e.baud_girl { return 0; }
    let ram = &e.m.soc.ram;
    if ram.read8(TITLE) == 0 || slider_selection(e) >= 5 { return 0; }
    let title = (0..32).map(|i| ram.read8(TITLE + i)).take_while(|&b| b != 0);
    let first_row = (0..24).map(|i| ram.read8(ROW_NAME + i)).take_while(|&b| b != 0);
    title.chain(first_row).fold(1 + u16::from(ram.read8(TOP)), |h,b| {
        (h ^ u16::from(b)).wrapping_mul(403)
    }).max(1)
}

struct ParameterTurn {
    row: usize,
    clicks: i32,
    before: Option<u32>,
    attempts: u8,
    retry_at: u64,
    deadline: u64,
}

#[derive(Default)]
pub struct Edit {
    effect: Option<usize>,
    deltas: [i32; 3],
    active: Option<ParameterTurn>,
    next_check: u64,
}

pub fn knob(e: &mut super::Engine, knob: usize, clicks: i32) -> bool {
    let Some(effect) = detail(e) else { return false };
    if e.baud_fx_edit.effect != Some(effect) {
        e.baud_fx_edit = Edit { effect: Some(effect), ..Edit::default() };
    }
    let edit = &mut e.baud_fx_edit;
    edit.deltas[knob] = edit.deltas[knob].saturating_add(clicks).clamp(-128, 128);
    true
}

pub fn edit_active(e: &super::Engine) -> bool {
    let edit = &e.baud_fx_edit;
    edit.active.is_some() || edit.deltas != [0; 3]
}

fn parameter_value(e: &super::Engine, row: usize) -> u32 {
    let row = ROW_VALUE + row as u32 * ROW_STRIDE;
    (0..16).map(|i| e.m.soc.ram.read8(row + i)).take_while(|&byte| byte != 0)
        .fold(2166136261u32, |h, b| (h ^ u32::from(b)).wrapping_mul(16777619))
}

pub fn advance_edit(e: &mut super::Engine) {
    let now = e.m.soc.periph.cycles;
    if now < e.baud_fx_edit.next_check {
        return;
    }
    let mut edit = std::mem::take(&mut e.baud_fx_edit);
    if detail(e) != edit.effect {
        return;
    }
    let hz = e.m.soc.periph.hz;
    let mut turn = match edit.active.take() {
        Some(turn) => turn,
        None => {
            let Some(knob) = edit.deltas.iter().position(|&d| d != 0) else { return };
            ParameterTurn {
                row: 1 + knob + usize::from(edit.effect == Some(3)),
                clicks: std::mem::take(&mut edit.deltas[knob]),
                before: None,
                attempts: 0,
                retry_at: now,
                deadline: now + hz / 2,
            }
        }
    };
    let cursor = e.m.soc.ram.read8(CURSOR) as usize;
    let visible = cursor == turn.row && cursor_drawn(e, turn.row);
    if turn.before.is_some_and(|before| parameter_value(e, turn.row) != before) ||
        now >= turn.deadline {
        e.baud_fx_edit = edit;
        return;
    }
    if now >= turn.retry_at {
        if visible && turn.attempts < 2 {
            // Retry only before the native list reports any value change.
            turn.before = Some(parameter_value(e, turn.row));
            turn.attempts += 1;
            e.m.soc.periph.apply(&Action::Enc { enc: 1, clicks: turn.clicks });
            turn.retry_at = now + hz / 8;
        } else if cursor != turn.row && turn.before.is_none() {
            e.m.soc.periph.apply(&Action::Enc { enc: 0, clicks: turn.row as i32 - cursor as i32 });
            turn.retry_at = now + hz / 8;
        }
    }
    edit.next_check = now + hz / 500;
    edit.active = Some(turn);
    e.baud_fx_edit = edit;
}
