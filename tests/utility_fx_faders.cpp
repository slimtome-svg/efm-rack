#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 3);
  const std::string engine = argv[2];
  const bool hera = engine == "hera";
  rack::Context context;
  rack::contextSet(&context);
  FM1 m;
  m.stop = true;
  m.worker.join();
  m.worker = std::thread([] {});
  assert(m.load(argv[2], FM1::readBytes(argv[1])));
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
    run(1000);
    fm_key(m.core, key, false);
    run(6500);
  };
  auto refresh = [&] {
    screen.paintedGeneration = m.generation;
    screen.paintedFeluccaFx = fm_felucca_fx_view(m.core);
    screen.paintedFeluccaLayout = fm_felucca_fx_layout(m.core);
  };
  auto pixels = [&](int x0, int y0, int x1, int y1) {
    std::array<uint16_t, 57600> frame{};
    fm_lcd(m.core, frame.data());
    std::vector<uint16_t> pixels;
    for (int y = y0; y <= y1; ++y)
      for (int x = x0; x <= x1; ++x)
        pixels.push_back(frame[y*240+x]);
    return pixels;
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
  auto move = [&](float x, float y, int slices) {
    Screen::DragMoveEvent e{};
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    e.mouseDelta = {x, y};
    screen.onDragMove(e);
    run(slices);
  };
  auto end = [&] {
    Screen::DragEndEvent e{};
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    screen.onDragEnd(e);
  };
  run(68000);
  auto exercise = [&](int y, int rail) {
    assert(press(100,y));
    assert(screen.dragStrip == rail && screen.dragHorizontal);
    move(-110,0,24500);
    const auto minimum = pixels(80,y-2,215,y+2);
    move(110,0,24500);
    const auto maximum = pixels(80,y-2,215,y+2);
    assert(maximum != minimum);
    move(-36,0,12000);
    assert(pixels(80,y-2,215,y+2) != maximum);
    end();
  };
  if (hera) {
    tap(2);
    refresh();
    assert(screen.paintedFeluccaLayout == 16);
    assert(!press(115,75)); // Delay Time is only a numeric value on this page.
    exercise(56,0);
    exercise(140,1);
    const auto level = pixels(88,137,216,144);
    exercise(162,2);
    assert(level == pixels(88,137,216,144)); // GLO + K4 edits time, not level.
    assert(!press(115,182));
    tap(8);
    assert(!press(115,56));
  } else {
    int tested = 0;
    for (int page = 0; page < 11; ++page) {
      refresh();
      assert(screen.paintedFeluccaLayout == (page == 9 ? 0 : 160 + page));
      assert(!press(100,106));
      for (int rail = 0; rail < 4; ++rail) {
        if (page == 9 || (page >= 6 && rail == 3)) {
          assert(!press(100,122 + 36*rail));
          continue;
        }
        exercise(122 + 36*rail,rail);
        ++tested;
      }
      fm_enc(m.core,0,1);
      run(6500);
      assert(!press(100,122));
      std::cout << "FM1 AMY page " << page << " passed" << std::endl;
    }
    assert(tested == 36);
  }
  std::cout << "PASS " << engine << " native Effects and parameter rails\n";
}
