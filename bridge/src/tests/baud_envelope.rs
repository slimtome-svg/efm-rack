use super::*;

#[test]
#[ignore]
fn baud_envelope_timing() {
    let pkg = std::fs::read(std::env::var("FM1_BAUD_TEST_PACKAGE").unwrap()).unwrap();
    let mut attacks = vec![];
    let mut releases = vec![];
    for (attack, release) in [(0, 0), (127, 0), (0, 127)] {
        let engine = unsafe { &mut *fm_open(pkg.as_ptr(), pkg.len(), ptr::null(), 0, 240) };
        let run = |e: &mut Engine, slices| {
            let mut peak = 0;
            let mut ptr = ptr::null();
            for _ in 0..slices {
                let n = unsafe { fm_step(e, &mut ptr) };
                assert!(n >= 0);
                if n > 0 {
                    let pcm = unsafe { slice::from_raw_parts(ptr, 2*n as usize) };
                    peak = pcm.iter().fold(peak, |p, &v| p.max(i32::from(v).abs()));
                }
            }
            peak
        };
        let midi = |e: &mut Engine, message: &[u8]| {
            for &value in message {
                fm_byte(e, value);
            }
        };
        run(engine, 68_000);
        midi(engine, &[0xc0, 3]);
        run(engine, 4_000);
        fm_key(engine, 4, true);
        run(engine, 180);
        fm_key(engine, 4, false);
        run(engine, 7_000);
        let values = |e: &Engine| {
            (0..5).map(|row| {
                let text = |address: u32| {
                    let bytes = (0..24).map(|i| e.m.soc.ram.read8(address+i))
                        .take_while(|&b| b != 0).collect::<Vec<_>>();
                    String::from_utf8_lossy(&bytes).into_owned()
                };
                (text(0x6a9a0 + 0x540 * row), text(0x6aaa0 + 0x540 * row))
            }).collect::<Vec<_>>()
        };
        if attack == 127 {
            let token = fm_felucca_fx_view(engine);
            assert_eq!(fm_felucca_fx_layout(engine), 90);
            assert!(fm_mixer_slider_drag(engine, 90, token, 1, 0, 170));
            run(engine, 46_000);
            eprintln!("drag to high endpoint {:?}",values(engine));
        }
        midi(engine, &[0xb0, 73, attack, 0xb0, 75, 0, 0xb0, 70, 127, 0xb0, 72, release]);
        run(engine, 3_000);
        eprintln!("CC attack {attack}, release {release}: {:?}", values(engine));
        midi(engine, &[0x90, 60, 110]);
        let onset = (0..6).map(|_| run(engine, 500)).collect::<Vec<_>>();
        run(engine, 72_000);
        midi(engine, &[0x80, 60, 0]);
        let tail = (0..8).map(|_| run(engine, 500)).collect::<Vec<_>>();
        eprintln!("attack {attack} release {release}: onset {onset:?}; tail {tail:?}");
        attacks.push(onset);
        releases.push(tail);
    }
    assert!(attacks[0][0] > attacks[1][0] * 2);
    assert!(releases[2][1..].iter().max().unwrap() > releases[0][1..].iter().max().unwrap());
}
