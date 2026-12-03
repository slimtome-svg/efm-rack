#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main() {
  using namespace modulation;
  rack::Context context;
  rack::contextSet(&context);
  FM1 host;
  auto* b = host.ensureSecondSlot();
  host.firmwareLoaded = b->firmwareLoaded = true;
  host.outputs[2].channels = 1;
  for (int i = 0; i < 4; ++i) host.setPitchRoute(i, 0);
  for (int i = 0; i < 8; ++i) host.inputs[i].channels = 1;
  int frame = 0;
  auto tick = [&] {
    host.audio.push({.2f, .2f});
    b->audio.push({.2f, .2f});
    host.process({48000, 1.f / 48000, frame++});
  };
  auto go = [&](int count) { while (count--) tick(); };
  auto source = [&](int i, float volts) { host.inputs[i].setVoltage(volts); };
  auto close = [&](int output, float volts) {
    assert(std::abs(host.outputs[output].getVoltage() - volts) < .001f);
  };
  auto route = [&](int i, int src, int dest, int depth = 100, int note = 60, int channel = -1) {
    host.setModulationRoute(i, {src, dest, depth, note, channel});
  };
  auto bytes = [](FM1& slot) {
    std::vector<int> midi;
    while (!slot.events.empty()) {
      const auto e = slot.events.shift();
      if (!e.type) midi.push_back(e.id);
    }
    return midi;
  };
  auto expect = [&](FM1& slot, std::initializer_list<int> wanted) {
    const auto actual = bytes(slot);
    if (actual != std::vector<int>(wanted)) {
      std::cerr << "frame " << frame << " wanted";
      for (int value : wanted) std::cerr << ' ' << value;
      std::cerr << ", got";
      for (int value : actual) std::cerr << ' ' << value;
      std::cerr << '\n';
    }
    assert(actual == std::vector<int>(wanted));
  };
  go(4000);
  close(0, 1); close(1, 1); close(2, 1); close(3, 1);
  route(0, 0, PanA, -100);
  route(1, 0, PanB, 100);
  source(0, 10);
  tick();
  close(1, 0); // CV pan takes effect at the next processed sample.
  go(4000);
  close(0, 1); close(1, 0); close(2, 0); close(3, 1);
  assert(host.params[FM1::mixParam(0, FM1::PAN)].getValue() == 0);
  source(0, 0);
  route(2, 1, LevelA, -100);
  route(3, 2, LevelA, 50);
  route(4, 3, Crossfade, 100);
  source(1, 10); source(2, 10);
  go(4000);
  close(0, .25f); close(2, 1);
  source(3, 10);
  go(4000);
  close(0, 0); close(2, 1);
  source(1, 0); source(2, 0); source(3, 0);

  route(5, 4, NoteA, 100, 36, 9);
  route(6, 4, NoteA, 100, 38, 9);
  route(7, 4, NoteB, 100, 60, 0);
  route(8, 5, NoteA, 100, 36, 9);
  source(4, 10); source(5, 10);
  tick();
  expect(host, {0x99, 36, 100, 0x99, 38, 100});
  expect(*b, {0x90, 60, 100});
  go(600);
  expect(host, {}); expect(*b, {});
  source(4, .1f);
  tick();
  expect(host, {0x89, 38, 0});
  expect(*b, {0x80, 60, 0});
  for (int i = 0; i < 2048; ++i) host.event(1, 0, 1);
  source(5, 0);
  tick(); // FIFO cannot accept the release yet.
  expect(host, {});
  tick();
  expect(host, {0x89, 36, 0});

  route(9, 2, PitchB, 100);
  source(2, 1);
  source(4, 10);
  tick();
  expect(host, {0x99, 36, 100, 0x99, 38, 100});
  expect(*b, {0x90, 72, 100});
  source(2, 2);
  tick(); // Pitch follows the value at the next attack.
  expect(*b, {});
  source(4, 0);
  tick();
  expect(*b, {0x80, 72, 0});
  expect(host, {0x89, 36, 0, 0x89, 38, 0});
  source(4, 10);
  tick();
  expect(*b, {0x90, 84, 100});
  expect(host, {0x99, 36, 100, 0x99, 38, 100});
  source(4, 0);
  tick();
  expect(*b, {0x80, 84, 0});
  expect(host, {0x89, 36, 0, 0x89, 38, 0});

  route(10, 0, KnobA5, 100);
  route(11, 0, KnobB5, -100);
  host.fifth = b->fifth = 2;
  host.picking = true;
  host.enterSlot(1);
  source(0, 5);
  go(500);
  const auto expectEncoder = [](FM1& slot, int clicks) {
    assert(slot.events.size() == 1);
    const auto event = slot.events.shift();
    assert(event.type == 1 && event.id == 0 && event.value == clicks);
  };
  expectEncoder(host, 12);
  expectEncoder(*b, -12);
  go(1400);
  assert(host.events.empty() && b->events.empty());
  source(0, 0);
  go(400);
  expectEncoder(host, -12);
  expectEncoder(*b, 12);
  assert(host.browseDelta == 0);

  source(2, 0);
  route(12, 6, NoteB, 100, 60, 0);
  midi::Message msg;
  msg.bytes = {0x90, 60, 90};
  b->midiInput.onMessage(msg);
  tick();
  expect(*b, {0x90, 60, 90});
  source(6, 10); tick(); expect(*b, {});
  msg.bytes[0] = 0x80;
  b->midiInput.onMessage(msg);
  tick(); expect(*b, {});
  route(12, 6, Off);
  tick(); expect(*b, {0x80, 60, 0});

  auto* saved = host.dataToJson();
  FM1 restored;
  restored.dataFromJson(saved);
  json_decref(saved);
  for (int i = 0; i < routeCount; ++i)
    assert(host.modulationRoute(i).pack() == restored.modulationRoute(i).pack());
  saved = json_object();
  restored.dataFromJson(saved);
  json_decref(saved);
  assert(restored.activeModRoutes == 0);
  std::cout << "PASS opposing pans, bounded sum and crossfade, layered gates, duplicate and MIDI ownership, release retry, pitch latch, K5 A/B, and reload\n";
}
