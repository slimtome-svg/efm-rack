use super::*;

fn run(e: &mut Engine, slices: usize) -> (i32, u32) {
    let mut output = ptr::null();
    let (mut peak, mut hash) = (0i32, 2166136261u32);
    for _ in 0..slices {
        let frames = unsafe { fm_step(e, &mut output) };
        assert!(frames >= 0);
        if frames != 0 {
            for &b in unsafe { slice::from_raw_parts(output, frames as usize * 2) } {
                hash = (hash ^ u32::from(b as u16)).wrapping_mul(16777619);
                peak = peak.max(i32::from(b).abs());
            }
        }
    }
    (peak, hash)
}

fn request(e: &mut Engine, opcode: u8, args: &[u8]) -> Vec<u8> {
    let mut frame = vec![0xf0, 0x7d, 0x46, 0x4c, opcode];
    frame.extend_from_slice(args);
    frame.push(0xf7);
    e.m.soc.usb.midi_send(&frame);
    for _ in 0..500 {
        run(e, 64);
        let mut out = vec![0; 512];
        let count = unsafe { fm_editor_reply(e, opcode, out.as_mut_ptr(), out.len()) };
        if count != 0 {
            out.truncate(count);
            return out;
        }
    }
    panic!("no response to opcode {opcode}");
}

fn pack(bytes: &[u8]) -> Vec<u8> {
    let mut encoded = Vec::new();
    for group in bytes.chunks(7) {
        encoded.push(group.iter().enumerate().fold(0, |mask, (i, b)| mask | ((b >> 7) << i)));
        encoded.extend(group.iter().map(|b| b & 127));
    }
    encoded
}

fn u21(n: usize) -> [u8; 3] {
    [n as u8 & 127, (n >> 7) as u8 & 127, (n >> 14) as u8 & 127]
}

fn fixture(e: &mut Engine, slot: u8, name: &[u8], wavelength: usize) {
    // A sustained test tone encoded as 8 kHz IMA ADPCM.
    const STEPS: [i32; 89] = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767];
    const ADJUST: [i32; 8] = [-1, -1, -1, -1, 2, 4, 6, 8];
    let mut audio = vec![0; 12000];
    let (mut prediction, mut index) = (0i32, 0i32);
    for n in 0..audio.len() * 2 {
        let input = (12000.0 * (std::f64::consts::TAU * n as f64 / wavelength as f64).sin()) as i32;
        let error = input - prediction;
        let step = STEPS[index as usize];
        let mut remaining = error.abs();
        let mut decoded = step >> 3;
        let mut code = 0;
        for (bit, increment) in [(4, step), (2, step >> 1), (1, step >> 2)] {
            if remaining >= increment {
                code |= bit;
                remaining -= increment;
                decoded += increment;
            }
        }
        index = (index + ADJUST[code]).clamp(0, 88);
        if error < 0 {
            code |= 8;
            decoded = -decoded;
        }
        prediction = (prediction + decoded).clamp(-32768, 32767);
        audio[n / 2] |= (code as u8) << (4 * (n & 1));
    }
    let mut args = vec![slot];
    args.extend(&u21(audio.len()));
    assert_eq!(request(e, 11, &args)[..2], [slot, 0]);
    for (i, sector) in audio.chunks(256).enumerate() {
        let offset = 512 + i * 256;
        args = vec![slot];
        args.extend(&u21(offset));
        args.extend(pack(sector));
        assert_eq!(request(e, 12, &args)[..5], [slot, u21(offset)[0], u21(offset)[1], u21(offset)[2], 0]);
    }
    let mut header = [0u8; 480];
    header[..8].copy_from_slice(b"FSMP\x01\0\x01\0");
    header[8..8+name.len()].copy_from_slice(name);
    let mut crc = u32::MAX;
    for &b in &audio {
        crc ^= u32::from(b);
        for _ in 0..8 {
            crc = (crc >> 1) ^ if crc & 1 == 0 { 0 } else { 0xedb8_8320 };
        }
    }
    let fields = [(16, audio.len() as u32), (20, !crc), (36, (audio.len() * 2) as u32),
                  (44, (audio.len() * 2 - 1) as u32), (48, 11889)];
    for (at, value) in fields {
        header[at..at+4].copy_from_slice(&value.to_le_bytes());
    }
    header[52..54].copy_from_slice(&960u16.to_le_bytes());
    header[58] = 127;
    args = vec![slot];
    args.extend(pack(&header));
    assert_eq!(request(e, 13, &args)[..2], [slot, 0]);
}

fn open(package: &[u8], flash: &[u8]) -> Box<Engine> {
    let core = unsafe { fm_open(package.as_ptr(), package.len(), flash.as_ptr(), flash.len(), 240) };
    assert!(!core.is_null());
    let mut e = unsafe { Box::from_raw(core) };
    fm_usb(&mut e);
    run(&mut e, 68_000);
    e
}

