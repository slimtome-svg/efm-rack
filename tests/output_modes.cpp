#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main() {
  rack::Context ctx;
  rack::engine::Engine engine;
  ctx.engine = &engine;
  rack::contextSet(&ctx);
  engine.setSampleRate(48000);
  FM1 host;
  rack::engine::Module monitor;
  monitor.config(0, 8, 0, 0);
  host.id = 1;
  monitor.id = 2;
  engine.addModule(&host);
  engine.addModule(&monitor);
  auto* b = host.ensureSecondSlot();
  host.firmwareLoaded = b->firmwareLoaded = true;
  auto click = [&](auto& label, Vec position = {}, bool expected = true) {
    widget::EventContext context;
    widget::Widget::ButtonEvent button{};
    button.context = &context;
    button.pos = position;
    button.action = GLFW_PRESS;
    button.button = GLFW_MOUSE_BUTTON_LEFT;
    label.onButton(button);
    assert(context.consumed == expected);
  };
  Screen screen;
  screen.m = screen.slotHost = &host;
  screen.box.size = FM1Widget::point(1278,535);
  SlotBar close;
  close.host = &host;
  host.openSlotChooser();
  close.step();
  assert(!close.visible);
  click(close, {}, false);
  std::array<rack::engine::Cable, 8> cables;
  for (int jack = 0; jack < 8; ++jack) {
    auto& cable = cables[jack];
    cable.id = jack + 3;
    cable.inputModule = &monitor;
    cable.inputId = jack;
    cable.outputModule = &host;
    cable.outputId = jack;
    engine.addCable(&cable);
  }
  const auto run = [&] {
    for (int i = 0; i < 4000; ++i) {
      host.audio.push({.2f, .6f});
      b->audio.push({-.2f, -.4f});
    }
    engine.stepBlock(4000);
  };
  const auto expect = [&](int jack, float value) {
    assert(std::abs(monitor.inputs[jack].getVoltage() - value) < .002f);
  };
  run(); expect(0, 1); expect(1, 3); expect(2, -1); expect(3, -2);
  host.setStereoInputPan(0,0);
  run(); expect(0,.5f); expect(1,3.5f); expect(2,-1); expect(3,-2);
  host.setStereoInputPan(1,0);
  run(); expect(0,2.f); expect(1,2.f); expect(2,-1); expect(3,-2);
  host.setStereoInputPan(3,0);
  run(); expect(0,2.f); expect(1,2.f); expect(2,-2); expect(3,-1);
  for (int jack = 0; jack < 8; jack += 2) host.setOutputMode(jack,!host.outputIsMono(jack));
  assert(host.monoOutputPairs == 15);
  for (int jack = 0; jack < 8; ++jack) {
    host.monoRoutes[jack] = jack % 2 == 0;
    b->monoRoutes[jack] = jack % 2 == 1;
  }
  run();
  for (int jack = 0; jack < 8; ++jack) expect(jack, jack % 2 == 0 ? 2.f : -1.5f);
  auto* saved = host.dataToJson();
  FM1 restored;
  restored.dataFromJson(saved);
  assert(restored.monoOutputPairs == 15 && restored.secondSlot.load());
  assert(restored.stereoInputPan[0]==0 && restored.stereoInputPan[1]==0);
  assert(restored.stereoInputPan[2]==-1 && restored.stereoInputPan[3]==0);
  for (int jack = 0; jack < 8; ++jack) {
    assert(restored.monoRoutes[jack] == int(jack % 2 == 0));
    assert(restored.secondSlot.load()->monoRoutes[jack] == int(jack % 2 == 1));
  }
  json_decref(saved);
  for (int jack = 1; jack < 8; jack += 2) host.setOutputMode(jack,!host.outputIsMono(jack));
  run(); expect(0, 2); expect(1, 2); expect(2, -2); expect(3, -1);
  for (auto& cable : cables) engine.removeCable(&cable);
  engine.removeModule(&monitor);
  engine.removeModule(&host);
  ctx.engine = nullptr;
  std::cout << "PASS A and B editor round trips while both play, hidden Close in overview, mixer hits, clickable outputs, real cables, all stereo and mono outputs, independent A/B mono routes, reload, and stereo return\n";
}
