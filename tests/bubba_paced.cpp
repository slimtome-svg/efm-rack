#include "../src/module.cpp"

#include <cassert>
#include <iostream>

int main(int argc, char** argv) {
  assert(argc == 4);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path = argv[1];
  pluginInstance = &plugin;
  FM1 module;
  assert(module.load("bubba-machine-0.10.0-beta", FM1::readBytes(argv[2])));
  assert(module.bubbaLoaded);
  const int rate = std::atoi(argv[3]);
  const int blockFrames = rate / 100;
  assert(rate == 44100 || rate == 48000);
  int frames = 0;
  auto deadline = steady_clock::now();
  auto advance = [&](int blocks, int* onset = nullptr) {
    float peak = 0;
    for (int block = 0; block < blocks; ++block) {
      for (int sample = 0; sample < blockFrames; ++sample) {
        module.process({float(rate), 1.f / rate, frames++});
        const float value = std::abs(module.outputs[0].getVoltage());
        assert(std::isfinite(value));
        peak = std::max(peak, value);
        if (onset && *onset < 0 && value > .01f)
          *onset = block * 10;
      }
      deadline += milliseconds(10);
      std::this_thread::sleep_until(deadline);
    }
    return peak;
  };
  Screen browser;
  browser.m = &module;
  browser.box.size = {287, 121};
  browser.step();
  auto choose = [&](int slot, int maxMillis) {
    const auto& groups = browser.native->groups;
    for (const auto& group : groups) {
      auto row = std::find_if(group.items.begin(), group.items.end(),
        [slot](const native_browser::Item& item) { return item.id == slot && item.action == 3; });
      if (row == group.items.end())
        continue;
      const auto started = steady_clock::now();
      browser.chooseNative(*row);
      for (int passed = 0; passed < maxMillis; passed += 50) {
        advance(5);
        std::lock_guard<std::mutex> lock(module.guard);
        if (module.bubbaRecall < 0 && module.requestedSlot < 0 && module.selectedNative == slot) {
          const auto millis = duration_cast<milliseconds>(steady_clock::now() - started).count();
          std::cout << group.name << " " << row->name << " recall " << millis
                    << " ms, channel " << module.pitchGateChannel() + 1 << std::endl;
          assert(millis < maxMillis);
          return;
        }
      }
      assert(false && "Bubba recall did not confirm");
    }
    assert(false && "Missing Bubba factory row");
  };
  auto gate = [&](int pitch, int highBlocks) {
    advance(35);
    module.inputs[FM1::CV].channels = module.inputs[FM1::GATE].channels = 1;
    module.inputs[FM1::CV].setVoltage((pitch - 60) / 12.f);
    module.inputs[FM1::GATE].setVoltage(10.f);
    int onset = -1;
    float peak = advance(highBlocks, &onset);
    module.inputs[FM1::GATE].setVoltage(0.f);
    int tailOnset = -1;
    peak = std::max(peak, advance(60, &tailOnset));
    if (onset < 0 && tailOnset >= 0)
      onset = 10 * highBlocks + tailOnset;
    std::cout << "Gate " << 10 * highBlocks << " ms, peak " << peak
              << " V, onset " << onset << " ms" << std::endl;
    assert(peak > .01f && onset >= 0 && onset < 200);
  };
  choose(0, 7000);
  for (int duration : {10, 5, 2, 1, 10, 5, 2, 1})
    gate(48, duration);
  for (int slot : {3, 15, 33, 64, 90}) {
    choose(slot, 1500);
    gate(60, 10);
  }
  std::cout << "PASS repeated 808 gates and one native sound on every machine" << std::endl;
}
