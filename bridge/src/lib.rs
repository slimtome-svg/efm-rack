mod baud_bank;
mod baud_fx;
mod felucca_fx;
mod mixer_sliders;
mod native_slots;
mod tim;
mod usb_input;
use fm1_soc::{
    machine::{Machine, Options},
    stock_from_package, Action, XIP_FLASH_OFFSET,
};
use std::{
    panic::{catch_unwind, AssertUnwindSafe},
    ptr, slice,
};

// A detent spans four 2 ms FM-1 quadrature states. Leave the last state
// in place before starting another so a reversal has no old input queued.
const SLIDER_DETENTS_PER_SECOND: u64 = 125;

// Each instance is owned by one emulator worker. No global instrument state.
pub struct Engine {
    m: Machine,
    baud_girl: bool,
    choral_root: bool,
    choppah: bool,
    felucca_fx: Option<&'static felucca_fx::Profile>,
    felucca_drag: Option<felucca_fx::Drag>,
    mixer: Option<mixer_sliders::Mixer>,
    mixer_drag: Option<mixer_sliders::Drag>,
    april_os: bool,
    baud_fx_click: Option<baud_fx::Click>,
    baud_fx_edit: baud_fx::Edit,
    clatter: bool,
    clatter_pending: Option<(u8,u16)>,
    factory_mailbox: Option<(u32, u32)>,
    bubba_boot_probe: Option<bool>,
    bubba_note_wait: Option<(u8, u8, u64)>,
    snapshot: Vec<u8>,
    usb_input: usb_input::MidiInput,
    tx: std::collections::VecDeque<Vec<u8>>,
}

#[no_mangle]
pub unsafe extern "C" fn fm_open(
    pkg: *const u8,
    len: usize,
    flash: *const u8,
    count: usize,
    mhz: u32,
) -> *mut Engine {
    catch_unwind(|| {
        let package = slice::from_raw_parts(pkg, len);
        let fingerprint = |expected| package.iter()
            .fold(2166136261u32, |h, &b| (h ^ u32::from(b)).wrapping_mul(16777619)) == expected;
        let zp12 = len == 612919 && fingerprint(1596357153);
        let choral_root = len == 676628 && fingerprint(1200866802);
        let choppah = len == 616015 && fingerprint(3901740004);
        let opts = Options {
            mhz: mhz.clamp(60, 320) as u64,
            jit: true,
            lcd_timed: true,
            sfc: zp12,
            ..Default::default()
        };
        let mut stock = stock_from_package(package, None).ok()?;
        // ChoralRoot puts its second resource region outside flash.bin.
        // The app checks its header against the app marker at boot.
        const CHORAL_RES2: std::ops::Range<usize> = 0xdc000..0xe0000;
        if choral_root {
            let resources = fm1_soc::fwsc::choral_root_res2(package)?;
            stock.flash[CHORAL_RES2].copy_from_slice(&resources);
        }
        if zp12 {
            // zp12 3.0's update writes a plain PCM kit inside the PRCT region.
            // Map it as stored, starting at ZK_LO from the firmware's flash layout.
            let kit = 0x1b000;
            let end = XIP_FLASH_OFFSET + stock.xip.len();
            stock.xip[kit - XIP_FLASH_OFFSET..].copy_from_slice(&stock.flash[kit..end]);
            stock.app_end = kit;
        }
        let mixer = mixer_sliders::identify(len, fingerprint);
        let mut m = Machine::from_stock(stock, &opts);
        if count != 0 {
            let records = slice::from_raw_parts(flash, count).chunks_exact(4100);
            if !records.remainder().is_empty() {
                return None;
            }
            let sectors: Vec<_> = records
                .map(|r| (u32::from_le_bytes(r[..4].try_into().unwrap()), &r[4..]))
                .filter(|(offset, _)| !choral_root || !CHORAL_RES2.contains(&(*offset as usize)))
                .filter(|(offset, _)| save_firmware_sector(mixer, *offset))
                .collect();
            m.restore_sectors(&sectors).ok()?;
        }
        Some(Box::into_raw(Box::new(Engine {
            m,
            baud_girl: len == 859700 && fingerprint(1289246039),
            choral_root,
            choppah,
            felucca_fx: felucca_fx::profile(len, fingerprint),
            felucca_drag: None,
            mixer,
            mixer_drag: None,
            april_os: len == 610147 && fingerprint(3541022952),
            baud_fx_click: None,
            baud_fx_edit: Default::default(),
            clatter: len == 492084 && fingerprint(809506970),
            clatter_pending: None,
            factory_mailbox: tim::mailbox(slice::from_raw_parts(pkg, len)),
            bubba_boot_probe: None,
            bubba_note_wait: None,
            snapshot: Vec::new(),
            usb_input: Default::default(),
            tx: Default::default(),
        })))
    })
    .ok()
    .flatten()
    .unwrap_or(ptr::null_mut())
}
#[no_mangle]
pub unsafe extern "C" fn fm_free(e: *mut Engine) {
    drop(Box::from_raw(e));
}

