use super::*;

#[test]
#[ignore = "requires exact Bubba host firmware and a native saved-pattern snapshot"]
fn bubba_reloads_musical_flash_without_physical_boot_records() {
    let package =
        std::fs::read(std::env::var_os("EFM_BUBBA_HOST_FIRMWARE").unwrap()).unwrap();
    let flash =
        std::fs::read(std::env::var_os("EFM_BUBBA_RELOAD_FLASH").unwrap()).unwrap();
    let records = flash.chunks_exact(4100);
    assert!(records.remainder().is_empty());
    let mut kept = Vec::new();
    let mut filtered = Vec::new();
    for record in records {
        let address = u32::from_le_bytes(record[..4].try_into().unwrap());
        if save_firmware_sector(Some(mixer_sliders::Mixer::Bubba), address) {
            kept.extend_from_slice(record);
        } else {
            filtered.push(address);
        }
    }
    assert!(filtered.contains(&0xbf000) && filtered.contains(&0xe1000));
    assert!(!kept.is_empty());

    for overlay in [&flash, &kept] {
        let raw = unsafe {
            fm_open(
                package.as_ptr(), package.len(), overlay.as_ptr(), overlay.len(), 240,
            )
        };
        assert!(!raw.is_null());
        let mut engine = unsafe { Box::from_raw(raw) };
        let mut data = ptr::null();
        let size = unsafe { fm_snapshot(&mut engine, &mut data) };
        assert_eq!(unsafe { slice::from_raw_parts(data, size) }, kept);
        fm_usb(&mut engine);
        let mut audio = ptr::null();
        for _ in 0..36000 {
            assert!(unsafe { fm_step(&mut engine, &mut audio) } >= 0);
            if fm_usb_ready(&engine) && fm_bubba_panel_ready(&mut engine) {
                break;
            }
        }
        assert!(fm_usb_ready(&engine));
        assert!(fm_bubba_panel_ready(&mut engine));

        // The fixture saved INIT 1982 on T3 of native pattern A01.
        let pattern = engine.m.soc.ram.read32(0x16124) & 0x7ffff;
        assert_eq!(engine.m.soc.ram.read8(pattern + 64 + 2 * 48 + 8), 5);
        let mut peak = 0;
        for byte in [0x92, 60, 100] {
            fm_usb_byte(&mut engine, byte);
        }
        for _ in 0..6500 {
            let frames = unsafe { fm_step(&mut engine, &mut audio) };
            assert!(frames >= 0);
            let pcm = unsafe { slice::from_raw_parts(audio, frames as usize * 2) };
            for sample in pcm {
                peak = peak.max(i32::from(*sample).abs());
            }
        }
        assert!(peak > 128);
        eprintln!("Saved T3 sound played after boot, peak {peak} PCM");
    }
}
