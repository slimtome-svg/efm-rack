use super::*;

fn run(e: &mut Engine, slices: usize) {
    let mut audio = ptr::null();
    for _ in 0..slices {
        assert!(unsafe { fm_step(e, &mut audio) } >= 0);
    }
}

// Independent reference: version 102's read-only device-manager command
// asks the firmware to return the stored preset, packed as 7-bit MIDI data.
fn firmware_preset(e: &mut Engine, slot: u8) -> Vec<u8> {
    let checksum = (!(0x10u8.wrapping_add(slot).wrapping_add(1))) & 0x7f;
    e.m.soc.usb.midi_send(&[0xf0, 0x43, 0, 0x7d, 0x10, slot, checksum, 0xf7]);
    for _ in 0..200 {
        run(e, 64);
        for frame in e.m.soc.usb.midi_take() {
            if !frame.starts_with(&[0xf0, 0x7d]) || frame.last() != Some(&0xf7) {
                continue;
            }
            let mut data = Vec::with_capacity(frame.len());
            let (mut acc, mut bits) = (0u16, 0);
            for &byte in &frame[1..frame.len()-1] {
                assert!(byte < 128);
                acc |= u16::from(byte) << bits;
                bits += 7;
                if bits >= 8 {
                    data.push(acc as u8);
                    acc >>= 8;
                    bits -= 8;
                }
            }
            if !data.starts_with(&[0x7d, 0x50]) {
                continue;
            }
            assert_eq!(data[2], 0);
            assert_eq!(data[3..7], [slot, 0, 0, 0]);
            assert_eq!(data[7..9], [187, 0]);
            let crc = data[..196].iter().fold(0u8, |sum, &b| sum.wrapping_add(b));
            assert_eq!(data[196], !crc);
            return data[9..196].to_vec();
        }
    }
    panic!("no firmware reply for preset {}", slot + 1);
}

fn firmware_name(e: &mut Engine, slot: u8) -> String {
    let data = firmware_preset(e, slot);
    std::str::from_utf8(&data[118..128]).unwrap().trim().to_owned()
}

fn browser_name(engine: &Engine, slot: u8) -> String {
    let mut output = [0; 10];
    let size = unsafe { fm_baud_preset_name(engine, slot, output.as_mut_ptr()) };
    String::from_utf8(output[..size].to_vec()).unwrap()
}

fn open(package: &[u8], saved: &[u8]) -> Box<Engine> {
    let core = unsafe { fm_open(package.as_ptr(), package.len(), saved.as_ptr(), saved.len(), 240) };
    assert!(!core.is_null());
    unsafe { Box::from_raw(core) }
}

#[test]
#[ignore = "requires FM1_BAUD_TEST_PACKAGE pointing to the exact version 102 import"]
fn baud_names_match_firmware_and_saved_flash() {
    let package = std::fs::read(std::env::var_os("FM1_BAUD_TEST_PACKAGE").unwrap()).unwrap();
    let mut engine = open(&package, &[]);
    fm_usb(&mut engine);
    run(&mut engine, 68_000);
    assert!(fm_usb_ready(&engine));
    assert_eq!(browser_name(&engine, 3), "EMU BRASS");
    assert!(browser_name(&engine, 128).is_empty());
    for slot in 0..128 {
        assert_eq!(browser_name(&engine, slot), firmware_name(&mut engine, slot), "slot {}", slot + 1);
    }

    // Simulate a patch bank with a different saved name in every slot,
    // including all three bank boundaries and the last slot.
    let voices = engine.m.usr.unwrap() + engine.m.usr_layout.voices;
    assert_eq!(voices % 4096, 0);
    let mut sectors = Vec::new();
    for bank in 0..4 {
        let at = voices + bank * 4096;
        let mut sector = engine.m.soc.flash.mem[at..at + 4096].to_vec();
        for index in 0..32 {
            let name = format!("EDIT {:03}", bank * 32 + index + 1);
            let offset = index * 128 + 118;
            sector[offset..offset + 10].fill(b' ');
            sector[offset..offset + name.len()].copy_from_slice(name.as_bytes());
        }
        sectors.push((at as u32, sector));
    }
    engine.m.restore_sectors(&sectors.iter().map(|(at, data)| (*at, data.as_slice())).collect::<Vec<_>>()).unwrap();
    for slot in 0..128 {
        assert_eq!(browser_name(&engine, slot), format!("EDIT {:03}", slot + 1));
    }
    let mut snapshot = ptr::null();
    let count = unsafe { fm_snapshot(&mut engine, &mut snapshot) };
    let mut restored = open(&package, unsafe { slice::from_raw_parts(snapshot, count) });
    fm_usb(&mut restored);
    run(&mut restored, 68_000);
    for slot in 0..128 {
        let expected = format!("EDIT {:03}", slot + 1);
        assert_eq!(browser_name(&restored, slot), expected);
        assert_eq!(firmware_name(&mut restored, slot), expected);
    }
}