fn save_firmware_sector(profile: Option<mixer_sliders::Mixer>, offset: u32) -> bool {
    // Bubba reserves these sectors for physical-device startup diagnostics and
    // pending firmware updates. Replaying either can prevent USB enumeration.
    !matches!(profile, Some(mixer_sliders::Mixer::Bubba))
        || (offset != 0xbf000 && !(0xe0000..0xe5000).contains(&offset))
}
#[no_mangle]
pub unsafe extern "C" fn fm_midi(e: &mut Engine, status: u8, a: u8, c: u8) {
    for b in [status, a, c] {
        e.m.soc.periph.apply(&Action::Midi { b });
    }
}
// Advance one bounded slice. The audio pool remains valid until the next call.
#[no_mangle]
pub unsafe extern "C" fn fm_step(e: &mut Engine, out: *mut *const i16) -> i32 {
    catch_unwind(AssertUnwindSafe(|| {
        e.m.soc.periph.audio.clear();
        if e.m.run(20_000).is_err() {
            return -1;
        }
        // Bubba's USB setup needs timed LCD transfers. After enumeration its
        // UI loop otherwise spends several seconds between MIDI polls in Rack.
        // Keep the LCD contents and DMA interrupts, and let polled writes finish immediately.
        if e.m.soc.lcd_timed && matches!(e.mixer, Some(mixer_sliders::Mixer::Bubba))
            && e.m.soc.usb.product().is_some()
        {
            e.m.soc.lcd_timed = false;
        }
        if e.felucca_drag.is_some() {
            felucca_fx::advance(e);
        }
        if e.mixer_drag.is_some() {
            mixer_sliders::advance(e);
        }
        if e.baud_fx_click.is_some() {
            baud_fx::advance(e);
        }
        if baud_fx::edit_active(e) {
            baud_fx::advance_edit(e);
        }
        if let Some((target, remaining)) = e.clatter_pending {
            e.clatter_pending = if e.m.soc.ram.read8(0x1fb41) == target || remaining <= 1 {
                None
            } else {
                Some((target, remaining - 1))
            };
        }
        *out = e.m.soc.periph.audio.as_ptr();
        (e.m.soc.periph.audio.len() / 2) as i32
    }))
    .unwrap_or(-1)
}
#[no_mangle]
pub unsafe extern "C" fn fm_snapshot(e: &mut Engine, out: *mut *const u8) -> usize {
    e.snapshot.clear();
    for (offset, data) in e.m.changed_sectors() {
        if !save_firmware_sector(e.mixer, offset) {
            continue;
        }
        e.snapshot.extend(offset.to_le_bytes());
        e.snapshot.extend(data);
    }
    *out = e.snapshot.as_ptr();
    e.snapshot.len()
}
#[no_mangle]
pub extern "C" fn fm_byte(e: &mut Engine, b: u8) {
    e.m.soc.periph.apply(&Action::Midi { b });
}
#[no_mangle]
pub extern "C" fn fm_usb_byte(e: &mut Engine, b: u8) {
    let usb = &mut e.m.soc.usb;
    let is_bubba = matches!(e.mixer, Some(mixer_sliders::Mixer::Bubba));
    let now = e.m.soc.periph.audio_frames_so_far();
    let waiting = &mut e.bubba_note_wait;
    e.usb_input.push(b, |message| {
        usb.midi_send(message);
        if is_bubba {
            if let [status @ 0x90..=0x95, note, velocity] = message {
                if *velocity > 0 {
                    *waiting = Some((status & 15, *note, now + 3_000_000));
                }
            }
        }
    });
}

