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
  assert(m.load("zp12", FM1::readBytes(argv[1])));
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
  auto caps = [&] {
    std::array<uint16_t,57600> lcd{};
    fm_lcd(m.core, lcd.data());
    std::array<int,8> result{};
    for (int i = 0; i < 8; ++i) {
      for (int y = 105; y <= 147; ++y) if (lcd[y*240 + 18 + 29*i] == 0xd6db) {
        result[i] = y;
        break;
      }
      assert(result[i]);
    }
    return result;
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
  for (int bank = 0; bank < 2; ++bank) {
    if (bank) tap(3);
    refresh();
    assert(screen.paintedFeluccaFx == bank+1);
    assert(!press(18+29*(1-bank)*4, 120));
    assert(!press(18+29*bank*4, 180));
    for (int channel = bank*4; channel < bank*4+4; ++channel) {
      const auto before = caps();
      const int x = 18+29*channel;
      assert(press(x, before[channel]));
      move(-12, 7200);
      assert(caps()[channel] < before[channel]);
      move(100, 21000);
      assert(caps()[channel] == 144);
      move(-100, 21000);
      assert(caps()[channel] == 106);
      move(8, 7000);
      const auto after = caps();
      assert(after[channel] > 106);
      for (int peer = 0; peer < 8; ++peer)
        if (peer != channel) assert(before[peer] == after[peer]);
      end();
    }
  }
  assert(press(134,120));
  tap(2);
  assert(!fm_felucca_fx_view(m.core));
  move(-50,6500);
  assert(!screen.draggingFeluccaFx && !press(134,120) && !m.usbAttached);
  std::cout << "PASS zp12 eight native faders across both banks, direction, limits, peer isolation and page guard\n";
}
