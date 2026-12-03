#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 3);
  rack::Context context;
  rack::contextSet(&context);
  FM1 module;
  module.stop = true;
  module.worker.join();
  module.worker = std::thread([] {});
  assert(module.load("April OS Beta 1.1", FM1::readBytes(argv[1]), FM1::readBytes(argv[2])));
  auto run = [&](int slices) {
    int peak = 0;
    uint32_t hash = 2166136261u;
    for (int i = 0; i < slices; ++i) {
      const int16_t *audio;
      const int n = fm_step(module.core, &audio);
      assert(n >= 0);
      for (int j = 0; j < 2 * n; ++j) {
        peak = std::max(peak, std::abs(int(audio[j])));
        hash = (hash ^ uint16_t(audio[j])) * 16777619u;
      }
      module.advanceExperimental();
    }
    return std::make_pair(peak, hash);
  };
  run(68000);
  Screen screen;
  screen.m = &module;
  screen.box.size = {287, 121};
  screen.step();
  screen.clickList({5, 38});
  assert(screen.presetsOpen);
  assert(!module.usbAttached);

  const std::map<int, std::string> names = {
    {0, "FLUTE"}, {1, "SAWTEST"}, {8, "GROUP2"}, {17, "PULSE2"}, {31, "LASTONE"},
  };
  for (int g = 1; g <= 4; ++g) {
    for (const auto &item : screen.native->groups[g].items) {
      const auto it = names.find(item.id);
      const auto expected = it == names.end() ? std::string(item.name) + " (empty)" : it->second;
      assert(screen.nativeLabel(item) == expected);
    }
  }
  assert(!module.usbAttached);

  auto click = [&](int slot) {
    screen.clickList({5, 27.f + 11.f * (1 + slot / 8)});
    screen.clickList({100, 27.f + 11.f * (slot % 8)});
    for (int s = 0; module.experimentalSelection.type && s < 160; ++s) run(300);
    assert(!module.experimentalSelection.type);
  };
  auto actualSample = [&]() {
    const uint8_t args[]{0, 85};
    fm_editor_send(module.core, 2, args, 2);
    for (int i = 0; i < 100; ++i) {
      run(60);
      uint8_t reply[4]{};
      if (fm_editor_reply(module.core, 2, reply, sizeof reply) == sizeof reply) {
        assert(reply[0] == 0 && reply[1] == 85 && reply[3] == 64);
        return int(reply[2]);
      }
    }
    return -1;
  };
  std::vector<uint32_t> renders;
  for (const auto &entry : names) {
    int slot = entry.first;
    click(slot);
    assert(!*module.experimentalMessage && module.selectedNative == slot && actualSample() == slot);
    for (int byte : {0x90, 60, 110}) fm_byte(module.core, byte);
    const auto audible = run(3800);
    assert(audible.first > 32 && std::find(renders.begin(), renders.end(), audible.second) == renders.end());
    renders.push_back(audible.second);
    for (int byte : {0x80, 60, 0, 0xb0, 123, 0}) fm_byte(module.core, byte);
    run(4500);
  }
  click(2); // Empty slot 03.
  assert(std::string(module.experimentalMessage) == "Empty sample");
  assert(module.selectedNative == 31 && actualSample() == 31);
  std::cout << "PASS 32 live sample labels, five audible browser selections across all four sample groups, "
               "and empty slot leaves previous sample selected\n";
}
