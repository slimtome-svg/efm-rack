#include "../src/module.cpp"
#include <cassert>
#include <iostream>
#include <set>

int main(int argc, char **argv) {
  assert(argc == 3 || argc == 4);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path = argv[1];
  pluginInstance = &plugin;
  std::vector<std::string> packages;
  for (const std::string &directory : {plugin.path + "/Firmwares", std::string(argv[2])}) {
    for (const auto &path : system::getEntries(directory))
      if (string::lowercase(system::getExtension(path)) == ".fwsc")
        packages.push_back(path);
  }
  assert(packages.size() == 56 || packages.size() == 57);
  if (argc == 4) {
    packages.erase(std::remove_if(packages.begin(), packages.end(), [&](const std::string &path) {
      return system::getFilename(path) != argv[3];
    }), packages.end());
    assert(packages.size() == 1);
  }
  std::set<uint32_t> fingerprints;
  FM1 module;
  module.stop = true;
  module.worker.join();
  module.worker = std::thread([] {});
  Screen screen;
  screen.m = &module;
  screen.box.size = {287, 121};
  auto run = [&](int slices) {
    for (int i = 0; i < slices; ++i) {
      const int16_t *audio;
      assert(fm_step(module.core, &audio) >= 0);
      module.advanceShortcuts();
    }
  };
  auto process = [&] { module.process({44100, 1.f / 44100, 0}); };
  auto press = [&](int button, bool down) {
    module.params[FM1::BUTTON + button].setValue(down ? 1 : 0);
    process();
    assert(module.events.size() == 1);
    const auto event = module.events.shift();
    assert(event.type == 3 && event.id == button && event.value == down);
    module.applyEvent(event);
  };
  auto framebuffer = [&] {
    std::array<uint16_t, 57600> frame{};
    fm_lcd(module.core, frame.data());
    return frame;
  };
  int nativeCount = 0, changed = 0, rackCount = 0;
  for (const auto &package : packages) {
    const auto bytes = FM1::readBytes(package);
    uint32_t fingerprint = 2166136261u;
    for (auto byte : bytes) fingerprint = (fingerprint ^ byte) * 16777619u;
    assert(fingerprints.insert(fingerprint).second);
    const auto *profile = engine_shortcuts::find(fingerprint);
    assert(profile);
    assert(module.load("renamed.fwsc", bytes));
    assert(module.shortcutProfile == profile);
    screen.step();
    assert(screen.controlGroup == Screen::SoundControls);
    run(68000);
    const auto basename = system::getFilename(package);
    if (fingerprint == experimental_browser::Baud) {
      fm_byte(module.core, 0xc0);
      fm_byte(module.core, 3);
      run(3500);
    }
    if (basename.find("chipbox-") == 0) {
      fm_key(module.core, 8, true); // Dismiss the native Quick Start.
      run(1000);
      fm_key(module.core, 8, false);
      run(6000);
    }
    std::set<int> actions;
    for (int button = 2; button < 5; ++button) {
      const auto expected = (*profile)[button - 2];
      assert(actions.insert(expected.key).second);
      assert(module.shortcut(button).key == expected.key);
      assert(std::string(module.shortcut(button).label) == expected.label);
      auto before = framebuffer();
      bool changedWhileHeld = false;
      press(button, true);
      if (expected.key < engine_shortcuts::Browser) {
        assert(module.shortcutDown[button - 2] == expected.key);
        // FMLarynx edits while a layer button and the knob are used together.
        if (basename.find("fmlarynx-") == 0) {
          run(1200);
          module.params[0].setValue(module.params[0].getValue() + 3);
          process();
          assert(module.events.size() == 1);
          auto turn = module.events.shift();
          assert(turn.type == 1 && turn.id == 2);
          module.applyEvent(turn);
        }
        run(1200);
        if (std::string(expected.label).compare(0, 5, "Hold ") == 0)
          changedWhileHeld = before != framebuffer();
        ++nativeCount;
      }
      press(button, false);
      assert(module.shortcutDown[button - 2] == -1);
      run(6000);
      if (expected.key < engine_shortcuts::Browser) {
        if (changedWhileHeld || before != framebuffer()) ++changed;
        else std::cout << "Identical frame " << system::getFilename(package) << " " << expected.label << std::endl;
      } else {
        screen.step();
        assert(expected.key == engine_shortcuts::Browser ? screen.presetsOpen : screen.infoOpen);
        screen.presetsOpen = screen.infoOpen = false;
        ++rackCount;
      }
    }
  }
  if (argc == 3)
    assert(fingerprints.size() == sizeof(engine_shortcuts::profiles) / sizeof(engine_shortcuts::profiles[0]));
  // Knob presses 1–4 make no firmware key event. Knob 5 still has its own action.
  for (int i = 0; i < 4; ++i) {
    Dial knob;
    knob.owner = &module;
    knob.index = i;
    knob.onAction({});
    process();
    assert(module.events.empty());
  }
  Dial navigation;
  navigation.owner = &module;
  navigation.index = 4;
  const int nav = module.fifth;
  navigation.onAction({});
  assert(module.fifth == (nav + 1) % 3);

  const auto bytes = module.package;
  module.keys[2] = 4; // A deliberate assignment equal to the old default.
  module.keys[3] = 7;
  module.keys[4] = 8;
  json_t *saved = module.dataToJson();
  module.dataFromJson(saved);
  assert(module.keys[2] == 4 && module.keys[3] == 7 && module.keys[4] == 8);
  json_object_del(saved, "shortcutMappings");
  module.dataFromJson(saved); // Legacy files distinguished non-default values only.
  json_decref(saved);
  assert(module.package == bytes && module.keys[2] == -1 && module.keys[3] == 7 && module.keys[4] == 8);
  module.picking = true;
  press(2, true);
  press(2, false);
  assert(module.shortcutDown[0] == -1 && !module.shortcutPage);
  std::cout << "PASS " << fingerprints.size() << " exact firmware profiles, " << nativeCount
            << " native button actions (" << changed << " changed LCD frames), " << rackCount
            << " Rack actions, saved mappings and knob press behavior\n";
}
