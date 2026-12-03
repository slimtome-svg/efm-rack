#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 2);
  rack::Context context;
  rack::contextSet(&context);
  FM1 m;
  m.stop = true;
  m.worker.join();
  m.worker = std::thread([] {});
  assert(m.load("Baud Girl FM-1+VA 102", FM1::readBytes(argv[1])));
  Screen screen;
  screen.m = &m;
  screen.box.size = {287, 121};
  screen.paintedGeneration = m.generation;
  auto run = [&](int slices) {
    const int16_t *audio;
    for (int i = 0; i < slices; ++i) {
      assert(fm_step(m.core, &audio) >= 0);
      m.advanceShortcuts();
    }
  };
  auto tap = [&](int key) {
    fm_key(m.core, key, true);
    run(128);
    fm_key(m.core, key, false);
    run(7200);
  };
  auto view = [&]() { return fm_baud_fx_view(m.core); };
  auto selected = [&](uint32_t v) { return int(v & 7); };
  auto first = [&](uint32_t v) { return int((v >> 3) & 3); };
  auto row = [&](uint32_t v, int i) { return int((v >> (5 + 4 * i)) & 15); };
  auto aim = [&](int i) {
    assert(view());
    const int delta = i - selected(view());
    if (delta) {
      fm_enc(m.core, 0, delta);
      run(7200);
    }
    assert(view() && selected(view()) == i);
  };
  auto pos = [&](int i, float x) {
    return Vec{screen.width() + x * screen.box.size.y / 240.f,
               (60.f + 40.f * i) * screen.box.size.y / 240.f};
  };
  auto expectClick = [&](int target, float x) {
    const uint32_t before = view();
    assert(before);
    const int i = target - first(before);
    assert(i >= 0 && i < 5);
    screen.paintedBaudFx = before;
    assert(screen.clickBaudFx(pos(i, x)));
    assert(!screen.clickBaudFx(pos(i, x)));
    run(8500);
    const uint32_t after = view();
    assert(after && selected(after) == target && first(after) == first(before));
    for (int j = 0; j < 5; ++j) {
      if (row(after, j) != (row(before, j) ^ (i == j ? 8 : 0)))
        std::cerr << "Target " << target << "; row " << j << "; old "
                  << row(before,j) << "; current " << row(after,j) << '\n';
      assert(row(after, j) == (row(before, j) ^ (i == j ? 8 : 0)));
    }
    // No second encoder action after the LCD confirmation.
    run(2000);
    assert(view() == after);
  };
  run(68000);
  for (int b : {0xc0, 3}) fm_byte(m.core, b);
  run(3500);
  assert(!view());
  auto shortcut = [&](int button, int duration) {
    m.applyShortcut(button, true);
    run(duration);
    m.applyShortcut(button, false);
    run(7200);
  };
  shortcut(2, 1200);
  const uint32_t initial = view();
  assert(initial);
  screen.paintedBaudFx = initial;
  assert(!screen.clickBaudFx({screen.width() + 10, 6}));  // Heading
  assert(!screen.clickBaudFx(pos(0, 239)));                 // Scrollbar
  assert(!screen.clickBaudFx({screen.width() - 1, 30})); // Rack controls
  screen.infoOpen = true;
  assert(!screen.clickBaudFx(pos(0, 200)));
  screen.infoOpen = false;

  for (int effect = 0; effect < 7; ++effect) {
    aim(effect);
    uint32_t before = view();
    assert(row(before, effect - first(before)) == effect);
    expectClick(effect, 200);  // Highlighted row, On/Off value.
    aim(effect == 6 ? 5 : effect + 1);
    assert(selected(view()) != effect && effect - first(view()) >= 0);
    expectClick(effect, 22);  // Unhighlighted row, effect name.
  }

  aim(0);
  screen.paintedBaudFx = view();
  aim(1);
  assert(!screen.clickBaudFx(pos(0, 200))); // Click on a stale frame.
  aim(0);
  fm_key(m.core, 3, true);
  run(300);
  assert(!screen.clickBaudFx(pos(0, 200))); // SEL held to reorder.
  fm_enc(m.core, 0, 1);
  run(7000);
  fm_key(m.core, 3, false);
  run(7200);
  assert(row(view(), 0) == 1 && row(view(), 1) == 0);
  expectClick(0, 200); // Reverb, now in Filter's previous row.
  expectClick(0, 22);  // Reverb off.

  screen.paintedBaudFx = view();
  shortcut(2, 1200);
  assert(fm_baud_fx_detail(m.core));
  assert(!view() && !screen.clickBaudFx(pos(0, 200)));
  std::array<uint16_t, 57600> detail{}, adjusted{};
  fm_enc(m.core, 0, 2);
  run(7200);
  fm_lcd(m.core, detail.data());
  fm_enc(m.core, 1, 4);
  run(7200);
  fm_lcd(m.core, adjusted.data());
  if (detail == adjusted) {
    fm_enc(m.core, 1, -4);
    run(7200);
    fm_lcd(m.core, adjusted.data());
  }
  assert(detail != adjusted && !view());
  shortcut(2, 1); // A very brief Rack click still sends a complete native tap.
  assert(view());
  screen.paintedBaudFx = view();
  tap(7);
  assert(!view() && !screen.clickBaudFx(pos(3, 200)));
  tap(8);
  assert(!view() && !screen.clickBaudFx(pos(0, 200)));
  shortcut(2, 1200);
  aim(2); // Delay.
  shortcut(2, 1200);
  assert(fm_baud_fx_detail(m.core));
  const Module::ProcessArgs args{44100, 1.f / 44100, 0};
  m.params[1].setValue(126);
  m.process(args);
  assert(m.events.empty());
  auto moveRate = [&](int position, int expected) {
    m.params[1].setValue(position);
    m.process(args);
    assert(m.events.size() == 1);
    const auto event = m.events.shift();
    assert(event.type == 1 && event.id == 3 && event.value == expected);
    m.applyEvent(event);
    run(9000);
  };
  moveRate(134, 8);
  moveRate(146, 12);
  fm_lcd(m.core, detail.data());
  moveRate(137, -9); // Reverse while still above the previous Rack endpoint.
  fm_lcd(m.core, adjusted.data());
  assert(detail != adjusted);
  std::cout << "PASS on/off for all seven effects, highlighted and unhighlighted, "
               "including scrolling, reorder, native parameter access, ignored clicks and Delay Rate past +128\n";
}
