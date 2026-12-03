// Baud Girl Device Manager v4 preset export (128 exact .syx preset messages).
// Format reference: baudgirl.com/work/FM-1+VA/device-manager.
const PRESETS: usize = 128;
const FRAME: usize = 231;
const VOICE: usize = 128;
const SETTINGS: usize = 59;

struct Preset {
    voice: [u8; VOICE],
    settings: [u8; SETTINGS],
}

fn parse(bytes: &[u8]) -> Option<Vec<(usize, Preset)>> {
    if bytes.len() != PRESETS * FRAME {
        return None;
    }
    let mut seen = [false; PRESETS];
    let mut presets = Vec::with_capacity(PRESETS);
    for frame in bytes.chunks_exact(FRAME) {
        if frame[..5] != [0xf0, 0x43, 0, 0x7d, 4] || frame[230] != 0xf7
            || frame[5..230].iter().any(|&byte| byte >= 128)
        {
            return None;
        }
        let slot = usize::from(frame[5]);
        let payload = &frame[6..229];
        let checksum = payload.iter().fold(0u8, |sum, &b| sum.wrapping_add(!b)) & 127;
        if frame[229] != checksum || std::mem::replace(&mut seen[slot], true) {
            return None;
        }
        let (edit, packed) = payload.split_at(155);
        let mut voice = [0; VOICE];
        for (edit, voice) in edit[..126].chunks_exact(21).zip(voice.chunks_exact_mut(17)) {
            voice[..11].copy_from_slice(&edit[..11]);
            voice[11] = (edit[11] & 3) | ((edit[12] & 3) << 2);
            voice[12] = (edit[13] & 7) | ((edit[20] & 15) << 3);
            voice[13] = (edit[14] & 3) | ((edit[15] & 7) << 2);
            voice[14] = edit[16];
            voice[15] = (edit[17] & 1) | ((edit[18] & 31) << 1);
            voice[16] = edit[19];
        }
        voice[102..111].copy_from_slice(&edit[126..135]);
        voice[111] = (edit[135] & 7) | ((edit[136] & 1) << 3);
        voice[112..116].copy_from_slice(&edit[137..141]);
        voice[116] = (edit[141] & 1) | ((edit[142] & 7) << 1) | ((edit[143] & 7) << 4);
        voice[117..].copy_from_slice(&edit[144..155]);

        let mut settings = [0; SETTINGS];
        for (idx, byte) in settings.iter_mut().enumerate() {
            let group = (idx / 7) * 8;
            let bit = idx % 7;
            *byte = packed[group + bit + 1] | (((packed[group] >> bit) & 1) << 7);
        }
        presets.push((slot, Preset { voice, settings }));
    }
    Some(presets)
}

pub fn import(e: &mut super::Engine, bytes: &[u8]) -> Option<usize> {
    if !e.baud_girl {
        return None;
    }
    let presets = parse(bytes)?;
    let usr = e.m.usr?;
    let layout = e.m.usr_layout;
    if layout.settings_len != SETTINGS {
        return None;
    }
    let base = e.m.flash_base();
    let current = &e.m.soc.flash.mem;
    let mut flash = current.clone();
    let mut imported = 0;
    for (slot, preset) in presets {
        let voice_start = usr + layout.voices + slot * VOICE;
        let settings_start = usr + layout.settings + slot * SETTINGS;
        let voice = voice_start..voice_start + VOICE;
        let settings = settings_start..settings_start + SETTINGS;
        if current.get(voice.clone())? != base.get(voice.clone())?
            || current.get(settings.clone())? != base.get(settings.clone())?
        {
            continue;
        }
        if current[voice.clone()] != preset.voice || current[settings.clone()] != preset.settings {
            flash[voice].copy_from_slice(&preset.voice);
            flash[settings].copy_from_slice(&preset.settings);
            imported += 1;
        }
    }
    let sectors = current.chunks_exact(4096).zip(flash.chunks_exact(4096)).enumerate()
        .filter(|(_, (a, b))| a != b)
        .map(|(i, (_, b))| ((i * 4096) as u32, b))
        .collect::<Vec<_>>();
    e.m.restore_sectors(&sectors).ok()?;
    Some(imported)
}
