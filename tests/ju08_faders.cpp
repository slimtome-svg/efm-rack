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
  assert(m.load("mini-ju08", FM1::readBytes(argv[1])));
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
  auto cap = [&](int strip, int count) {
    std::array<uint16_t, 57600> frame{};
    fm_lcd(m.core, frame.data());
    const int x0 = strip * 240 / count, x1 = (strip+1) * 240 / count;
    const int w = std::min(x1-x0-14,32), x = x0 + (x1-x0)/2 - w/2;
    for (int y = 50; y <= 170; ++y) {
      const auto pos = frame.begin() + y * 240 + x;
      const auto color = *pos;
      if ((color == 0xfe25 || color == 0xef18) &&
          std::all_of(pos,pos+w,[&](uint16_t pixel) { return pixel == color; }) &&
          frame[(y+4)*240+x+w/2] == 0x0841) return y;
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
  int tested = 0;
  const int panels[] = {3,5,3,5,4,4,3,6,5};
  const int performance[] = {4,3,4,2,5,5,4,3,6,4,1};
  assert(!press(120,115));
  for (const int key : {6,7}) {
    const int *columns = key == 6 ? panels : performance;
    const int pages = key == 6 ? 9 : 11;
    for (int page = 0; page < pages; ++page) {
      tap(key);
      refresh();
      const int count = columns[page];
      for (int strip = 0; strip < count; ++strip) {
        const int x = (strip*240/count+(strip+1)*240/count)/2;
        const int before = cap(strip,count);
        assert(press(x, 100) == bool(before));
        if (!before) continue;
        move(110,24500);
        const int minimum = cap(strip,count);
        if (minimum < before) {
          std::cerr << "JU08 button " << key << " page " << page << " strip " << strip
                    << " cap " << before << " to " << minimum
                    << " native layout " << int(fm_felucca_fx_layout(m.core)) << std::endl;
          std::array<uint16_t, 57600> frame{};
          fm_lcd(m.core, frame.data());
          for (int y = 156; y <= 183; ++y)
            std::cerr << y << " " << std::hex << frame[y*240+x-8] << " " << frame[y*240+x]
                      << std::dec << "\n";
        }
        assert(minimum >= before);
        move(-110,24500);
        const int maximum = cap(strip,count);
        assert(maximum && maximum < minimum);
        move(15,9000);
        assert(cap(strip,count) > maximum);
        end();
        ++tested;
      }
      std::cout << "mini-ju08 button " << key << " page " << page << " passed" << std::endl;
    }
  }
  tap(6);
  refresh();
  assert(press(120, 100));
  fm_enc(m.core, 1, 1);
  run(4600);
  move(-50,6800);
  assert(!screen.draggingFeluccaFx);
  std::cout << "PASS mini-ju08 " << tested << " discrete rail locations, native values and layer guard\n";
}
