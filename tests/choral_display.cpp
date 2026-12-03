#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 2);
  rack::Context context;
  rack::contextSet(&context);
  FM1 module;
  module.stop = true;
  module.worker.join();
  module.worker = std::thread([] {});
  assert(module.load("ChoralRoot 0.46", FM1::readBytes(argv[1])));
  module.usbAttached = true;
  fm_usb(module.core);
  auto run = [&](int slices) {
    const int16_t *audio;
    for (int i = 0; i < slices; ++i) {
      assert(fm_step(module.core, &audio) >= 0);
      module.advanceExperimental();
    }
  };
  auto frame = [&]() {
    std::array<uint16_t, 57600> lcd{};
    fm_lcd(module.core, lcd.data());
    return lcd;
  };
  auto lit = [](const std::array<uint16_t, 57600> &lcd) {
    return std::count_if(lcd.begin(), lcd.end(), [](uint16_t color) { return color != 0; });
  };
  run(68000);
  uint8_t off = 0, response = 255;
  fm_editor_send(module.core, 74, &off, 1);
  run(5000);
  assert(fm_editor_reply(module.core, 74, &response, 1) == 1 && response == 0);
  assert(lit(frame()) == 0);

  Screen screen;
  screen.m = &module;
  screen.box.size = {287, 121};
  screen.step();
  screen.clickList({5, 38});
  assert(screen.presetsOpen);
  screen.clickList({5, 27 + 4 * 11}); // Wheel group.
  screen.clickList({100, 27 + 3 * 11}); // GOSPEL, position 03.
  assert(module.experimentalSelection.type && module.experimentalSelection.id == 7 * 128 + 3);
  run(6000);
  assert(module.selectedNative == 7 * 128 + 3 && !module.experimentalSelection.type);
  auto popup = frame();
  assert(lit(popup) > 3000); // The firmware's own WHEEL / 03 / GOSPEL readout.

  run(39000);
  auto resting = frame();
  assert(resting != popup);
  module.lcd = resting;
  assert(screen.idleChoralPreset() == std::make_pair(std::string("Wheel  03"), std::string("GOSPEL")));
  run(39000);
  module.lcd = frame();
  assert(screen.idleChoralPreset().second == "GOSPEL");
  screen.clickList({5, 27}); // FM6 group.
  for (const auto &voice : std::array<std::pair<int, const char *>, 2>{{{2, "FM BELL"}, {3, "FM BASS"}}}) {
    screen.clickList({100, 27.f + 11.f * voice.first});
    run(6000);
    module.lcd = frame();
    assert(lit(module.lcd) > 3000 && screen.idleChoralPreset().second.empty());
    run(39000);
    module.lcd = frame();
    assert(screen.idleChoralPreset() ==
           std::make_pair(std::string("FM6  0") + std::to_string(voice.first), std::string(voice.second)));
  }
  fm_key(module.core, 21, true); // The firmware's C root key.
  run(9000);
  auto chord = frame();
  assert(chord != resting && lit(chord) > 300);
  module.lcd = chord;
  assert(screen.idleChoralPreset().second.empty());
  fm_key(module.core, 21, false);
  run(3000);
  std::cout << "PASS ChoralRoot native popup, sustained idle readout for three presets, and native held-chord view\n";
}
