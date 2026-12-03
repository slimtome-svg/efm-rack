use super::*;
use std::collections::{BTreeMap, HashSet};

fn step(engine: &mut Engine, slices: usize) -> (i32, u32) {
    let mut pcm = ptr::null();
    let (mut peak, mut hash) = (0i32, 2166136261u32);
    for _ in 0..slices {
        let frames = unsafe { fm_step(engine, &mut pcm) };
        assert!(frames >= 0);
        if frames != 0 {
            for &sample in unsafe { slice::from_raw_parts(pcm, frames as usize * 2) } {
                peak = peak.max(i32::from(sample).abs());
                hash = (hash ^ u32::from(sample as u16)).wrapping_mul(16777619);
            }
        }
    }
    (peak, hash)
}

fn request(engine: &mut Engine, command: u8, args: &[u8]) -> u8 {
    unsafe { fm_editor_send(engine, command, args.as_ptr(), args.len()) };
    for _ in 0..300 {
        step(engine, 64);
        let mut reply = [255; 8];
        if unsafe { fm_editor_reply(engine, command, reply.as_mut_ptr(), reply.len()) } != 0 {
            return reply[0];
        }
    }
    panic!("no firmware reply for {command}, {args:?}");
}

fn ram_text(engine: &Engine, at: u32, limit: u32) -> String {
    let bytes = (at..at + limit).map(|i| engine.m.soc.ram.read8(i))
        .take_while(|&b| b != 0).collect::<Vec<_>>();
    String::from_utf8(bytes).unwrap()
}

#[test]
#[ignore = "requires the exact ChoralRoot 0.46 firmware package"]
fn choral_root_preset_pools() {
    let package = std::fs::read(std::env::var_os("FM1_CHORAL_TEST_PACKAGE").unwrap()).unwrap();
    let core = unsafe { fm_open(package.as_ptr(), package.len(), ptr::null(), 0, 240) };
    assert!(!core.is_null());
    let mut engine = unsafe { Box::from_raw(core) };
    fm_usb(&mut engine);
    step(&mut engine, 68_000);
    assert!(fm_usb_ready(&engine));
    // Version 0.46's active chord/bass names and preset readout state,
    // independently observed from SELECT responses and the native display.
    let bass = ram_text(&engine, 0x1bdbc, 12);
    assert_eq!(bass, "DEEP SUB");
    assert_eq!(request(&mut engine, 74, &[1]), 0);

    let data = include_str!("../../../src/experimental_data.inc")
        .split("\"ChoralRoot 0.46\",{").nth(1).unwrap()
        .split("},{0,0,0,0},nullptr").next().unwrap();
    let mut counts = BTreeMap::<u8, (usize, HashSet<u32>)>::new();
    let mut mismatches = Vec::new();
    let mut silent = Vec::new();
    for line in data.lines() {
        let Some(line) = line.trim().strip_prefix("{\"") else { continue };
        let Some((label, rest)) = line.split_once("\",") else { continue };
        let Ok(id) = rest.split(',').next().unwrap().parse::<u16>() else { continue };
        let engine_id = (id >> 7) as u8;
        let slot = (id & 127) as u8;
        assert_eq!(request(&mut engine, 76, &[0, engine_id, slot]), 0);
        let name = ram_text(&engine, 0x1bdab, 12);
        let number = ram_text(&engine, 0x1ed6e, 8);
        assert_eq!(number, format!("{slot:02}"));
        assert_eq!(ram_text(&engine, 0x1bdbc, 12), bass);
        let expected = if matches!(engine_id, 14 | 16) && slot != 0 {
            label.split_once(' ').unwrap().1
        } else {
            label
        };
        if name != expected {
            mismatches.push((id, expected, name.clone()));
        }
        for byte in [0x90, 60, 110, 0x90, 64, 110, 0x90, 67, 110] {
            fm_byte(&mut engine, byte);
        }
        let (peak, fingerprint) = step(&mut engine, 2600);
        for byte in [0x80, 60, 0, 0x80, 64, 0, 0x80, 67, 0, 0xb0, 120, 0] {
            fm_byte(&mut engine, byte);
        }
        step(&mut engine, 1500);
        if peak <= 4 {
            silent.push((id, name));
        }
        let family = counts.entry(engine_id).or_default();
        family.0 += 1;
        family.1.insert(fingerprint);
    }
    eprintln!("catalog differences: {mismatches:?}");
    eprintln!("quiet renders: {silent:?}");
    assert_eq!(counts.values().map(|(count, _)| count).sum::<usize>(), 265);
    for (engine, (count, signatures)) in &counts {
        assert_eq!(signatures.len(), *count);
        eprintln!("engine {engine}: {count} recalls, {} audio signatures", signatures.len());
    }
    assert!(mismatches.is_empty() && silent.is_empty());
}
