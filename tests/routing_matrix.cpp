#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main() {
  rack::Context context;
  rack::contextSet(&context);
  FM1 host;
  Screen screen;
  screen.m = screen.slotHost = &host;
  screen.box.size = {420.f * 444.f / 650.f, 380.f * 193.f / 608.f};
  const auto clickAt = [&](float x, float y) {
    widget::EventContext ec;
    widget::Widget::ButtonEvent event{};
    event.context = &ec;
    event.action = GLFW_PRESS;
    event.button = GLFW_MOUSE_BUTTON_LEFT;
    event.pos = {x, y};
    screen.onButton(event);
    assert(ec.consumed);
  };
  const auto menu = [&](int row) { clickAt(12, 28.f + row * Screen::rowH); };
  const float colA = screen.routingCells() + 5;
  const float colB = colA + Screen::routingCellWidth;
  const auto pitch = [&](float x, int row) {
    clickAt(x, Screen::firstPitchY + row * Screen::assignmentRowH + 3.f);
  };
  const auto out = [&](float x, int row) {
    clickAt(x, Screen::firstOutputY + row * Screen::assignmentRowH + 3.f);
  };
  const auto returnToEngine = [&] { clickAt(screen.box.size.x - 25.f, 8.f); };
  assert(host.matrixValue(1, 0) == 1 && host.matrixValue(1, 1) == 0);
  menu(2);
  assert(screen.controlGroup == Screen::RoutingControls);
  clickAt(screen.routingPager() + 25.f, 8.f);
  assert(screen.routingBank == 1);
  assert(screen.routingRouteAt({8.f, Screen::firstRouteY + 1}) == 8);
  assert(screen.routingRouteAt({8.f, Screen::firstRouteY + 71}) == 15);
  assert(screen.routingRouteAt({colA, 27.f}) == -1);
  ModulationQuantity depth(&host, 15, false);
  host.setModulationRoute(15, {7, modulation::PanA, 100, 60, -1});
  depth.setValue(-87.f);
  assert(host.modulationRoute(15).depth == -87);
  clickAt(screen.routingPager() + 3.f, 8.f);
  assert(screen.routingBank == 0);
  clickAt(screen.box.size.x * 7.5f / 8.f, 20.f);
  assert(!host.inputIsGate(7));
  clickAt(screen.box.size.x * 7.5f / 8.f, 20.f);
  assert(host.inputIsGate(7));
  pitch(colB, 0);
  pitch(colA, 1);
  pitch(colB, 1);
  pitch(colA, 2);
  assert(host.laneSlots[0] == 3 && host.laneSlots[1] == 2 &&
         host.laneSlots[2] == 0 && host.laneSlots[3] == 1);
  out(colB, 0);
  out(colA, 1);
  out(colB, 1);
  assert(host.matrixValue(4, 0) == 1 && host.matrixValue(4, 1) == 1);
  assert(host.matrixValue(5, 0) == 1 && host.matrixValue(5, 1) == 0);
  host.routes[2] = 2;
  out(colB, 2);
  assert(host.matrixValue(6, 0) == 2 && host.matrixValue(6, 1) == 1);
  auto* b = host.secondSlot.load();
  host.firmwareLoaded = b->firmwareLoaded = true;
  host.enterSlot(1);
  int frame = 0;
  const auto run = [&] {
    for (int i = 0; i < 300; ++i) {
      host.audio.push({.2f, .4f});
      b->audio.push({.6f, .8f});
      host.process({48000.f, 1.f / 48000.f, frame++});
    }
    assert(host.outputs[0].getVoltage() > 3.9f);
  };
  run();
  const auto generation = host.generation.load(), generationB = b->generation.load();
  returnToEngine();
  assert(host.editorSlot == 1 && screen.controlGroup == Screen::SoundControls);
  run();
  assert(host.generation == generation && b->generation == generationB);
  menu(3);
  assert(screen.controlGroup == Screen::SystemControls);
  host.shrub = true;
  menu(3);
  assert(screen.controlGroup == Screen::RoutingControls);
  returnToEngine();
  menu(4);
  assert(screen.controlGroup == Screen::SystemControls);
  host.midiInput.setChannel(0);
  host.secondSlot.load()->midiInput.setChannel(-1);
  auto* data = host.dataToJson();
  FM1 restored;
  restored.dataFromJson(data);
  json_decref(data);
  assert(restored.explicitPitchRouting && restored.laneSlots[2] == 0);
  for (int i = 0; i < 8; ++i)
    for (int slot = 0; slot < 2; ++slot)
      assert(host.matrixValue(i, slot) == restored.matrixValue(i, slot));
  assert(restored.modulationRoute(15).depth == -87);
  assert(restored.midiInput.getChannel() == 0);
  assert(restored.secondSlot.load()->midiInput.getChannel() == -1);
  midi::InputDevice controller;
  auto& aInput = restored.midiInput;
  auto& bInput = restored.secondSlot.load()->midiInput;
  controller.subscribe(&aInput);
  controller.subscribe(&bInput);
  midi::Message note;
  note.frame = 0;
  note.bytes = {0x91, 60, 100};
  controller.onMessage(note);
  assert(!aInput.size() && bInput.size() == 1);
  note.bytes[0] = 0x90;
  controller.onMessage(note);
  assert(aInput.size() == 1 && bInput.size() == 2);
  std::cout << "PASS visible routes, independent cells, custom monitor, legacy defaults, MIDI recall and channel filtering\n";
}
