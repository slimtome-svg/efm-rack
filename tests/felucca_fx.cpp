#define osdialog_prompt test_felucca_prompt
#include "../src/module.cpp"
#undef osdialog_prompt
#include <cassert>
#include <iostream>

static const char *input = "37%";
char *test_felucca_prompt(osdialog_message_level, const char *, const char *) {
  return strdup(input);
}

int main(int argc, char **argv) {
  assert(argc == 2 || argc == 3);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path = argv[1];
  pluginInstance = &plugin;
  FM1 m;
  m.stop = true;
  m.worker.join();
  m.worker = std::thread([] {});
  const std::string path = argc == 3 ? argv[2] : plugin.path + "/Firmwares/Felucca 1.8.3.fwsc";
  const bool clipper = system::getFilename(path) == "Clipper 1.3.1.fwsc";
  auto bytes = m.readBytes(path);
  assert(m.load("Felucca", bytes));
  Screen screen;
  screen.m = &m;
  screen.box.size = {287, 121};
  screen.step();
  auto run = [&](int slices) {
    for (int i = 0; i < slices; ++i) {
      const int16_t *audio;
      assert(fm_step(m.core, &audio) >= 0);
      m.advancePreset();
      m.advanceShortcuts();
      m.advanceFeluccaValue();
    }
  };
  auto refresh = [&] {
    screen.paintedGeneration = m.generation;
    screen.paintedFeluccaFx = fm_felucca_fx_view(m.core);
    screen.paintedFeluccaLayout = fm_felucca_fx_layout(m.core);
  };
  auto at = [&](int x, int y) {
    return Vec{screen.width() + x * 121.f / 240, y * 121.f / 240};
  };
  auto press = [&](Vec pos) {
    widget::EventContext ctx;
    Screen::ButtonEvent e{};
    e.context = &ctx;
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    e.action = GLFW_PRESS;
    e.pos = pos;
    screen.onButton(e);
    if (ctx.consumed) {
      Screen::DragStartEvent start{};
      start.button = e.button;
      screen.onDragStart(start);
    }
    return ctx.consumed;
  };
  auto move = [&](float x, float y) {
    Screen::DragMoveEvent e{};
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    e.mouseDelta = {x, y};
    screen.onDragMove(e);
  };
  auto end = [&] {
    Screen::DragEndEvent e{};
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    screen.onDragEnd(e);
  };
  auto type = [&](int rail, const char *value) {
    input = value;
    assert(press(at(31 + rail * 59, 49)));
    assert(m.feluccaValue.track);
    end();
    for (int i = 0; m.feluccaValue.track && i < 120; ++i) run(350);
    assert(!m.feluccaValue.track && !*m.feluccaNotice);
    run(1800);
  };
  auto read = [&](int track, int id, bool global) {
    const uint8_t op = global ? 2 : 31;
    const uint8_t args[]{uint8_t(track), uint8_t(id)};
    fm_editor_send(m.core, op, args, sizeof args);
    for (int i = 0; i < 100; ++i) {
      run(100);
      uint8_t data[4]{};
      if (fm_editor_reply(m.core, op, data, 4) == 4) {
        assert(data[0] == track && data[1] == id && data[3] == 64);
        return int(data[2]);
      }
    }
    assert(false);
    return -1;
  };
  auto param = [&](int track, int rail) { return read(track, 33+rail, false); };
  auto selected = [&] {
    fm_editor_send(m.core, 27, nullptr, 0);
    for (int i = 0; i < 75; ++i) {
      run(100);
      uint8_t data[8]{};
      if (fm_editor_reply(m.core, 27, data, sizeof data) > 0)
        return int(data[0]);
    }
    assert(false);
    return -1;
  };
  run(68000);
  if (system::getFilename(path) == "bgirl-fm1-v0.0.2.fwsc") {
    auto fx = [&] {
      fm_key(m.core, 2, true);
      run(1000);
      fm_key(m.core, 2, false);
      run(5000);
    };
    auto caps = [&] {
      std::array<uint16_t, 57600> frame{};
      fm_lcd(m.core, frame.data());
      std::array<int, 4> result{};
      for (int rail = 0; rail < 4; ++rail) {
        for (int x = 80; x < 228; ++x) {
          if (frame[(59 + rail * 23) * 240 + x] == 0xef1a) {
            result[rail] = x;
            break;
          }
        }
      }
      return result;
    };
    fx();
    for (int track = 0; track < 6; ++track) {
      refresh();
      assert(screen.paintedFeluccaLayout == 5 && screen.paintedFeluccaFx == track + 1);
      assert(!press(at(44, 60)) && !press(at(140, 155)));
      for (int rail = 0; rail < 4; ++rail) {
        const auto before = caps();
        assert(before[rail] && press(at(before[rail], 59 + rail * 23)));
        move(-100, 0);
        run(24000);
        const int minimum = caps()[rail];
        move(0, -60);
        run(6200);
        assert(caps()[rail] == minimum);
        move(100, 0);
        run(24000);
        const int maximum = caps()[rail];
        assert(maximum - minimum > 125);
        move(-14, 0);
        run(8500);
        const auto after = caps();
        assert(after[rail] < maximum && after[rail] > minimum);
        for (int peer = 0; peer < 4; ++peer)
          if (peer != rail) assert(after[peer] == before[peer]);
        end();
      }
      if (track < 5) {
        assert(press(at(140, 59)));
        fm_enc(m.core, 1, 1);
        run(6500);
        move(20, 0);
        assert(!screen.draggingFeluccaFx);
        end();
      }
    }
    assert(press(at(140, 59)));
    fx();
    move(20, 0);
    assert(!screen.draggingFeluccaFx && !fm_felucca_fx_view(m.core) && !press(at(140, 59)));
    std::vector<uint16_t> otherPages;
    for (int page = 2; page < 11; ++page) {
      fx();
      refresh();
      if (screen.paintedFeluccaLayout != 5 || screen.paintedFeluccaFx <= 6 ||
          std::find(otherPages.begin(), otherPages.end(), screen.paintedFeluccaFx) != otherPages.end()) continue;
      const auto before = caps();
      int edited = 0;
      for (int rail = 0; rail < 4; ++rail) {
        const auto pos = at(138, 59 + rail * 23);
        const bool armed = press(pos);
        assert(armed == (before[rail] != 0));
        if (!armed) continue;
        move(-90, 0);
        run(24500);
        const auto minimum = caps()[rail];
        move(90, 0);
        run(24500);
        const auto maximum = caps()[rail];
        if (maximum <= minimum) std::cerr << "BGIRL token " << screen.paintedFeluccaFx << " rail " <<
          rail << " before " << before[rail] << " min " << minimum << " max " << maximum << std::endl;
        assert(maximum > minimum);
        end();
        ++edited;
      }
      assert(edited);
      otherPages.push_back(screen.paintedFeluccaFx);
    }
    assert(otherPages.size() == 3); // Delay, Reverb and Chorus have native rails in the default Effects family.
    std::cout << "PASS bgirl native horizontal rails, first FX page on six tracks and Delay/Reverb/Chorus\n";
    return 0;
  }
  if (clipper) {
    assert(m.nativeCatalog);
    const auto &group = m.nativeCatalog->groups.front();
    const auto item = std::find_if(group.items.begin(), group.items.end(), [](const native_browser::Item &entry) {
      return std::string(entry.name) == "DRONE";
    });
    assert(item != group.items.end() && item->id == 5);
    screen.chooseNative(*item);
    for (int i=0; i<100 && m.requestedSlot>=0; ++i) run(300);
    assert(m.requestedSlot < 0 && m.selectedNative == 5);
  }
  refresh();
  assert(!press(at(31, 130)) && !m.usbAttached);
  m.applyShortcut(4, true); // Physical D opens native FX.
  run(1000);
  m.applyShortcut(4, false);
  run(7000);
  refresh();
  assert(screen.paintedFeluccaFx == 1 && !m.usbAttached);
  assert(!press(at(56, 140)) && !press(at(31, 200)));
  for (const auto *bad : {"", "-1", "101", "37.5", "37%foo", "foo", "1000"})
    assert(Screen::feluccaPercent(bad) == -1);
  assert(Screen::feluccaPercent(" 37 % ") == 37);

  type(0, "37%");
  assert(param(0, 0) == 47 && selected() == 0);
  for (int rail = 0; rail < 4; ++rail) {
    type(rail, "50");
    assert(param(0, rail) == 64);
    const int peer = param(0, (rail + 1) % 4);
    const int other = param(1, rail);
    std::array<uint16_t,57600> before{}, after{};
    fm_lcd(m.core, before.data());
    assert(press(at(31 + rail * 59, 140)));
    move(40, 0); // Horizontal motion has no effect.
    run(1700);
    assert(param(0, rail) == 64);
    move(0, -8);
    run(6000);
    const int higher = param(0, rail);
    assert(higher > 64);
    fm_lcd(m.core, after.data());
    assert(before != after);
    move(0, 8);
    run(6000);
    assert(param(0, rail) < higher);
    move(0, -420);
    run(22000);
    assert(param(0, rail) == 127);
    move(0, 6);
    run(6500);
    assert(param(0, rail) < 127);
    move(0, 420);
    run(22000);
    assert(param(0, rail) == 0);
    move(0, -6);
    run(6500);
    assert(param(0, rail) > 0);
    end();
    const int stopped = param(0, rail);
    move(0, -10);
    run(6500);
    assert(param(0, rail) == stopped && param(0, (rail + 1) % 4) == peer &&
           param(1, rail) == other && selected() == 0);
  }

  if (clipper) {
    assert(selected()==0 && m.selectedNative==5);
    fm_key(m.core, 2, true);
    run(128);
    fm_key(m.core, 2, false);
    run(7200);
    assert(!fm_felucca_fx_view(m.core) && !press(at(31, 140)));
    std::cout << "PASS Clipper DRONE through the preset browser and D, all four sliders and exact 37%\n";
    return 0;
  }
  // Switching tracks invalidates the old painted hit and any active gesture.
  assert(press(at(31, 140)));
  fm_enc(m.core, 1, 1);
  run(7200);
  assert(fm_felucca_fx_view(m.core) == 2);
  assert(!press(at(31, 140)));
  move(0, -15);
  run(7200);
  assert(!screen.draggingFeluccaFx && selected() == 1);
  refresh();
  type(0, "37");
  assert(param(1, 0) == 47 && selected() == 1);
  if (argc == 3) {
    const int trackCount = screen.paintedFeluccaLayout == 3 ? 6 : 4;
    for (int track = 2; track < trackCount; ++track) {
      fm_enc(m.core, 1, 1);
      run(7200);
      refresh();
      assert(screen.paintedFeluccaFx == track + 1 && selected() == track);
      type(2, "37");
      assert(param(track, 2) == 47);
    }
    std::cout << "PASS " << system::getFilename(path)
              << " four FX sliders, exact 37%, bounds, and all " << trackCount
              << " track selections\n";
    return 0;
  }
  fm_key(m.core, 2, true);
  run(128);
  fm_key(m.core, 2, false);
  run(7200);
  assert(!fm_felucca_fx_view(m.core) && !press(at(31, 140)));
  std::cout << "PASS native Felucca four-slider drag, exact 37%, bounds and reversal, "
               "track isolation, stale/outside hits and untouched page selection\n";
}
