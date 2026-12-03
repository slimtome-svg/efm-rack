#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main() {
  rack::Context context;
  rack::engine::Engine rackEngine;
  context.engine = &rackEngine;
  rack::contextSet(&context);
  FM1 module;
  FM1* b = module.ensureSecondSlot();
  b->firmwareLoaded = true;
  module.outputs[2].channels = 1;  // Rack marks a connected port.
  int frame = 0;
  const auto run = [&]() {
    module.audio.push({.2f, -.4f});
    b->audio.push({-.6f, .8f});
    module.process({44100.f, 1.f / 44100.f, frame++});
  };
  const auto settle = [&](int frames = 10000) {
    for (int i = 0; i < frames; ++i) run();
  };
  const auto out = [&](int id, float expected) {
    const float actual = module.outputs[id].getVoltage();
    if (std::abs(actual - expected) >= .001f) {
      std::cerr << id << " expected " << expected << ", measured " << actual << '\n';
      std::abort();
    }
  };
  const auto set = [&](int slot, FM1::MixControl control, float value) {
    module.params[FM1::mixParam(slot, control)].setValue(value);
  };
  settle();
  out(0, 1.f); out(1, -2.f);
  out(2, -3.f); out(3, 4.f);
  assert(module.meterVoltage == 2.f && b->meterVoltage == 4.f);

  set(0, FM1::LEVEL, .5f);
  set(0, FM1::PAN, -1.f);
  set(1, FM1::PAN, 1.f);
  run();
  assert(module.outputs[1].getVoltage() < -1.98f);
  settle();
  out(0, .5f); out(1, 0);
  out(2, 0); out(3, 4.f);

  module.enterSlot(1);
  set(0, FM1::MUTE, 1.f);
  run();
  assert(module.outputs[0].getVoltage() > .49f);
  settle(120000);
  out(0, 0); out(1, 0); out(3, 4.f);
  assert(module.meterVoltage < 1e-5f && b->meterVoltage == 4.f);
  set(0, FM1::MUTE, 0.f);
  settle();
  out(0, .5f); out(3, 4.f);

  b->routes[0] = 1;
  settle();
  out(0, .5f); out(1, 4.f);
  set(1, FM1::PAN, 0.f);
  settle();
  out(0, -2.5f); out(1, 4.f);
  module.routes[0] = b->routes[0] = 2;
  module.inputs[FM1::AUDIO].setVoltage(.75f);
  settle();
  out(0, .75f); out(1, .75f);

  Screen screen;
  screen.m = screen.slotHost = &module;
  screen.box.size = {287, 121};
  auto press = [&](Vec position) {
    widget::EventContext ctx;
    widget::Widget::ButtonEvent e{};
    e.context = &ctx;
    e.button = GLFW_MOUSE_BUTTON_LEFT;
    e.action = GLFW_PRESS;
    e.pos = position;
    screen.onButton(e);
    assert(ctx.consumed);
  };
  const float leftStrip = screen.overviewMiddle() - 18.f;
  const float rightStrip = screen.overviewMiddle() + 18.f;
  module.openSlotChooser();
  assert(screen.overviewSide() > 100.f && screen.overviewSide() < screen.box.size.y);
  press({screen.overviewMiddle(), 42.f});
  assert(screen.overviewDrag == -1 && module.slotChooser);
  press({leftStrip - 11.f, 56.f});
  assert(screen.overviewDrag == -1 && module.slotChooser);
  press({leftStrip, 84.f});
  assert(module.params[FM1::mixParam(0, FM1::MUTE)].getValue() == 1.f);
  assert(module.params[FM1::mixParam(1, FM1::MUTE)].getValue() == 0.f);
  press({leftStrip + 6.f, 42.f});
  assert(screen.overviewDrag == FM1::mixParam(0, FM1::LEVEL));
  widget::Widget::DragMoveEvent drag{};
  drag.button = GLFW_MOUSE_BUTTON_LEFT;
  drag.mouseDelta = {0, -11};
  screen.onDragMove(drag);
  assert(module.params[FM1::mixParam(0, FM1::LEVEL)].getValue() > .75f);
  press({rightStrip, 101.f});
  assert(screen.overviewDrag == FM1::mixParam(1, FM1::PAN));
  screen.onDragMove(drag);
  assert(module.params[FM1::mixParam(1, FM1::PAN)].getValue() > .3f);
  press({30, 40});
  assert(module.editorSlot == 0 && !module.slotChooser);
  module.openSlotChooser();
  press({250, 40});
  assert(module.editorSlot == 1 && !module.slotChooser);

  auto* saved = module.paramsToJson();
  FM1 restored;
  restored.paramsFromJson(saved);
  json_decref(saved);
  for (int id = FM1::SLOT_MIX; id < FM1::PARAMS; ++id)
    assert(module.params[id].getValue() == restored.params[id].getValue());
  context.engine = nullptr;
  std::cout << "PASS unity, center transparency, independent controls and meters, shared inputs and outputs, mouse hit areas and persistence\n";
}