#[no_mangle]
pub extern "C" fn fm_enc(e: &mut Engine, enc: u8, clicks: i32) {
    e.felucca_drag = None;
    mixer_sliders::cancel(e);
    e.baud_fx_click = None;
    if (2..=4).contains(&enc) && baud_fx::knob(e, (enc - 2).into(), clicks) {
        return;
    }
    e.baud_fx_edit = Default::default();
    if !mixer_sliders::bubba_encoder(e, enc, clicks) {
        e.m.soc.periph.apply(&Action::Enc { enc, clicks });
    }
}
#[no_mangle]
pub extern "C" fn fm_key(e: &mut Engine, id: u8, down: bool) {
    mixer_sliders::cancel(e);
    if id < 14 {
        e.felucca_drag = None;
        e.baud_fx_click = None;
        e.baud_fx_edit = Default::default();
    }
    e.m.soc.periph.apply(&Action::Key { id, down });
}
#[no_mangle]
pub unsafe extern "C" fn fm_lcd(e: &Engine, out: *mut u16) {
    ptr::copy_nonoverlapping(e.m.soc.lcd.fb.as_ptr(), out, 240 * 240);
}

#[no_mangle]
pub extern "C" fn fm_choral_fx_state(e: &Engine) -> i32 {
    if !e.choral_root || e.m.soc.periph.keys_down[..14].iter().any(|&held| held) {
        return -1;
    }
    // Exact 0.46: cu.lock, cu.opt_open and cu.page from the native UI.
    let ram = &e.m.soc.ram;
    if ram.read8(0x1ec80) != 0 || ram.read8(0x1ed3f) != 0 {
        return -1;
    }
    match ram.read8(0x1ed43) {
        0 => 0,
        1 => 1,
        _ => -1,
    }
}

#[no_mangle]
pub extern "C" fn fm_felucca_fx_view(e: &Engine) -> u16 {
    let mixer = mixer_sliders::view(e);
    if mixer != 0 { mixer_sliders::token(e, mixer) } else { felucca_fx::view(e) }
}

#[no_mangle]
pub extern "C" fn fm_felucca_fx_layout(e: &Engine) -> u8 {
    let mixer = mixer_sliders::view(e);
    if mixer != 0 { mixer } else { e.felucca_fx.map_or(0, |profile| profile.layout) }
}

#[no_mangle]
pub extern "C" fn fm_felucca_fx_cancel(e: &mut Engine) {
    e.felucca_drag = None;
    mixer_sliders::cancel(e);
}

#[no_mangle]
pub extern "C" fn fm_mixer_slider_columns(layout: u8) -> u8 {
    mixer_sliders::columns(layout)
}

#[no_mangle]
pub extern "C" fn fm_mixer_slider_drag(e: &mut Engine, page: u8, view: u16, strip: u8, knob: u8, detents: i32) -> bool {
    mixer_sliders::drag(e, page, view, strip, knob, detents)
}

#[no_mangle]
pub extern "C" fn fm_felucca_fx_drag(e: &mut Engine, view: u16, knob: u8, detents: i32) -> bool {
    felucca_fx::drag(e, view, knob, detents)
}

#[no_mangle]
pub extern "C" fn fm_baud_fx_detail(e: &Engine) -> bool {
    baud_fx::detail(e).is_some()
}

