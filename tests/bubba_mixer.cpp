#include "../src/module.cpp"
#include <fstream>
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 4);
  const int theme = 0;
  const std::string engine = argv[2];
  const bool baile = engine == "baile";
  const bool melodee = engine == "melodee";
  const bool skiff = engine == "skiff";
  const bool skiffMixerTheme = engine == "skiff-mixer-theme";
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path=argv[3];
  pluginInstance=&plugin;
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
    run(engine == "baud-sliders" ? 128 : 1000);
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
  if (engine == "bubba")
    fm_usb(m.core);
  run(68000);
  if (engine == "bubba")
    assert(fm_usb_ready(m.core));
  if (theme != 0) {
    assert(skiff || skiffMixerTheme);
    fm_key(m.core,8,true);
    run(19000);
    fm_key(m.core,8,false);
    run(6500);
    for (int i = 0; i < theme; ++i) tap(1);
    tap(8);
  }
  if (engine == "bubba") {
    refresh();
    assert(screen.paintedFeluccaLayout==99);
    assert(!press(215,42));
    auto rails=[&] {
      std::array<int,6> levels{};
      for(int row=0;row<6;row++) {
        const auto rail=pixels(200,38+16*row,225,38+16*row);
        for(auto p:rail) levels[row]+=p!=0x10c4;
      }
      return levels;
    };
    for (int row=0;row<6;++row) {
      refresh();
      auto before=rails();
      const int y=38+16*row;
      assert(press(215,y));
      move(-24,0,28000);
      const auto low=rails();
      move(24,0,28000);
      const auto high=rails();
      end();
      std::cout<<"Row "<<row+1<<" before "<<before[row]<<" low "<<low[row]<<" high "<<high[row]<<std::endl;
      assert(high[row]>low[row]);
      for(int peer=0;peer<6;peer++) if(peer!=row)
        assert(low[peer]==before[peer] && high[peer]==before[peer]);
    }
    tap(7);
    refresh();
    assert(screen.paintedFeluccaLayout!=99 && !press(215,38));
    std::cout << "PASS six Bubba level rails, reversal, passive meters, neighbor guards and page exit\n";
  }
}
