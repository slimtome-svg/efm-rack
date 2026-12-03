#include "../src/module.cpp"
#include <cassert>
#include <iostream>
#include <set>

int main(int argc, char **argv) {
  assert(argc == 2);
  rack::Context context;
  rack::contextSet(&context);
  FM1 module;
  module.stop = true;
  module.worker.join();
  module.worker = std::thread([] {});
  assert(module.load("sloopDX 4.0.2", FM1::readBytes(argv[1])));
  auto run = [&](int slices) {
    int peak = 0;
    uint32_t hash = 2166136261u;
    while (slices-- > 0) {
      const int16_t *audio;
      const int frames = fm_step(module.core, &audio);
      assert(frames >= 0);
      for (int i = 0; i < 2 * frames; ++i) {
        peak = std::max(peak, std::abs(int(audio[i])));
        hash = (hash ^ uint16_t(audio[i])) * 16777619u;
      }
      module.advanceExperimental();
    }
    return std::make_pair(peak, hash);
  };
  auto gate = [&](float volts) {
    module.inputs[FM1::CV].channels = 1;
    module.inputs[FM1::GATE].channels = 1;
    module.inputs[FM1::CV].setVoltage(-2); // MIDI 36, native GM kick.
    module.inputs[FM1::GATE].setVoltage(volts);
    module.process({44100, 1.f / 44100, 0});
    int channel = -1;
    while (!module.events.empty()) {
      auto event = module.events.shift();
      assert(event.type == 0);
      if (event.id & 0x80) channel = event.id & 15;
      fm_byte(module.core, event.id);
    }
    return channel;
  };
  auto render = [&](int expected) {
    assert(gate(10) == expected);
    auto captured = run(5600);
    assert(captured.first > 32);
    assert(gate(0) == expected);
    run(14000);
    return captured.second;
  };
  run(68000);
  assert(module.pitchGateChannel() == 0);
  Screen screen;
  screen.m = &module;
  screen.box.size = {287, 121};
  screen.step();
  screen.clickList({5, 38});
  assert(screen.presetsOpen);
  auto click = [&](int group, int row) {
    screen.clickList({5, 27.f + 11.f * group});
    screen.clickList({100, 27.f + 11.f * row});
    assert(module.experimentalSelection.type);
    for (int i = 0; module.experimentalSelection.type && i < 150; ++i) run(300);
    assert(!module.experimentalSelection.type && !*module.experimentalMessage);
  };

  const uint32_t melodic = render(0);
  std::set<uint32_t> renders{melodic};
  for (int kit = 0; kit < 4; ++kit) {
    click(1, kit);
    assert(module.pitchGateChannel() == 9);
    assert(renders.insert(render(9)).second);
  }
  click(1, 4);
  assert(module.pitchGateChannel() == 9);
  render(9); // MY KIT starts from the native user kit.
  assert(gate(10) == 9);
  click(0, 1);
  assert(module.pitchGateChannel() == 0);
  assert(gate(0) == 9); // Release stays on the channel that received the note-on.
  run(14000);
  assert(render(0) != melodic);
  uint8_t nativeChannel[]{1, experimental_browser::SloopDrumChannel, 12, 64};
  fm_editor_send(module.core, 3, nativeChannel, 4);
  run(4000);
  uint8_t reply[4]{};
  assert(fm_editor_reply(module.core, 3, reply, sizeof(reply)) == sizeof(reply));
  assert(std::equal(reply, reply + 4, nativeChannel));
  click(1, 1);
  assert(module.pitchGateChannel() == 11);
  render(11);
  nativeChannel[2] = 0;
  fm_editor_send(module.core, 3, nativeChannel, 4);
  run(4000);
  assert(fm_editor_reply(module.core, 3, reply, sizeof(reply)) == sizeof(reply));
  assert(std::equal(reply, reply + 4, nativeChannel));
  click(1, 2);
  assert(module.pitchGateChannel() == -1 && gate(10) == -1 && gate(0) == -1);
  module.followSloopBrowser = false;
  module.channel = 1;
  click(1, 2);
  assert(module.pitchGateChannel() == 1);
  render(1);
  auto *saved = module.dataToJson();
  module.dataFromJson(saved);
  json_decref(saved);
  assert(!module.followSloopBrowser && module.pitchGateChannel() == 1);
  std::cout << "PASS five kits on pitch/gate, distinct melodic recall, native channel 12, "
               "drum MIDI Off, held-note release, and persistent fixed channel\n";
}