#[test]
#[ignore = "requires FM1_BAUD_TEST_PACKAGE and FM1_BAUD_TEST_BANK fixtures"]
fn baud_factory_import_matches_firmware_and_plays() {
    let package = std::fs::read(std::env::var_os("FM1_BAUD_TEST_PACKAGE").unwrap()).unwrap();
    let bank = std::fs::read(std::env::var_os("FM1_BAUD_TEST_BANK").unwrap()).unwrap();
    let mut engine = open(&package, &[]);
    let mut malformed = bank.clone();
    malformed[151] ^= 1;
    assert_eq!(baud_bank::import(&mut engine, &malformed), None);
    assert!(engine.m.changed_sectors().is_empty());
    assert_eq!(baud_bank::import(&mut engine, &bank), Some(128));
    assert_eq!(baud_bank::import(&mut engine, &bank), Some(0));

    fm_usb(&mut engine);
    run(&mut engine, 68_000);
    let reference = std::env::var_os("FM1_BAUD_TEST_EXPECTED")
        .map(|path| std::fs::read(path).unwrap());
    if let Some(reference) = &reference {
        assert_eq!(reference.len(), 128 * 187);
    }
    let mut sounds = std::collections::HashSet::new();
    let mut names = std::collections::HashSet::new();
    let mut audio = ptr::null();
    for (slot, frame) in bank.chunks_exact(231).enumerate() {
        assert_eq!(frame[5], slot as u8);
        let name = std::str::from_utf8(&frame[151..161]).unwrap().trim();
        let preset = firmware_preset(&mut engine, slot as u8);
        assert_eq!(std::str::from_utf8(&preset[118..128]).unwrap().trim(), name);
        if let Some(reference) = &reference {
            assert_eq!(preset, &reference[slot * 187..(slot + 1) * 187]);
        }
        assert_eq!(browser_name(&engine, slot as u8), name);
        names.insert(name);

        for byte in [0xc0, slot as u8] {
            fm_byte(&mut engine, byte);
        }
        run(&mut engine, 1200);
        for byte in [0x90, 60, 110] {
            fm_byte(&mut engine, byte);
        }
        let (mut hash, mut peak) = (2166136261u32, 0i32);
        for _ in 0..1800 {
            let frames = unsafe { fm_step(&mut engine, &mut audio) };
            assert!(frames >= 0);
            if frames == 0 {
                continue;
            }
            for &sample in unsafe { slice::from_raw_parts(audio, frames as usize * 2) } {
                peak = peak.max(i32::from(sample).abs());
                hash = (hash ^ u32::from(sample as u16)).wrapping_mul(16777619);
            }
        }
        assert!(peak > 64, "slot {} ({name}) peak {peak}", slot + 1);
        sounds.insert(hash);
        for byte in [0x80, 60, 0, 0xb0, 120, 0] {
            fm_byte(&mut engine, byte);
        }
        run(&mut engine, 1200);
    }
    assert_eq!(names.len(), 128);
    assert_eq!(sounds.len(), 128);
    eprintln!("Verified 128 distinct factory names and 128 audible preset renders across all four banks");
    
    let mut edited = open(&package, &[]);
    let usr = edited.m.usr.unwrap();
    let voice = usr + edited.m.usr_layout.voices;
    let settings = usr + edited.m.usr_layout.settings;
    let mut first_sector = edited.m.soc.flash.mem[voice..voice + 4096].to_vec();
    first_sector[118..128].copy_from_slice(b"SAVED NAME");
    let mut settings_sector = edited.m.soc.flash.mem[settings..settings + 4096].to_vec();
    settings_sector[59 + 16] ^= 1; // change a setting without changing slot 2's name
    let other = 0xd0000;
    let mut other_sector = edited.m.soc.flash.mem[other..other + 4096].to_vec();
    other_sector[123] ^= 1;
    edited.m.restore_sectors(&[(voice as u32, &first_sector), (settings as u32, &settings_sector),
                              (other as u32, &other_sector)]).unwrap();
    assert_eq!(baud_bank::import(&mut edited, &bank), Some(126));
    assert_eq!(browser_name(&edited, 0), "SAVED NAME");
    assert_eq!(browser_name(&edited, 1), "EMU BASS");
    assert_eq!(edited.m.soc.flash.mem[settings + 59 + 16], settings_sector[59 + 16]);
    assert_eq!(edited.m.soc.flash.mem[other..other + 4096], other_sector);
    assert_eq!(baud_bank::import(&mut edited, &bank), Some(0));
}

#[test]
#[ignore = "requires the exact Baud Girl 102 firmware"]
fn baud_effect_knobs_edit_three_native_parameters() {
    let package = std::fs::read(std::env::var_os("FM1_BAUD_TEST_PACKAGE").unwrap()).unwrap();
    let mut e = open(&package, &[]);
    run(&mut e, 68000);
    for b in [0xc0, 3] {
        fm_byte(&mut e, b);
    }
    run(&mut e, 3500);
    let tap = |e: &mut Engine, key| {
        fm_key(e, key, true);
        run(e, 128);
        fm_key(e, key, false);
        run(e, 7200);
    };
    let values = |e: &Engine, count| {
        (0..count).map(|row| {
            (0..16).map(|i| e.m.soc.ram.read8(0x6aaa0 + row * 0x540 + i))
                .take_while(|&b| b != 0).collect::<Vec<_>>()
        }).collect::<Vec<_>>()
    };
    tap(&mut e, 2);
    for effect in 0..7 {
        let view = baud_fx::view(&e);
        assert_ne!(view, 0);
        fm_enc(&mut e, 0, effect as i32 - (view & 7) as i32);
        run(&mut e, 7200);
        tap(&mut e, 3);
        assert_eq!(baud_fx::detail(&e), Some(effect));
        let first_row = if effect == 3 { 2 } else { 1 };
        for knob in 0..3 {
            let before = values(&e, first_row + 3);
            fm_enc(&mut e, 2 + knob, 4);
            run(&mut e, 12000);
            let mut after = values(&e, first_row + 3);
            let changed_row = first_row as usize + knob as usize;
            if before == after {
                fm_enc(&mut e, 2 + knob, -4);
                run(&mut e, 12000);
                after = values(&e, first_row + 3);
            }
            for i in 0..before.len() {
                assert_eq!(before[i] != after[i], i == changed_row,
                    "effect {effect} knob {knob}: {:?} => {:?}", before, after);
            }
        }
        tap(&mut e, 8);
        assert_ne!(baud_fx::view(&e), 0);
    }
}
