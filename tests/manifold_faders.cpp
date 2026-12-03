#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 3);
  const int group = std::stoi(argv[2]);
  assert(group >= 0 && group <= 9);
  rack::Context context;
  rack::contextSet(&context);
  FM1 m;
  m.stop = true;
  m.worker.join();
  m.worker = std::thread([] {});
  assert(m.load("manifold", FM1::readBytes(argv[1])));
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
  const int counts[] = {1,2,4,5,25,4,7,8,4,9};
  const int buttons[] = {255,3,4,6,11,10,5,2,7,8};
  if (group) tap(buttons[group]);
  int checked = 0, nonSliders = 0;
  for (int page = 0; page < counts[group]; ++page) {
    refresh();
    assert(!press(100,40));
    if (group == 9 && (page == 2 || page == 3))
      assert(screen.paintedFeluccaLayout == 0); // CPU meters
    for (int rail = 0; rail < 4; ++rail) {
      const int x = group ? 104 : 50 + (rail % 2) * 120;
      const int y = group ? 61 + 36*rail : 154 + (rail / 2)*16;
      if (!press(x,y)) {
        ++nonSliders;
        continue;
      }
      assert(screen.dragStrip == rail && screen.dragHorizontal);
      const int left = group ? 32 : 40 + (rail % 2)*120;
      const int right = left + (group ? 202 : 74);
      const bool wrappingTheme = group == 9 && page == 0 && rail == 0;
      move(wrappingTheme ? -4 : -105,0,21500);
      const auto minimum = pixels(left,y-1,right,y+1);
      move(wrappingTheme ? 4 : 105,0,21500);
      const auto maximum = pixels(left,y-1,right,y+1);
      if (minimum == maximum)
        std::cerr << "Manifold group " << group << " page " << page << " rail " << rail << std::endl;
      assert(maximum != minimum);
      end();
      ++checked;
    }
    if (page + 1 < counts[group]) {
      fm_enc(m.core,0,1);
      run(6500);
    }
  }
  assert(checked);
  std::cout << "PASS Manifold group " << group << " " << checked << " rails, " <<
    nonSliders << " passive controls across " << counts[group] << " pages\n";
}
