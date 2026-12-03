#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 3 || argc == 4);
  const int theme = argc == 4 ? std::stoi(argv[3]) : 0;
  const std::string engine = argv[2];
  const bool baile = engine == "baile";
  const bool melodee = engine == "melodee";
  const bool skiff = engine == "skiff";
  const bool skiffMixerTheme = engine == "skiff-mixer-theme";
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
  run(68000);
  if (theme != 0) {
    assert(skiff || skiffMixerTheme);
    fm_key(m.core,8,true);
    run(19000);
    fm_key(m.core,8,false);
    run(6500);
    for (int i = 0; i < theme; ++i) tap(1);
    tap(8);
  }
  if (baile) {
    tap(8);
    tap(4);
    tap(4);
    refresh();
    assert(screen.paintedFeluccaLayout == 14);
    assert(!press(219,120)); // Master meter has no level fader.
    int tested = 0;
    for (int strip = 0; strip < 7; ++strip) {
      for (int which = strip < 6 ? 0 : 3; which < 4; ++which) {
        const bool horizontal = which != 0;
        const int x = 17 + strip*34;
        const int y = strip == 6 ? 193 : which == 0 ? 90 : which == 1 ? 173 : which == 2 ? 182 : 189;
        assert(press(x,y));
        assert(screen.dragStrip == strip && screen.dragKnob == which);
        move(horizontal ? -110 : 0, horizontal ? 0 : 110, 24500);
        const auto minimum = pixels(x-16, horizontal ? y-2 : 38, x+16, horizontal ? y+2 : 165);
        move(horizontal ? 110 : 0, horizontal ? 0 : -110, 24500);
        const auto maximum = pixels(x-16, horizontal ? y-2 : 38, x+16, horizontal ? y+2 : 165);
        if (minimum == maximum) std::cerr << engine << " strip " << strip << " control " << which << std::endl;
        assert(minimum != maximum);
        move(horizontal ? -18 : 0, horizontal ? 0 : 18, 9500);
        assert(pixels(x-16, horizontal ? y-2 : 38, x+16, horizontal ? y+2 : 165) != maximum);
        end();
        ++tested;
      }
    }
    assert(tested == 25);
    tap(8);
    assert(!press(17,90));
  } else if (skiffMixerTheme) {
    tap(7);
    refresh();
    assert(screen.paintedFeluccaLayout == 11);
    assert(!press(29,151)); // Independent output meter.
    for (int track : {0,5}) {
      const int x = 20 + 39 * track;
      assert(press(x,153) && !screen.dragHorizontal && screen.dragStrip == track);
      const auto rail = [&] { return pixels(x-6,126,x+4,179); };
      move(105,0,1000); // A horizontal move has no effect on a vertical fader.
      move(0,105,24000);
      const auto low = rail();
      move(0,-105,24000);
      assert(rail() != low);
      end();
    }
    run(6000);
    tap(2);
    refresh();
    assert(screen.paintedFeluccaLayout == 3 && screen.paintedFeluccaFx);
    for (int knob = 0; knob < 4; ++knob) {
      const int x = 31 + 59 * knob;
      assert(press(x,127) && !screen.dragHorizontal && screen.dragKnob == knob);
      const auto rail = [&] { return pixels(x-5,97,x+5,175); };
      move(0,90,21500);
      const auto low = rail();
      move(0,-90,21500);
      assert(rail() != low);
      end();
    }
    std::cout << "PASS Skiff theme " << theme << " Mixer levels and four Effects sends\n";
  } else if (skiff) {
    for (int i = 0; i < 3; ++i) {
      fm_enc(m.core,1,1);
      run(5300);
    }
    tap(6);
    for (int i = 0; i < 2; ++i) {
      fm_enc(m.core,0,1);
      run(5600);
    }
    for (bool laneMix : {false, true}) {
      refresh();
      if (screen.paintedFeluccaLayout != (laneMix ? 149 : 143))
        std::cerr << "Skiff theme " << theme << " got layout " << int(screen.paintedFeluccaLayout) << std::endl;
      assert(screen.paintedFeluccaLayout == (laneMix ? 149 : 143));
      assert(!press(27,192));
      for (int lane = 7; lane >= 0; --lane) {
        const int center = 17 + 29 * lane;
        for (int control = 0; control <= (laneMix ? 1 : 0); ++control) {
          const int y = control ? 167 : 130;
          assert(press(center,y));
          assert(screen.dragStrip == lane && screen.dragKnob == control);
          move(control ? -110 : 0, control ? 0 : 110, 24500);
          const auto minimum = pixels(center-9,control ? 163 : 100,center+9,control ? 171 : laneMix ? 158 : 180);
          move(control ? 110 : 0,control ? 0 : -110,24500);
          const auto maximum = pixels(center-9,control ? 163 : 100,center+9,control ? 171 : laneMix ? 158 : 180);
          if (minimum == maximum)
            std::cerr << "Skiff bank " << laneMix << " lane " << lane << " control " << control << std::endl;
          assert(minimum != maximum);
          move(control ? -20 : 0,control ? 0 : 20,9500);
          assert(pixels(center-9,control ? 163 : 100,center+9,control ? 171 : laneMix ? 158 : 180) != maximum);
          end();
        }
      }
      if (!laneMix) {
        fm_enc(m.core,0,1);
        run(6500);
      }
    }
    assert(press(17,130));
    fm_enc(m.core,1,1);
    run(6500);
    move(0,30,9500);
    assert(!screen.draggingFeluccaFx);
  } else if (engine == "maku") {
    const auto test = [&](int key) {
      refresh();
      assert(screen.paintedFeluccaLayout == (key ? 19 : 18));
      assert(!press(13,38)); // Scope.
      assert(!press(182,108)); // Kick pattern, or inactive space.
      for (int slider = key && key != 2 ? 4 : 0; slider < 7; ++slider) {
        refresh();
        const bool horizontal = slider >= 4;
        const int x = slider < 4 ? 16 + 29 * slider : slider == 5 ? 45 : 160;
        const int y = slider < 4 ? 82 : slider == 4 ? 94 : 214;
        assert(press(x,y));
        assert(screen.dragStrip == slider && screen.dragHorizontal == horizontal);
        const auto rail = [&] {
          return horizontal ? pixels(slider == 5 ? 8 : 129,y-1,slider == 5 ? 110 : 231,y+1)
                            : pixels(x-10,64,x+10,101);
        };
        move(horizontal ? -110 : 0,horizontal ? 0 : 110,24500);
        const auto minimum = rail();
        move(horizontal ? 110 : 0,horizontal ? 0 : -110,24500);
        const auto maximum = rail();
        if (minimum == maximum) std::cerr << "Maku held key " << key << " control " << slider << std::endl;
        assert(minimum != maximum);
        move(horizontal ? -22 : 0,horizontal ? 0 : 22,10500);
        assert(rail() != maximum);
        end();
      }
    };
    test(0);
    for (int key : {2,3,4,5,6,7,10,11,12}) {
      fm_key(m.core,key,true);
      run(9000);
      test(key);
      assert(press(165,94));
      fm_key(m.core,key,false);
      run(6500);
      move(25,0,9500);
      assert(!screen.draggingFeluccaFx);
      end();
    }
    std::cout << "PASS Maku: four level faders, three macros and 27 parameter rails in nine held views\n";
  } else if (engine == "hortator") {
    refresh();
    assert(screen.paintedFeluccaLayout == 17);
    assert(!press(192,71));
    for (int row = 7; row >= 0; --row) {
      const int y = 71 + 14 * row;
      const auto neighbors = [&](int y) {
        return pixels(203, y - 4, 236, y + 4);
      };
      const auto initial = neighbors(y);
      const int other = 71 + 14 * ((row + 1) % 8);
      const auto untouched = neighbors(other);
      assert(press(216,y) && screen.dragStrip == row && screen.dragHorizontal);
      move(-110,0,26000);
      const auto minimum = neighbors(y);
      if (minimum == initial) std::cerr << "Hortator row " << row << std::endl;
      assert(minimum != initial);
      move(110,0,26000);
      const auto maximum = neighbors(y);
      assert(maximum != minimum);
      assert(neighbors(other) == untouched);
      move(-22,0,10500);
      assert(neighbors(y) != maximum);
      end();
    }
    tap(2);
    refresh();
    assert(!press(216,71));
    std::cout << "PASS Hortator TRACKS: eight native level faders, reversal and target isolation\n";
  } else if (engine == "bgirl-stage" || engine == "bgirl-large" || engine == "bgirl-cut" || engine == "bgirl-large-cut") {
    const bool large = engine == "bgirl-large" || engine == "bgirl-large-cut";
    const bool cut = engine == "bgirl-cut" || engine == "bgirl-large-cut";
    if (large) {
      fm_key(m.core,8,true);
      run(19000);
      fm_key(m.core,8,false);
      run(6500);
      for (int row = 0; row < 2; ++row) {
        fm_enc(m.core,6,1);
        run(5000);
      }
      tap(1);
      tap(8);
    }
    const auto travel = [&](int x, int y, int strip, int knob) {
      refresh();
      if (!press(x,y)) std::cerr << "BGIRL layout " << int(screen.paintedFeluccaLayout) <<
        " y " << y << " x " << x << std::endl;
      assert(screen.draggingFeluccaFx && screen.dragHorizontal && screen.dragStrip == strip && screen.dragKnob == knob);
      const auto rail = [&] { return pixels(x-15,y-2,x+15,y+2); };
      move(-95,0,23200);
      const auto low = rail();
      move(95,0,23200);
      const auto high = rail();
      assert(high != low);
      move(-18,0,8500);
      assert(rail() != high);
      end();
    };
    if (!cut) {
      tap(8);
      refresh();
      assert(screen.paintedFeluccaLayout == (large ? 93 : 91));
      assert(!press(34,104)); // Track peak meter.
      const int pan = large ? 110 : 130;
      for (int bank : {0,1}) {
        if (bank) {
          fm_enc(m.core,1,1); // The preceding bank check leaves Track 4 selected.
          run(5800);
          refresh();
          assert(screen.paintedFeluccaLayout == (large ? 94 : 92));
          assert(!press(146,95));
        }
        for (int track = 0; track < (bank ? 2 : 4); ++track) {
          const int x = 35 + 56 * track;
          travel(x,95,track,0);
          travel(x,pan,track,1);
          travel(x,pan+9,track,2);
        }
      }
      std::cout << "PASS BGIRL STAGE two Mixer banks\n";
      return 0;
    }
    for (int i = 0; i < 5; ++i) {
      tap(6);
      refresh();
      if (screen.paintedFeluccaLayout == (large ? 97 : 95)) break;
    }
    const int rowHeight = large ? 9 : 11;
    for (int bank : {0,1}) {
      refresh();
      if (screen.paintedFeluccaLayout != (large ? 97 : 95) + bank)
        std::cerr << "BGIRL CUT bank " << bank << " received " << int(screen.paintedFeluccaLayout) << std::endl;
      assert(screen.paintedFeluccaLayout == (large ? 97 : 95) + bank);
      assert(!press(120,58+4*rowHeight*(1-bank)));
      for (int lane = 0; lane < 4; ++lane) travel(120,58+(4*bank+lane)*rowHeight,lane,0);
      if (!bank) {
        run(6000);
        tap(6);
      }
    }
    if (large) {
      run(6000);
      tap(8);
      tap(2); // FX 1/11 in Large mode.
      refresh();
      assert(screen.paintedFeluccaLayout == 5 && (screen.paintedFeluccaFx & 0x8000));
      for (int knob = 0; knob < 4; ++knob) {
        const int y = 59 + 18 * knob;
        assert(press(132,y) && screen.dragHorizontal && screen.dragKnob == knob);
        const auto rail = [&] { return pixels(82,y-3,220,y+4); };
        move(-100,0,23300);
        const auto low = rail();
        move(100,0,23300);
        assert(rail() != low);
        end();
      }
    }
    std::cout << "PASS BGIRL CUT two Drum lane banks\n";
  } else if (engine == "baud-sliders") {
    tap(6);
    refresh();
    assert(screen.paintedFeluccaLayout == 90);
    assert(!press(80,74) && !press(80,154)); // Algorithm and Osc Sync have no rail.
    const auto check = [&](int row) {
      const int y = 74 + 40 * row;
      const auto value = [&] { return pixels(178,y-25,230,y+1); };
      const auto initial = value();
      assert(press(120,y) && screen.dragHorizontal && screen.dragStrip == row);
      move(-45,0,21000);
      const auto low = value();
      move(45,0,21000);
      const auto high = value();
      if (low == high) std::cerr << "Baud slider row " << row << " in layout " << int(screen.paintedFeluccaLayout) << std::endl;
      assert(low != high && (low != initial || high != initial));
      move(-12,0,11500);
      assert(value() != high);
      end();
    };
    check(1); // Feedback in Preset Settings.
    tap(8);
    tap(2);
    refresh();
    assert(screen.paintedFeluccaLayout != 90 && !press(120,74));
    fm_enc(m.core,0,2);
    run(6500);
    tap(3); // Delay Settings.
    refresh();
    assert(screen.paintedFeluccaLayout == 90 && !press(120,74));
    for (int row = 1; row <= 3; ++row) check(row);
    tap(8);
    assert(!press(120,194));
    std::cout << "PASS Baud Girl Preset Feedback and Delay Feedback, Rate and Mix rails, switches remain native\n";
  } else if (engine == "dx-voice") {
    tap(6);
    refresh();
    assert(screen.paintedFeluccaLayout == 49);
    assert(!press(55,64) && !press(55,94)); // Voice and Bank actions.
    assert(!press(55,124)); // Algorithm opens a diagram.
    assert(!press(130,154)); // Numeric text outside the range.
    const auto rail = [&](int row) {
      return pixels(10, 63 + 30 * row, 109, 64 + 30 * row);
    };
    const auto verify = [&](int row) {
      assert(press(55,64+30*row) && screen.dragHorizontal && screen.dragStrip == row);
      move(-80,0,25500);
      const auto low = rail(row);
      move(80,0,25500);
      const auto high = rail(row);
      assert(low != high);
      move(-24,0,10500);
      assert(rail(row) != high);
      end();
    };
    verify(3); // Unhighlighted top-level Feedback.
    verify(5); // Transpose.
    fm_enc(m.core,0,1);
    run(6500);
    tap(6); // Operator 1.
    refresh();
    assert(screen.paintedFeluccaLayout == 49 && !press(55,64) && !press(55,94));
    verify(2); // Output Level.
    verify(4); // Fine.
    fm_enc(m.core,0,4);
    run(6500);
    refresh();
    assert(screen.paintedFeluccaLayout == 49);
    verify(5); // Scrolled envelope row.
    tap(8);
    assert(!press(55,214)); // Stale painted Operator state.
    std::cout << "PASS sloopDX DX7 Voice: Feedback, Transpose, Operator Output Level, Fine and a scrolled envelope rail\n";
  } else if (engine == "april") {
    const int mask[] = {15,14,6,3};
    for (int page = 0; page < 4; ++page) {
      tap(2);
      refresh();
      assert(screen.paintedFeluccaLayout == 43 + page);
      assert(!press(31,30));
      for (int slot = 0; slot < 4; ++slot) {
        const int center = 32 + slot * 58;
        const bool enabled = (mask[page] & (1 << slot)) != 0;
        assert(press(center,170) == enabled);
        if (!enabled) continue;
        assert(screen.dragStrip == slot && !screen.dragHorizontal);
        auto rail = [&]{ return pixels(center-20,143,center+20,200); };
        move(0,110,22000);
        const auto low = rail();
        move(0,-110,22000);
        const auto high = rail();
        assert(low != high);
        move(0,28,13000);
        assert(rail() != high);
        end();
      }
    }
    tap(7);
    refresh();
    assert(!press(32,170));
    std::cout << "PASS April OS: eleven FX range fills, unfilled enum and blank columns passive\n";
  } else if (engine == "felucca" || engine == "ghoulbox" || engine == "dungeon" || engine == "skiff-large") {
    const bool skiffLarge = engine == "skiff-large";
    const int mixerKey = skiffLarge ? 7 : 8;
    const int railY = skiffLarge ? 183 : 177;
    if (!skiffLarge) {
      tap(mixerKey);
      refresh();
      assert(!press(30,railY)); // Normal Mixer displays rotary knobs.
      tap(mixerKey);
    }
    fm_key(m.core,8,true);
    run(19000);
    fm_key(m.core,8,false);
    run(6500);
    for (int row = 0; row < 2; ++row) {
      fm_enc(m.core,6,1);
      run(5000);
    }
    tap(1);
    tap(8);
    tap(mixerKey);
    refresh();
    const int expected = engine == "felucca" ? 41 : engine == "ghoulbox" ? 42 : engine == "dungeon" ? 47 : 48;
    if (screen.paintedFeluccaLayout != expected) std::cerr << engine << " Large Mixer layout " << int(screen.paintedFeluccaLayout) << std::endl;
    assert(screen.paintedFeluccaLayout == expected);
    assert(!press(22,railY+7)); // The separate output meter.
    for (int channel = (skiffLarge ? 5 : 3); channel >= 0; --channel) {
      const int left = 8 + channel*(skiffLarge ? 39 : 59);
      assert(press(left+16,railY) && screen.dragHorizontal && screen.dragStrip == channel);
      const auto rail = [&]{ return pixels(left,railY-1,left+(skiffLarge ? 27 : 46),railY+1); };
      move(-110,0,30000);
      const auto low = rail();
      move(110,0,30000);
      const auto high = rail();
      assert(high != low);
      move(-20,0,9000);
      assert(high != rail());
      end();
    }
    std::cout << "PASS " << engine << " Large Mixer rail endpoints and reversals, separate meter passive\n";
  } else if (engine == "choppah") {
    tap(5);
    refresh();
    assert(screen.paintedFeluccaLayout == 39);
    assert(!press(32,135)); // Peak meter.
    const auto fader = [&](int x) {
      const auto rail = [&]{ return pixels(x-7,104,x+7,188); };
      assert(press(x,145) && !screen.dragHorizontal);
      move(0,90,19500);
      const auto minimum = rail();
      move(0,-90,19500);
      const auto maximum = rail();
      assert(maximum != minimum);
      move(0,20,9200);
      assert(rail() != maximum);
      end();
    };
    fader(17);
    fader(197);
    tap(5);
    refresh();
    assert(screen.paintedFeluccaLayout == 40 && !press(197,145));
    fader(17);
    tap(8);
    refresh();
    assert(!press(17,145));
    std::cout << "PASS CHOPPAH: BREAK, FX and SWING faders; adjacent meter and inactive column passive\n";
  } else if (engine == "mutable" || engine == "mutable-kit") {
    const auto travel = [&](int x, int y, bool horizontal, int strip, int knob,
                            int x0, int y0, int x1, int y1) {
      refresh();
      assert(press(x,y) && screen.dragStrip == strip && screen.dragKnob == knob &&
             screen.dragHorizontal == horizontal);
      auto rail = [&] { return pixels(x0,y0,x1,y1); };
      move(horizontal ? -100 : 0,horizontal ? 0 : 100,22000);
      const auto low = rail();
      move(horizontal ? 100 : 0,horizontal ? 0 : -100,22000);
      const auto high = rail();
      if (low == high) std::cerr << "Mutable layout " << int(screen.paintedFeluccaLayout)
                                 << " strip " << strip << " knob " << knob << std::endl;
      assert(high != low);
      move(horizontal ? -21 : 0,horizontal ? 0 : 21,9800);
      assert(rail() != high);
      end();
    };
    if (engine == "mutable-kit") {
      for (int page = 0; page < 11; ++page) tap(7);
      fm_enc(m.core,2,1);
      run(6500);
      tap(6);
      refresh();
      assert(screen.paintedFeluccaLayout == 34); // KIT / PAD COLOUR
      for (int slot = 0; slot < 4; ++slot) {
        const int x = 8 + (slot % 2) * 116, y = 182 + (slot / 2) * 36;
        travel(x+92,y,true,slot,0,x+45,y-1,x+100,y+3);
      }
      tap(6); // KIT / SENDS
      tap(6); // GLOBAL MIXER
      refresh();
      assert(screen.paintedFeluccaLayout == 38);
      assert(!press(165,91)); // Space between four wider fader strips.
      for (int track = 3; track >= 0; --track) {
        const int x = 16 + 52*track;
        travel(x+8,94,false,track,0,x+5,76,x+11,116);
        for (int which = 1; which <= 3; ++which) {
          const int y = 117 + 6*which;
          travel(x+12,y,true,track,which,x,y-1,x+22,y+1);
        }
      }
      tap(8);
      tap(8);
      refresh();
      assert(screen.paintedFeluccaLayout == 36);
      for (int track = 3; track >= 0; --track) {
        const int y = 67 + 28*track;
        travel(115,y,true,track,0,37,y-1,186,y);
      }
      assert(!press(115,179));
      std::cout << "PASS Mutable Dreams Kit: Pad Colour, four Tracks rails and 16 Global Mixer faders\n";
      return 0;
    }
    refresh();
    assert(screen.paintedFeluccaLayout == 34);
    for (int slot = 0; slot < 4; ++slot) {
      int x = 8 + 116 * (slot % 2), y = 182 + 36 * (slot / 2);
      travel(x+92,y,true,slot,0,x+45,y-1,x+100,y+3);
    }
    tap(8);
    refresh();
    assert(screen.paintedFeluccaLayout == 35);
    assert(!press(90,52));
    for (int track = 5; track >= 0; --track) {
      int y = 67 + 28*track;
      travel(115,y,true,track,0,37,y-1,186,y);
    }
    tap(2);
    for (int page = 0; page < 5; ++page) tap(6);
    refresh();
    assert(screen.paintedFeluccaLayout == 37);
    assert(!press(36,90)); // Peak meter.
    assert(!press(22,142)); // Readout of pan on a page that edits Level and three sends.
    for (int track = 5; track >= 0; --track) {
      int x = 16 + 36*track;
      travel(x+8,94,false,track,0,x+5,76,x+11,116);
      for (int which = 1; which <= 3; ++which) {
        int y = 117 + 6*which;
        travel(x+12,y,true,track,which,x,y-1,x+22,y+1);
      }
    }
    tap(2);
    tap(2);
    tap(2);
    tap(2);
    tap(2);
    refresh();
    assert(screen.paintedFeluccaLayout == 34);
    assert(!press(100,182)); // Named LFO target.
    assert(!press(211,182)); // Named waveform.
    for (int slot = 2; slot < 4; ++slot) {
      int x = 8 + 116*(slot%2);
      travel(x+92,218,true,slot,0,x+45,217,x+100,221);
    }
    std::cout << "PASS Mutable Dreams: macro leaves, six Tracks rails, 24 Global Mixer faders and LFO numeric leaves\n";
  } else if (engine == "prism" || engine == "nebula") {
    tap(6);
    refresh();
    assert(screen.paintedFeluccaLayout == 32);
    assert(!press(222,84));
    auto check = [&](int source) {
      const int x = 21 + 41 * source;
      const auto rail = [&] { return pixels(x-11,64,x+11,103); };
      const auto other = pixels(11,83,30,103);
      assert(press(x,84));
      assert(screen.dragStrip == source && !screen.dragHorizontal);
      move(0,100,42000);
      const auto minimum = rail();
      move(0,-100,42000);
      const auto maximum = rail();
      assert(maximum != minimum);
      move(0,24,12500);
      assert(rail() != maximum);
      if (source == 4) assert(pixels(11,83,30,103) == other);
      end();
    };
    for (int i = 0; i < 5; ++i) check(i);
    fm_key(m.core,3,true);
    run(39000);
    fm_key(m.core,3,false);
    run(12500);
    refresh();
    assert(!press(21,84)); // Native lower-row lock would address Ring.
    check(4);
    tap(6);
    refresh();
    assert(!press(185,84)); // USB In has no fader here.
    std::cout << "PASS " << engine << " Mixer: five faders, Ring navigation and lower-row safety\n";
  } else if (melodee) {
    auto levels = [&](int first, int spacing) {
      for (int row = 3; row >= 0; --row) {
        const int y = first + row * spacing;
        assert(press(80, y));
        assert(screen.dragStrip == row);
        move(-120, 0, 24500);
        const auto minimum = pixels(48, y - 1, 158, y + 1);
        move(120, 0, 24500);
        const auto maximum = pixels(48, y - 1, 158, y + 1);
        if (maximum == minimum)
          std::cerr << "Melodee layout " << int(screen.paintedFeluccaLayout) <<
            " row " << row << " y " << y << std::endl;
        assert(maximum != minimum);
        move(-30, 0, 14000);
        assert(pixels(48, y - 1, 158, y + 1) != maximum);
        end();
      }
    };
    tap(7);
    refresh();
    assert(screen.paintedFeluccaLayout == 15);
    assert(!press(80,117)); // The meter below the level stays passive.
    levels(61, 44);
    tap(8);
    tap(2);
    refresh();
    if (screen.paintedFeluccaLayout != 130)
      std::cerr << "Melodee track rack layout " << int(screen.paintedFeluccaLayout) << std::endl;
    assert(screen.paintedFeluccaLayout == 130);
    levels(112, 39);
    for (int i = 0; i < 3; ++i) { // Shared is the fourth row.
      fm_enc(m.core, 3, 1);
      run(3600);
    }
    tap(1);
    refresh();
    assert(screen.paintedFeluccaLayout == 131);
    levels(112,39);
    tap(8);
    for (int i = 0; i < 6; ++i) tap(5);
    refresh();
    assert(!press(80,218)); // LFO Dest has knob cards.
    tap(5);
    refresh();
    assert(screen.paintedFeluccaLayout == 152);
    assert(!press(80,61));
    for (int row = 0; row < 4; ++row) {
      fm_enc(m.core, 2, 1); // Active modulation source.
      run(5800);
      fm_enc(m.core, 4, 1); // Active destination.
      run(5800);
      if (row != 3) {
        fm_enc(m.core, 3, 1);
        run(5800);
      }
    }
    levels(68,50);
    assert(press(95,68));
    fm_enc(m.core,1,1);
    run(6500);
    move(30,0,9000);
    assert(!screen.draggingFeluccaFx);
  } else {
    for (int key : {6, 2}) {
      tap(key);
      refresh();
      const int count = key == 6 ? 4 : 2;
      assert(screen.paintedFeluccaLayout == (key == 6 ? 100 : 110));
      assert(!press(120,75));
      for (int strip = 0; strip < count; ++strip) {
        const int y = 87 + 32 * strip;
        assert(press(110,y));
        assert(screen.dragStrip == strip);
        move(-110,0,24500);
        const auto minimum = pixels(6,y-3,231,y+3);
        move(110,0,24500);
        const auto maximum = pixels(6,y-3,231,y+3);
        assert(minimum != maximum);
        move(-18,0,9500);
        assert(pixels(6,y-3,231,y+3) != maximum);
        end();
      }
    }
    assert(press(110,87));
    fm_enc(m.core,0,1);
    run(6000);
    move(20,0,9000);
    assert(!screen.draggingFeluccaFx);
  }
  std::cout << "PASS " << engine << " mixer and panel faders, endpoint reversal and context guards\n";
}