#[no_mangle]
pub extern "C" fn fm_baud_fx_view(e: &Engine) -> u32 {
    baud_fx::view(e)
}

#[no_mangle]
pub extern "C" fn fm_baud_fx_click(e: &mut Engine, rendered: u32, row: u8) -> bool {
    baud_fx::click(e, rendered, row.into())
}

// Native HOME tabs from the exact April OS Beta 1.1 page model.
#[no_mangle]
pub extern "C" fn fm_april_home_view(e: &Engine) -> i32 {
    if !e.april_os {
        return -1;
    }
    if e.m.soc.ram.read8(0x1eae9) != 0 {
        return -1;
    }
    // SAMPLE and TRACKS share a native page. The firmware fills the selected
    // tab with the same theme color that outlines both tabs.
    let lcd = &e.m.soc.lcd.fb;
    let border = lcd[22 * 240 + 20];
    let left = lcd[25 * 240 + 20] == border;
    let right = lcd[25 * 240 + 130] == border;
    match (border != 0 && border == lcd[22 * 240 + 130], left, right) {
        (true, true, false) => 0,
        (true, false, true) => 1,
        _ => -1,
    }
}

/// Read April OS Beta 1.1's live SAMPLE selector labels without attaching
/// USB. Returns -1 before the directory is initialized, 0 for an empty slot,
/// or the name length. The caller supplies room for up to 16 name bytes.
#[no_mangle]
pub unsafe extern "C" fn fm_april_sample_name(e: &Engine, slot: u8, out: *mut u8) -> i32 {
    if !e.april_os || slot >= 32 {
        return -1;
    }
    // The firmware rebuilds this table after loading or changing a sample.
    let at = 0x1803c + u32::from(slot) * 17;
    let ram = &e.m.soc.ram;
    let mut name = [0; 16];
    let mut size = 0;
    for (i, byte) in name.iter_mut().enumerate() {
        let value = ram.read8(at + i as u32);
        if value == 0 {
            break;
        }
        if !(b' '..=b'~').contains(&value) {
            return -1;
        }
        *byte = value;
        size += 1;
    }
    let name = &name[..size];
    if name.is_empty() {
        return -1;
    }
    // Empty rows look like "[EMPTY 02]"; actual sample names are at most 8 bytes.
    if name.len() == 10 && name.starts_with(b"[EMPTY ") && name.ends_with(b"]") {
        return 0;
    }
    ptr::copy_nonoverlapping(name.as_ptr(), out, size);
    size as i32
}

/// Read the live flash name of a Baud Girl 102 preset without recalling it.
/// The FM-1 stores 128 DX7 VMEM records, with the ten name bytes at the end
/// of each 128-byte record. Virtual Analog and 8-Bit presets share the same name field.
#[no_mangle]
pub unsafe extern "C" fn fm_baud_preset_name(e: &Engine, slot: u8, out: *mut u8) -> usize {
    if !e.baud_girl || slot >= 128 {
        return 0;
    }
    let Some(usr) = e.m.usr else { return 0 };
    let start = usr + e.m.usr_layout.voices + usize::from(slot) * 128 + 118;
    let Some(field) = e.m.soc.flash.mem.get(start..start + 10) else { return 0 };
    let name = field.split(|&b| b == 0).next().unwrap();
    if !name.iter().all(|b| (b' '..=b'~').contains(b)) {
        return 0;
    }
    let name = std::str::from_utf8(name).unwrap().trim().as_bytes();
    ptr::copy_nonoverlapping(name.as_ptr(), out, name.len());
    name.len()
}

/// Apply a complete v4 bank to a fresh replacement core with restored flash.
/// Returns the number of changed slots, or -1 for an invalid bank.
#[no_mangle]
pub unsafe extern "C" fn fm_baud_import_bank(e: &mut Engine, data: *const u8, size: usize) -> i32 {
    if data.is_null() {
        return -1;
    }
    baud_bank::import(e, slice::from_raw_parts(data, size)).map_or(-1, |n| n as i32)
}

