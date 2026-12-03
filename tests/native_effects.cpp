#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 3 || argc == 4);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path = argv[1];
  pluginInstance = &plugin;
  std::vector<std::string> files;
  for (const std::string &directory : {plugin.path + "/Firmwares", std::string(argv[2])})
    for (const auto &file : system::getEntries(directory))
      if (string::lowercase(system::getExtension(file)) == ".fwsc" &&
          (argc == 3 || system::getFilename(file) == argv[3]))
        files.push_back(file);
  assert(files.size() == (argc == 3 ? 57 : 1));

  FM1 module;
  module.stop = true;
  module.worker.join();
  module.worker = std::thread([] {});
  Screen screen;
  screen.m = &module;
  screen.box.size = {287, 121};
  const Vec effects{screen.width() - 20, 5};
  auto run = [&](int slices) {
    while (slices-- > 0) {
      const int16_t *audio;
      assert(fm_step(module.core, &audio) >= 0);
      module.advanceShortcuts();
      module.advanceEffects();
    }
  };
  auto lcd = [&] {
    std::array<uint16_t, 57600> frame{};
    fm_lcd(module.core, frame.data());
    return frame;
  };
  int offered = 0, opened = 0, edited = 0;
  for (const auto &file : files) {
    const auto name = system::getFilename(file);
    assert(module.load(name, FM1::readBytes(file)));
    screen.step();
    if (module.effectAccess.mode == native_effects::Unavailable) {
      assert(!screen.requestEffects(effects.x));
      std::cout << "Unavailable " << name << std::endl;
      continue;
    }
    ++offered;
    run(68000);
    const bool baud = module.acceptsBaudBank();
    if (baud) {
      fm_byte(module.core, 0xc0);
      fm_byte(module.core, 3);
      run(3500);
    }
    const auto before = lcd();
    module.keys[2] = 7;
    screen.clickList(effects);
    assert(!module.picking && module.effectsRequested && module.keys[2] == 7);
    module.keys[2] = -1;
    run(9000);
    const auto after = lcd();
    if (baud) {
      assert(fm_baud_fx_view(module.core));
      module.applyShortcut(2, true);
      run(128);
      module.applyShortcut(2, false);
      run(6500);
      assert(fm_baud_fx_detail(module.core));
    }
    if (module.effectAccess.mode == native_effects::ChoralEditor)
      assert(fm_choral_fx_state(module.core) == 1);
    if (module.effectAccess.mode == native_effects::Hold) assert(module.effectsHeld);
    const auto previous = lcd();
    const int encoder = name == "maku-1.0.fwsc" ? 0 :
                        name.find("bubba-machine-") == 0 ? 4 : 2;
    fm_enc(module.core, encoder, 4);
    run(5200);
    auto adjusted = lcd();
    if (adjusted == previous) {
      fm_enc(module.core, encoder, -4);
      run(5200);
      adjusted = lcd();
    }
    if (module.effectAccess.mode == native_effects::Hold) {
      screen.clickList(effects);
      run(1200);
      assert(!module.effectsHeld);
    }
    if (before != after) ++opened;
    if (previous != adjusted) ++edited;
    std::cout << name << " open=" << (before != after) << " edit=" << (previous != adjusted) << std::endl;

    screen.clickList({5, 38});
    assert(screen.presetsOpen);
    screen.clickList(effects);
    assert(screen.presetsOpen && module.effectsRequested);
  }
  std::cout << "PASS " << offered << " visible Effects entries, " << opened
            << " initial LCD changes, " << edited << " LCD changes after turning a native knob\n";
}
