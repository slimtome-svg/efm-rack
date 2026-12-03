#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char** argv) {
  using namespace modulation;
  assert(argc == 2);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path = argv[1];
  pluginInstance = &plugin;
  const auto bytes = [&](const char* file) {
    return FM1::readBytes(plugin.path + "/Firmwares/" + file);
  };
  auto test = [&](bool kick, bool snare, bool knobs) {
    FM1 host;
    FM1* b = host.ensureSecondSlot();
    for (auto* slot : {&host, b}) {
      slot->stop = true;
      slot->worker.join();
      slot->worker = std::thread([]{});
    }
    assert(host.load("X0X 1.3", bytes("X0X 1.3.fwsc")));
    assert(b->load("FMini-1 2.6.0", bytes("FMini-1 2.6.0.fwsc")));
    for (int lane = 0; lane < 4; ++lane) host.setPitchRoute(lane, 0);
    host.inputs[FM1::GATE].channels = host.inputs[FM1::CV].channels = 1;
    if (kick) host.setModulationRoute(0, {4, NoteA, 100, 36, 9});
    if (snare) host.setModulationRoute(1, {4, NoteA, 100, 38, 9});
    if (knobs) {
      host.setModulationRoute(2, {0, KnobA5, 100, 60, -1});
      host.setModulationRoute(3, {0, KnobB5, -100, 60, -1});
    }
    int frame = 0;
    int encoders[2]{};
    auto update = [&] {
      host.process({48000, 1.f / 48000, frame++});
      for (auto* slot : {&host,b})
        while (!slot->events.empty()) {
          auto event = slot->events.shift();
          if (event.type == 1 && event.id == 0)
            encoders[slot == b] += event.value;
          slot->applyEvent(event);
        }
    };
    auto render = [&](int samples, std::vector<int16_t>& destination) {
      while (int(destination.size()) < 2 * samples) {
        const int16_t* aPcm = nullptr;
        const int16_t* bPcm = nullptr;
        const int aFrames = fm_step(host.core, &aPcm);
        const int bFrames = fm_step(b->core, &bPcm);
        assert(aFrames >= 0 && bFrames >= 0);
        if (aFrames) destination.insert(destination.end(), aPcm, aPcm + 2 * aFrames);
      }
      destination.resize(2 * samples);
    };
    std::vector<int16_t> boot, played;
    render(44117 * 3, boot);
    update();
    host.inputs[FM1::GATE].setVoltage(10);
    update();
    render(44117 / 2, played);
    host.inputs[FM1::GATE].setVoltage(0);
    update();
    if (knobs) {
      host.inputs[FM1::CV].setVoltage(5);
      for (int i = 0; i < 1000; ++i) update();
      assert(encoders[0] == 12 && encoders[1] == -12);
      render(44117, played);
      std::cout << "Native K5 accepted opposite 12-detent deltas while both cores were running\n";
      played.resize(44116);
    }
    return played;
  };
  auto silent = test(false, false, false);
  auto kick = test(true, false, false);
  auto snare = test(false, true, false);
  auto layer = test(true, true, true);
  assert(kick != silent && snare != silent && kick != snare);
  assert(layer != silent && layer != kick && layer != snare);
  int peak = 0;
  for (int16_t sample : layer) peak = std::max(peak, std::abs(int(sample)));
  std::cout << "PASS gate reaches distinct kick and snare, X0X layered peak " << peak
            << " / 32768, with FMini active in B\n";
}