#[no_mangle]
pub extern "C" fn fm_usb(e: &mut Engine) {
    e.m.soc.usb_plug();
}

#[no_mangle]
pub extern "C" fn fm_enable_audio_input(e: &mut Engine) {
    e.m.soc.usb.audio_playback(44_100);
}

#[no_mangle]
pub unsafe extern "C" fn fm_audio_input(e: &mut Engine, samples: *const i16, frames: usize) {
    if frames != 0 {
        e.m.soc.usb.playback_samples(slice::from_raw_parts(samples, frames * 2));
    }
}

#[no_mangle]
pub unsafe extern "C" fn fm_editor_send(e: &mut Engine, cmd: u8, args: *const u8, len: usize) {
    let mut frame = [0xf0, 0x7d, 0x46, 0x4c, cmd, 0xf7, 0xf7, 0xf7, 0xf7, 0xf7];
    if len <= 4 {
        if len != 0 {
            frame[5..5 + len].copy_from_slice(slice::from_raw_parts(args, len));
        }
        e.m.soc.usb.midi_send(&frame[..6 + len]);
    }
}

#[no_mangle]
pub unsafe extern "C" fn fm_editor_reply(
    e: &mut Engine, cmd: u8, out: *mut u8, cap: usize,
) -> usize {
    e.tx.extend(e.m.soc.usb.midi_take());
    let header = [0xf0, 0x7d, 0x46, 0x4c, cmd];
    let Some(index) = e.tx.iter().position(|p| p.starts_with(&header) && p.last() == Some(&0xf7)) else {
        return 0;
    };
    let frame = e.tx.remove(index).unwrap();
    let data = &frame[header.len()..frame.len() - 1];
    let len = data.len().min(cap);
    ptr::copy_nonoverlapping(data.as_ptr(), out, len);
    len
}
// Rack receives channel, system common and realtime messages. Sysex is left to
// the external editor in this beta.
#[no_mangle]
pub unsafe extern "C" fn fm_tx(e: &mut Engine, out: *mut u8, cap: usize) -> usize {
    if e.tx.is_empty() {
        e.tx.extend(e.m.soc.usb.midi_take());
    }
    while let Some(p) = e.tx.pop_front() {
        if !p.is_empty() && p.len() <= cap {
            ptr::copy_nonoverlapping(p.as_ptr(), out, p.len());
            return p.len();
        }
    }
    0
}

#[no_mangle]
pub extern "C" fn fm_editor_preset(e: &mut Engine, engine: u8, preset: u8) {
    e.m.soc.usb.midi_send(&[0xf0, 0x7d, 0x46, 0x4c, 8, engine, preset, 0xf7]);
}

#[no_mangle]
pub extern "C" fn fm_factory_slot(e: &mut Engine, slot: u32) -> bool {
    if let Some((address, count)) = e.factory_mailbox {
        if slot < count && e.m.soc.ram.read32(address) == 0x5241434b {
            e.m.soc.ram.write32(address, slot+1);
            return true;
        }
    }
    false
}

#[no_mangle]
pub extern "C" fn fm_bubba_panel_ready(e: &mut Engine) -> bool {
    mixer_sliders::bubba_panel_ready(e)
}

#[no_mangle]
pub extern "C" fn fm_bubba_note_waiting(e: &Engine) -> bool {
    e.bubba_note_wait.is_some()
}

#[no_mangle]
pub extern "C" fn fm_bubba_fast_silence(e: &mut Engine) -> bool {
    mixer_sliders::bubba_fast_silence(e)
}

#[no_mangle]
pub extern "C" fn fm_bubba_mailbox_idle(e: &Engine) -> bool {
    matches!(e.mixer, Some(mixer_sliders::Mixer::Bubba)) &&
        e.factory_mailbox.is_some_and(|(address, _)| e.m.soc.ram.read32(address) == 0x5241434b)
}

#[no_mangle]
pub extern "C" fn fm_bubba_track(e: &Engine) -> i32 {
    mixer_sliders::bubba_track(e).map_or(-1, i32::from)
}

