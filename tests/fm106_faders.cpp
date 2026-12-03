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
  assert(m.load("fm106", FM1::readBytes(argv[1])));
  Screen screen;
  screen.m = &m;
  screen.box.size = {287, 121};
  auto run = [&](int slices) {
    while (slices-- > 0) {
      const int16_t *audio;
      assert(fm_step(m.core, &audio) >= 0);
    }
  };
  auto tap = [&](int key) {
    fm_key(m.core, key, true);
    run(128);
    fm_key(m.core, key, false);
    run(6500);
  };
  auto refresh = [&] {
    screen.paintedGeneration = m.generation;
    screen.paintedFeluccaFx = fm_felucca_fx_view(m.core);
    screen.paintedFeluccaLayout = fm_felucca_fx_layout(m.core);
  };
  auto cap = [&](int knob, bool seq) {
    std::array<uint16_t, 57600> frame{};
    fm_lcd(m.core, frame.data());
    const int x = 25 + 58 * knob;
    for (int y = seq ? 200 : 92; y <= (seq ? 225 : 122); ++y) {
      if (std::all_of(frame.begin()+y*240+x, frame.begin()+y*240+x+18,
                    [](uint16_t color) { return color == 0xf363; })) return y;
    }
    return 0;
  };
  auto press = [&](int x, int y) {
    widget::EventContext ctx;
    Screen::ButtonEvent e{};
    e.context = &ctx;
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    e.action = GLFW_PRESS;
    e.pos = {screen.width() + x * 121.f / 240.f, y * 121.f / 240.f};
    screen.onButton(e);
    if (ctx.consumed) {
      Screen::DragStartEvent start{};
      start.button = e.button;
      screen.onDragStart(start);
    }
    return ctx.consumed;
  };
  auto move = [&](float y, int slices) {
    Screen::DragMoveEvent e{};
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    e.mouseDelta = {0.f, y};
    screen.onDragMove(e);
    run(slices);
  };
  auto end = [&] {
    Screen::DragEndEvent e{};
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    screen.onDragEnd(e);
  };
  run(68000);
  const unsigned masks[] = {15,13,0,15,15,3,4,8,14,14,14,15};
  int tested = 0;
  for (int page = 0; page < 12; ++page) {
    const bool seq = page == 11;
    refresh();
    assert(screen.paintedFeluccaFx == (masks[page] != 0));
    for (int knob = 0; knob < 4; ++knob) {
      const int x = 34 + knob * 58;
      const int y = seq ? 211 : 110;
      assert(!press(x, 170));
      if (!(masks[page] & (1 << knob))) {
        assert(!press(x,y));
        continue;
      }
      const int before = cap(knob,seq);
      assert(before && press(x,y));
      move(100,24500);
      const int minimum = cap(knob,seq);
      assert(minimum >= before);
      move(-100,24500);
      const int maximum = cap(knob,seq);
      if (!(maximum && maximum < minimum))
        std::cerr << "page " << page << " knob " << knob << " before/min/max " << before << "," << minimum << "," << maximum << std::endl;
      assert(maximum && maximum < minimum);
      move(12,6500);
      const int reversed = cap(knob,seq);
      if (!(reversed > maximum && reversed <= minimum))
        std::cerr << "page " << page << " knob " << knob << " cap bounds " << minimum << "," << maximum << "," << reversed << std::endl;
      assert(reversed > maximum && reversed <= minimum);
      end();
      ++tested;
    }
    if (!seq) {
      fm_enc(m.core,0,1);
      run(5200);
      assert(!press(34,110));
    }
    std::cout << "fm106 page " << page << " passed" << std::endl;
  }
  tap(11);
  refresh();
  assert(!press(92,211));
  assert(tested == 32);
  std::cout << "PASS fm106 sound and sequencer faders, limits, reversal and page guards\n";
}