fn native_names(e: &mut Engine) -> Vec<String> {
    let response = request(e, 15, &[]);
    assert_eq!(response[..2], [32, 32]);
    let mut pos = 2;
    let mut names = Vec::new();
    for _ in 0..32 {
        let used = response[pos] != 0;
        let length = response[pos + 1..].iter().position(|&c| c == 0).unwrap();
        let name = std::str::from_utf8(&response[pos + 1..pos + 1 + length]).unwrap();
        names.push(if used { name.to_owned() } else { String::new() });
        pos += length + 3;
    }
    assert_eq!(pos, response.len());
    names
}

fn rack_names(e: &Engine) -> Vec<String> {
    (0..32).map(|slot| {
        let mut out = [0; 16];
        let n = unsafe { fm_april_sample_name(e, slot, out.as_mut_ptr()) };
        assert!(n >= 0, "slot {slot}");
        String::from_utf8(out[..n as usize].to_vec()).unwrap()
    }).collect()
}

#[test]
#[ignore = "requires the exact April OS Beta 1.1 firmware package"]
fn april_factory_and_user_samples() {
    let package = std::fs::read(std::env::var_os("FM1_APRIL_TEST_PACKAGE").unwrap()).unwrap();
    let mut e = open(&package, &[]);
    let mut expected = vec![String::new(); 32];
    expected[0] = "FLUTE".into();
    assert_eq!(native_names(&mut e), expected);
    assert_eq!(rack_names(&e), expected);
    for project in 0..4 {
        let info = request(&mut e, 9, &[2, project]);
        assert_eq!(info, [2, project, 0]);
        eprintln!("clean project {} is empty", project + 1);
    }
    eprintln!("clean firmware: FLUTE in slot 01 and 31 native/Rack empty names");
    for (slot, name, period) in [(1, b"SAWTEST".as_slice(), 20), (8, b"GROUP2", 27), (17, b"PULSE2", 41), (31, b"LASTONE", 12)] {
        fixture(&mut e, slot, name, period);
        expected[slot as usize] = String::from_utf8(name.to_vec()).unwrap();
        assert_eq!(rack_names(&e), expected);
        assert_eq!(native_names(&mut e), expected);
    }

    assert_eq!(request(&mut e, 27, &[0])[0], 0);
    let mut renders = std::collections::HashSet::new();
    for slot in [0, 1, 8, 17, 31] {
        assert_eq!(request(&mut e, 3, &[0, 85, slot, 64]), [0, 85, slot, 64]);
        assert_eq!(request(&mut e, 2, &[0, 85]), [0, 85, slot, 64]);
        for byte in [0x90, 60, 110] {
            fm_byte(&mut e, byte);
        }
        let (peak, pcm) = run(&mut e, 3800);
        eprintln!("sample {} {}: peak {peak}, PCM hash {pcm:08x}", slot + 1, expected[slot as usize]);
        assert!(peak > 32, "slot {slot}");
        assert!(renders.insert(pcm));
        for byte in [0x80, 60, 0, 0xb0, 123, 0] {
            fm_byte(&mut e, byte);
        }
        run(&mut e, 4500);
    }

    // The selected track can change independently of track 1's sample.
    assert_eq!(request(&mut e, 27, &[1])[0], 1);
    assert_eq!(request(&mut e, 3, &[0, 85, 17, 64]), [0, 85, 17, 64]);
    assert_eq!(request(&mut e, 27, &[0])[0], 0);
    assert_eq!(request(&mut e, 2, &[0, 85]), [0, 85, 31, 64]);

    let project_samples = [0, 8, 17, 31];
    for (project, &sample) in project_samples.iter().enumerate() {
        let project = project as u8;
        assert_eq!(request(&mut e, 3, &[0, 85, sample, 64]), [0, 85, sample, 64]);
        assert_eq!(request(&mut e, 9, &[1, project]), [1, project, 1]);
        assert_eq!(request(&mut e, 9, &[2, project]), [2, project, 1]);
    }
    let mut flash = ptr::null();
    let size = unsafe { fm_snapshot(&mut e, &mut flash) };
    let saved = unsafe { slice::from_raw_parts(flash, size) };
    let mut restored = open(&package, saved);
    assert_eq!(rack_names(&restored), expected);
    assert_eq!(native_names(&mut restored), expected);
    for project in [2, 0, 3, 1] {
        assert_eq!(request(&mut restored, 9, &[0, project]), [0, project, 1]);
        request(&mut restored, 27, &[0]);
        let sample = project_samples[project as usize];
        assert_eq!(request(&mut restored, 2, &[0, 85]), [0, 85, sample, 64]);
        eprintln!("restored project {} uses sample {} {}", project + 1, sample + 1, expected[sample as usize]);
    }
    if let Some(path) = std::env::var_os("FM1_APRIL_TEST_FLASH_OUTPUT") {
        std::fs::write(path, saved).unwrap();
    }
}