// Returns -2 for firmware without a verified state readback, and -1 while
// no matching factory slot is active.
#[no_mangle]
pub extern "C" fn fm_native_factory_slot(e: &Engine) -> i32 {
    if !native_slots::supports(e) {
        return -2;
    }
    native_slots::active_slot(e).map_or(-1, |slot| slot as i32)
}

#[no_mangle]
pub extern "C" fn fm_dream_scene(e: &mut Engine, id: u16) {
    if id < 300 {
        let value = id + 8192;
        e.m.soc.usb.midi_send(&[0xf0, 0x7d, 0x4d, 0x44, 2, 0, 20, 0,
                                  (value & 127) as u8, (value >> 7) as u8, 0xf7]);
    }
}
#[no_mangle]
pub extern "C" fn fm_dream_rack_query(e: &mut Engine) {
    // The diagnostics protocol echoes the transaction ID.
    e.m.soc.usb.midi_send(&[0xf0, 0x7d, 0x4d, 0x44, 9, 127, 0xf7]);
}

#[no_mangle]
pub unsafe extern "C" fn fm_dream_rack_scene(
    e: &mut Engine, active: *mut i32, pending: *mut i32,
) -> bool {
    e.tx.extend(e.m.soc.usb.midi_take());
    let header = [0xf0, 0x7d, 0x4d, 0x44, 9, 127, 0];
    let Some(index) = e.tx.iter().position(|packet| packet.starts_with(&header)) else { return false };
    let packet = e.tx.remove(index).unwrap();
    let data = &packet[header.len()..];
    let read_word = |offset: usize| {
        let mut raw = [0; 4];
        for (i, byte) in raw.iter_mut().enumerate() {
            let offset = offset + i;
            let group = offset / 7 * 8;
            let bit = offset % 7;
            *byte = *data.get(group + 1 + bit)? | ((data[group] >> bit) & 1) << 7;
        }
        Some(i32::from_le_bytes(raw))
    };
    let (Some(scene), Some(waiting)) = (read_word(6 * 4), read_word(52 * 4)) else { return false };
    *active = scene;
    *pending = waiting;
    true
}

#[no_mangle]
pub extern "C" fn fm_dream_query(e: &mut Engine) {
    e.m.soc.usb.midi_send(&[0xf0, 0x7d, 0x4d, 0x44, 9, 0, 0xf7]);
}

#[no_mangle]
pub extern "C" fn fm_usb_ready(e: &Engine) -> bool { e.m.soc.usb.product().is_some() }

#[no_mangle]
pub extern "C" fn fm_editor_names(e: &mut Engine, family: u8) {
    e.m.soc.usb.midi_send(&[0xf0,0x7d,0x46,0x4c,10,family,0xf7]);
}
#[no_mangle]
pub extern "C" fn fm_editor_dump(e: &mut Engine) {
    e.m.soc.usb.midi_send(&[0xf0,0x7d,0x46,0x4c,4,0xf7]);
}

// This version's panel consumes enc_steps[PRESETS] once per scan and passes the
// entire signed delta to kit_browse(). One scan therefore designs one kit.
#[no_mangle]
pub extern "C" fn fm_clatter_kit(e: &mut Engine, target: u8) -> bool {
    const KIT: u32 = 0x1fb41;
    const INPUT: u32 = 0x1f890;
    const STATE: u32 = 0x22ba0;
    let ram = &mut e.m.soc.ram;
    if !e.clatter || target >= 17 || ram.read8(STATE) != 1 { return false; }
    let current = ram.read8(KIT);
    if current >= 17 || ram.read16(INPUT) != 0 { return false; }
    if e.clatter_pending.is_some() { return false; }
    let delta = if current == target { 17 } else { i16::from(target) - i16::from(current) };
    ram.write16(INPUT,delta as u16);
    e.clatter_pending = Some((target, 1200));
    true
}

