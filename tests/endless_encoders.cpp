#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main() {
  rack::Context context;
  context.engine = new rack::engine::Engine;
  rack::contextSet(&context);
  FM1 module;
  module.stop = true;
  module.worker.join();
  module.worker = std::thread([] {});
  const Module::ProcessArgs args{44100, 1.f / 44100, 0};
  module.process(args);
  const int nativeEncoders[]{2, 3, 4, 5, 0};
  for (int dial = 0; dial < 5; ++dial) {
    auto *q = module.getParamQuantity(dial);
    assert(q && !q->isBounded());
    auto turn = [&](int detents, int expected) {
      q->setValue(q->getValue() + detents);
      module.process(args);
      assert(module.events.size() == 1);
      const auto event = module.events.shift();
      assert(event.type == 1 && event.id == expected && event.value == detents);
    };
    for (int direction : {1, -1, -1, 1}) {
      for (int tick = 0; tick < 800; ++tick) turn(101 * direction, nativeEncoders[dial]);
      turn(direction, nativeEncoders[dial]);
      turn(-direction, nativeEncoders[dial]);
    }
    if (dial == 4) {
      module.fifth = 1;
      turn(10, 6);
      module.fifth = 2;
      turn(-10, 1);
      module.picking = true;
      q->setValue(q->getValue() + 32767);
      module.process(args);
      q->setValue(q->getValue() + 2);
      module.process(args);
      assert(module.events.empty() && module.browseDelta.exchange(0) == 32769);
      q->setValue(q->getValue() - 300);
      module.process(args);
      assert(module.events.empty() && module.browseDelta.exchange(0) == -300);
      module.picking = false;
    }
  }
  Dial navigation;
  navigation.owner = &module;
  navigation.index = 4;
  module.picking = true;
  navigation.turnedByGesture = true;
  navigation.onAction({});
  assert(!module.confirm);
  navigation.turnedByGesture = false;
  navigation.onAction({});
  assert(module.confirm.exchange(false));
  module.picking = false;

  // Restoring an older patch's dial positions must not move the firmware.
  for (int dial = 0; dial < 5; ++dial) module.params[dial].setValue(dial * 33 - 128);
  ++module.generation;
  module.process(args);
  assert(module.events.empty());
  std::cout << "PASS all five unbounded Rack quantities, repeated wrap and reversal, "
               "native mappings, fifth-knob picker, and saved-position restore\n";
}
