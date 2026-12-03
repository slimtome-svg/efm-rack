#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 3);
  const std::string engine = argv[2];
  const bool polly = engine == "polly";
  const bool skiff = engine == "skiff";
  const bool oberVave = engine == "obervave";
  const bool tribe = engine == "tribe";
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
    run(128);
    fm_key(m.core, key, false);
    run(6500);
  };
  auto refresh = [&] {
    screen.paintedGeneration = m.generation;
    screen.paintedFeluccaFx = fm_felucca_fx_view(m.core);
    screen.paintedFeluccaLayout = fm_felucca_fx_layout(m.core);
  };
  auto patch = [&](int x, int y, bool horizontal) {
    if (engine == "x0x") run(22000); // X0X briefly overlays the mixer with the native knob value.
    std::array<uint16_t, 57600> frame{};
    fm_lcd(m.core, frame.data());
    std::vector<uint16_t> pixels;
    const int radius = horizontal ? 3 : 48;
    for (int dy = -radius; dy <= radius; ++dy)
      for (int dx = -9; dx <= 9; ++dx)
        pixels.push_back(frame[(y+dy)*240 + x+dx]);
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
  assert(!press(100, 216));
  if (!tribe) tap(skiff ? 7 : oberVave ? 8 : 5);
  const int first = polly ? 6 : skiff ? 11 : oberVave ? 12 : tribe ? 13 : 8;
  const int last = polly ? 7 : skiff ? 11 : oberVave ? 12 : tribe ? 13 : 10;
  for (int page = first; page <= last; ++page) {
    refresh();
    assert(screen.paintedFeluccaFx == 1 && screen.paintedFeluccaLayout == page);
    assert(!press(100, 215));
    const int count = (polly || tribe) ? 10 : skiff ? 6 : oberVave ? 4 : page == 8 ? 5 : 11;
    static const int pollyCenters[] = {13,36,59,82,105,128,151,174,201,224};
    for (int strip = 0; strip < count; ++strip) {
      const int center = polly ? pollyCenters[strip] : skiff ? 20 + 39*strip :
                         oberVave ? 33 + 60*strip : tribe ? 8 + 24*strip : page == 8 ? 19 + 38*strip : 13+21*strip;
      for (int knob = 0; knob < (page == 8 || skiff || oberVave || tribe ? 1 : 2); ++knob) {
        const bool pan = knob == 1 && page != 7;
        const int x = page == 7 ? center + (knob ? 5 : -4) : center;
        const int y = pan ? polly ? 109 : 144 : skiff ? 152 : oberVave ? 171 :
                      page == 8 ? 53 : polly ? 67 : tribe ? 82 : 79;
        assert(press(x, y));
        assert(screen.dragStrip == strip && screen.dragKnob == knob);
        move(pan ? -100 : 0, pan ? 0 : 100, 24500);
        assert(screen.draggingFeluccaFx);
        const auto minimum = patch(center, y, pan);
        move(pan ? 100 : 0, pan ? 0 : -100, 24500);
        assert(screen.draggingFeluccaFx);
        const auto maximum = patch(center, y, pan);
        if (minimum == maximum) std::cerr << "unchanged page=" << page << " strip=" << strip << " knob=" << knob << std::endl;
        assert(minimum != maximum);
        move(pan ? -20 : 0, pan ? 0 : 20, 9000);
        assert(patch(center, y, pan) != maximum);
        end();
      }
    }
    std::cout << argv[2] << " page " << page << " passed " << count << " strips" << std::endl;
    if (oberVave || skiff || tribe) tap(oberVave ? 8 : 7);
    else {
      fm_enc(m.core, 0, 1);
      run(6500);
    }
    assert(!press(13,60)); // A stale mixer page cannot edit the newly selected screen.
  }
  if (engine == "x0x" || polly) {
    tap(2);
    refresh();
    assert(!press(13,60)); // Effects displays send levels while editing occurs elsewhere.
  }
  std::cout << "PASS " << engine << " mixer rails and page guards\n";
}