#[no_mangle]
pub extern "C" fn fm_juno106_slot(e: &mut Engine, id: u16) {
    if id < 130 {
        let bank = ((1 + id / 65) << 4) as u8;
        e.m.soc.usb.midi_send(&[0xf0,0x41,0x37,bank,(id % 65) as u8,0xf7]);
    }
}

#[no_mangle]
pub extern "C" fn fm_uart_ready(e: &mut Engine) -> bool {
    let io = &mut e.m.soc.periph;
    let enabled = io.read(0x12100).unwrap_or(0) & 0x41 == 0x41;
    let start = io.read(0x1211c).unwrap_or(0);
    let end = io.read(0x12120).unwrap_or(0);
    enabled && end.wrapping_sub(start) > 0 && end.wrapping_sub(start) <= 0x10000
           && io.audio_halves > 0
}

/// 0 built-in, 1 populated slot, 2 empty slot, 3 needs an instrument track.
/// The caller supplies 16 bytes for the null-terminated name.
#[no_mangle]
pub unsafe extern "C" fn fm_slot_access(e: &Engine, slot: u32, name: *mut u8) -> u8 {
    let out = std::slice::from_raw_parts_mut(name, 16);
    out.fill(0);
    let ram = &e.m.soc.ram;
    include!("slot_access.rs")
}

#[cfg(test)]
#[path = "tests/baud_names.rs"]
mod baud_names_tests;

#[cfg(test)]
#[path = "tests/choral_root.rs"]
mod choral_root_tests;

#[cfg(test)]
#[path = "tests/april_samples.rs"]
mod april_samples_tests;

#[cfg(test)]
#[path = "tests/baud_envelope.rs"]
mod baud_envelope;

#[cfg(test)]
#[path = "tests/bubba_reload.rs"]
mod bubba_reload;


// CHOPPAH 1.6 exact release. Verified against the tagged CHP7 settings
// layout and booted stock/custom-bank RAM. Never interpret other images.
const CHOPPAH_SETTINGS: u32 = 0x92bc;
const CHOPPAH_USERS: u32 = 0xff50;
fn choppah_state(e: &Engine) -> Option<(u32, u8)> {
    let ram = &e.m.soc.ram;
    if !e.choppah || ram.read32(CHOPPAH_SETTINGS) != 0x3750_4843 {
        return None;
    }
    let users = ram.read32(CHOPPAH_USERS);
    let count = ram.read32(CHOPPAH_USERS - 4);
    let channel = ram.read8(CHOPPAH_SETTINGS + 1632);
    (users <= 32 && count == users + 8 && channel <= 16)
        .then_some((users, channel.saturating_sub(1)))
}

#[no_mangle]
pub extern "C" fn fm_choppah_recall(e: &mut Engine, slot: i32) -> bool {
    let Some((users, channel)) = choppah_state(e) else { return false; };
    if !(0..24).contains(&slot) || !fm_uart_ready(e) {
        return false;
    }
    let program = if slot >= 16 { slot as u32 + users } else { slot as u32 };
    e.m.soc.periph.apply(&Action::Midi { b: 0xc0 | channel });
    e.m.soc.periph.apply(&Action::Midi { b: program as u8 });
    true
}

#[no_mangle]
pub extern "C" fn fm_choppah_active(e: &Engine, breaks: bool) -> i32 {
    let Some((users, _)) = choppah_state(e) else { return -1; };
    let ram = &e.m.soc.ram;
    if !breaks {
        return i32::from(ram.read8(CHOPPAH_SETTINGS + 155));
    }
    let native = u32::from(ram.read8(CHOPPAH_SETTINGS + 144));
    if native < users { -1 } else { (native - users + 16) as i32 }
}

#[cfg(feature = "audit_probe")]
#[no_mangle]
pub extern "C" fn fm_qa_choppah_set_channel(e: &mut Engine, channel: u8) {
    assert!(e.choppah && channel <= 16);
    e.m.soc.ram.write8(CHOPPAH_SETTINGS + 1632, channel);
}
