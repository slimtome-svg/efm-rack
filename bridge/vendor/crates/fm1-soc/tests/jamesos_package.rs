//! End-to-end regression with a user-supplied FM-1 1.0.1 package.
//! JAMESOS_FWSC=/path/to/file cargo test --release -p fm1-soc --test jamesos_package -- --ignored --nocapture
use fm1_soc::{machine::{Machine, Options}, Action};

#[test]
#[ignore = "requires a JamesOS 1.0.1 build 3597 FM-1 package"]
fn stock_import_renders_and_responds_to_a_key() {
    let path = std::env::var_os("JAMESOS_FWSC").expect("set JAMESOS_FWSC");
    let package = std::fs::read(path).expect("read firmware");
    let opts = Options { mhz: 240, jit: true, lcd_timed: true, ..Options::default() };
    let stock = fm1_soc::stock_from_package(&package, None).expect("unpack firmware");
    assert_eq!(stock.identity, "FM-1_9673597");
    let mut machine = Machine::from_stock(stock, &opts);
    machine.soc.periph.apply(&Action::Adc { ch: 4, value: 1000 });
    let mut pressed = false;
    let mut quiet_frames = 0;
    let mut quiet_peak = 0;
    let mut held_frames = 0;
    let mut held_peak = 0;
    for _ in 0..300_000 {
        let ms = machine.soc.periph.ms();
        if ms >= 4900 {
            break;
        }
        if !pressed && ms >= 3500 {
            machine.soc.periph.apply(&Action::Key { id: 21, down: true });
            pressed = true;
        }
        machine.soc.periph.audio.clear();
        machine.run(20_000).expect("guest halted");
        let pcm = &machine.soc.periph.audio;
        let peak = pcm.iter().map(|&s| i32::from(s).abs()).max().unwrap_or(0);
        if (2500..3400).contains(&ms) {
            quiet_frames += pcm.len() / 2;
            quiet_peak = quiet_peak.max(peak);
        }
        if (3650..4900).contains(&ms) {
            held_frames += pcm.len() / 2;
            held_peak = held_peak.max(peak);
        }
    }
    let pixels = machine.soc.lcd.fb.iter().filter(|&&p| p != 0).count();
    eprintln!("nonblack pixels {pixels}, idle frames {quiet_frames} peak {quiet_peak}, held frames {held_frames} peak {held_peak}");
    assert!(machine.soc.periph.ms() >= 4900, "guest stopped advancing");
    assert!(pixels > 0 && quiet_frames > 0 && held_frames > 0);
    assert_eq!(quiet_peak, 0, "unexpected audio before the keypress");
    assert!(held_peak > 0, "keypress produced silence");
}
