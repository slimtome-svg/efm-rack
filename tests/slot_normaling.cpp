#include "../src/module.cpp"
#include <cassert>
#include <iostream>
#include <vector>

int main() {
  rack::Context context;
  rack::engine::Engine rackEngine;
  context.engine = &rackEngine;
  rack::contextSet(&context);
  FM1 module;
  FM1* b = module.ensureSecondSlot();
  b->firmwareLoaded = true;
  b->generation = 1; // Model an already-loaded slot before the replacement.
  int frame = 0;
  auto run = [&] {
    module.audio.push({.2f, -.4f});
    b->audio.push({-.6f, .8f});
    module.process({48000.f, 1.f / 48000.f, frame++});
  };
  auto settle = [&] { for (int i = 0; i < 4000; ++i) run(); };
  auto close = [](float a, float b) {
    if (std::abs(a - b) >= .001f)
      std::cerr << "Expected " << b << " V, measured " << a << " V\n";
    assert(std::abs(a - b) < .001f);
  };
  auto out = [&](int index) { return module.outputs[index].getVoltage(); };
  auto set = [&](int port, float value) {
    module.inputs[port].channels = 1;
    module.inputs[port].setVoltage(value);
  };
  auto disconnect = [&](int port) { module.inputs[port].channels = 0; };
  auto bytes = [](FM1& slot) {
    std::vector<int> result;
    while (!slot.events.empty()) {
      const auto e = slot.events.shift();
      if (!e.type) result.push_back(e.id);
    }
    return result;
  };
  auto expect = [&](FM1& slot, std::initializer_list<int> values) {
    assert(bytes(slot) == std::vector<int>(values));
  };

  settle();
  close(out(0), -2); close(out(1), 2);
  close(out(2), 0); close(out(3), 0);
  module.outputs[3].channels = 1; // Right only splits the stereo pair.
  run();
  assert(out(0) > -2 && out(0) < -1.98f);
  close(out(0) + out(2), -2); close(out(1) + out(3), 2);
  settle();
  close(out(0), 1); close(out(1), -2);
  close(out(2), -3); close(out(3), 4);
  // A loaded replacement leaves the last sample continuous across its reset.
  ++b->generation;
  run();
  close(out(0), 1); close(out(2), -3);
  settle();
  close(out(2), -3); close(out(3), 4);

  module.outputs[2].channels = 1;
  module.outputs[3].channels = 0;
  run();
  close(out(0), 1); close(out(2), -3);
  module.outputs[2].channels = 0;
  run();
  assert(out(0) > .98f && out(0) < 1);
  close(out(0) + out(2), -2);
  settle();
  close(out(0), -2); close(out(1), 2);

  // A deliberate extra B route keeps the entire configured routing intact.
  b->routes[2] = 1;
  settle();
  close(out(0), 1); close(out(2), -3); close(out(4), -3);
  b->routes[2] = 0;
  module.outputs[2].channels = 1;
  settle();
  const auto setCrossfade = [&](float v) { module.params[FM1::CROSSFADE].setValue(v); };
  setCrossfade(-1);
  run();
  assert(out(2) > -3 && out(2) < -2.98f);
  settle();
  close(out(0), 1); close(out(1), -2); close(out(2), 0); close(out(3), 0);
  setCrossfade(1);
  settle();
  close(out(0), 0); close(out(1), 0); close(out(2), -3); close(out(3), 4);
  module.outputs[2].channels = 0;
  settle();
  close(out(0), -3); close(out(1), 4);
  setCrossfade(0);
  settle();
  close(out(0), -2); close(out(1), 2);
  auto* oldParams = module.paramsToJson();
  json_array_remove(oldParams, json_array_size(oldParams) - 1);
  FM1 restored;
  assert(restored.params[FM1::CROSSFADE].getValue() == 0);
  restored.paramsFromJson(oldParams);
  assert(restored.params[FM1::CROSSFADE].getValue() == 0);
  json_decref(oldParams);

  // A lane's pitch and gate override independently, including a patched zero.
  set(FM1::CV, 1);
  set(FM1::CV + 1, 0);
  set(FM1::GATE, 10);
  set(FM1::GATE + 2, 0);
  run();
  expect(module, {0x90, 72, 100});
  expect(*b, {0x90, 60, 100});
  assert(module.held[2] == -1 && module.held[3] == -1);
  disconnect(FM1::GATE + 2);
  run();
  expect(module, {0x90, 60, 100}); // Lanes 3 and 4 produce one note.
  expect(*b, {});
  set(FM1::GATE + 3, 0);
  run();
  expect(module, {}); // Lane 3 still holds the note.
  set(FM1::GATE + 2, 0);
  run();
  expect(module, {0x80, 60, 0});
  set(FM1::GATE, 0);
  run();
  expect(module, {0x80, 72, 0});
  expect(*b, {0x80, 60, 0});
  disconnect(FM1::CV + 1);
  disconnect(FM1::GATE + 2);
  disconnect(FM1::GATE + 3);
  set(FM1::GATE, 10);
  run();
  expect(module, {0x90, 72, 100}); // Three A lanes share one note.
  expect(*b, {0x90, 72, 100});
  module.laneSlots[1] = 0;
  run();
  expect(module, {});
  expect(*b, {0x80, 72, 0});

  // Route and crossfade parameters round-trip independently from cable state.
  b->routes[2] = 1;
  setCrossfade(-.6f);
  json_t* data = module.dataToJson();
  auto* routes = json_object_get(json_object_get(json_object_get(data, "slots"), "b"), "routes");
  assert(json_integer_value(json_array_get(routes, 2)) == 1);
  restored.dataFromJson(data);
  json_decref(data);
  auto* saved = module.paramsToJson();
  restored.paramsFromJson(saved);
  json_decref(saved);
  assert(restored.secondSlot && restored.secondSlot.load()->routes[2] == 1);
  assert(restored.laneSlots[1] == 0);
  close(restored.params[FM1::CROSSFADE].getValue(), -.6f);

  Screen screen;
  screen.m = screen.slotHost = &module;
  screen.box.size = {287, 121};
  module.openSlotChooser();
  widget::EventContext ec;
  widget::Widget::ButtonEvent click{};
  click.context = &ec;
  click.action = GLFW_PRESS;
  click.button = GLFW_MOUSE_BUTTON_LEFT;
  click.pos = {screen.overviewMiddle(), screen.crossfadeY()};
  screen.onButton(click);
  assert(ec.consumed && screen.overviewDrag == FM1::CROSSFADE);
  widget::Widget::DragMoveEvent drag{};
  drag.button = GLFW_MOUSE_BUTTON_LEFT;
  drag.mouseDelta = {24, -50};
  screen.onDragMove(drag);
  close(module.params[FM1::CROSSFADE].getValue(), .4f);
  context.engine = nullptr;
  std::cout << "PASS pitch/gate normaling, cable edits, stereo fold, custom routing, crossfade and recall\n";
}
