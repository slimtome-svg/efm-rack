#include "../src/module.cpp"

#include <cassert>
#include <ctime>
#include <iostream>

struct DualLevels {
  float peak[2]{};
  double energy[2]{};
  int framesWithSignal[2]{};
  int emptyFifoSamples[2]{};
};
int main(int argc, char** argv) {
  assert(argc == 3);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path = argv[1];
  pluginInstance = &plugin;
  const int rate = std::atoi(argv[2]);
  assert(rate == 44100 || rate == 48000);
  const int blockSize = rate / 100;
  const std::string adrift = "adrift-0.4.0";
  const std::string fmini = "FMini-1 2.6.0";
  const std::string atek = "atek303-1.4";
  const auto firmware = [&](const std::string& name) {
    return FM1::readBytes(plugin.path + "/Firmwares/" + name + ".fwsc");
  };
  std::cerr << "checkpoint 0\n";
  FM1 host;
  int index = 0;
  auto paced = [&](FM1& m, int millis) {
    auto deadline = steady_clock::now();
    DualLevels levels;
    for (int block = 0; block < millis / 10; ++block) {
      for (int frame = 0; frame < blockSize; ++frame) {
        if (m.audio.empty()) ++levels.emptyFifoSamples[0];
        if (auto* slot = m.secondSlot.load()) {
          if (slot->audio.empty()) ++levels.emptyFifoSamples[1];
        }
        m.process({float(rate), 1.f / rate, index++});
        for (int pair = 0; pair < 2; ++pair) {
          const auto value = m.outputs[2 * pair].getVoltage();
          assert(std::isfinite(value));
          levels.peak[pair] = std::max(levels.peak[pair], std::abs(value));
          levels.energy[pair] += double(value) * value;
          if (std::abs(value) > .005f) ++levels.framesWithSignal[pair];
        }
      }
      deadline += milliseconds(10);
      std::this_thread::sleep_until(deadline);
    }
    return levels;
  };
  auto gate = [](FM1& m, int lane, int pitch, bool high) {
    m.inputs[FM1::CV + lane].channels = m.inputs[FM1::GATE + lane].channels = 1;
    m.inputs[FM1::CV + lane].setVoltage((pitch - 60) / 12.f);
    m.inputs[FM1::GATE + lane].setVoltage(high ? 10.f : 0.f);
  };
  std::cerr << "checkpoint 1\n";
  Screen screen;
  screen.m = screen.slotHost = &host;
  screen.box.size = {287, 121};
  auto select = [&](int slot) {
    screen.step();
    for (const auto& group : screen.native->groups) {
      for (const auto& row : group.items) {
        if (row.action == 3 && row.id == slot) {
          screen.chooseNative(row);
          return;
        }
      }
    }
    assert(false && "missing factory row");
  };
  auto mouse = [&](widget::OpaqueWidget& widget, Vec point) {
    widget::EventContext context;
    widget::Widget::ButtonEvent button{};
    button.context = &context;
    button.button = GLFW_MOUSE_BUTTON_LEFT;
    button.action = GLFW_PRESS;
    button.pos = point;
    widget.onButton(button);
    assert(context.consumed);
  };

  std::cerr << "checkpoint 2\n";
  assert(host.load(adrift, firmware(adrift)));
  std::cerr << "checkpoint 3\n";
  paced(host, 850);
  std::cerr << "checkpoint 4\n";
  auto* oldPatch = host.dataToJson();
  assert(!json_object_get(oldPatch, "slots"));
  std::cerr << "checkpoint 5\n";
  select(2);
  paced(host, 500);
  gate(host, 1, 55, true);
  auto oldLane = paced(host, 280);
  assert(oldLane.peak[0] > .025f && oldLane.peak[1] == 0.f);
  gate(host, 1, 55, false);

  std::cerr << "checkpoint 6\n";
  SlotBar slots;
  slots.host = &host;
  std::cerr << "checkpoint 7\n";
  mouse(slots, {25, 8});
  assert(host.slotChooser && host.slotHighlight == 0);
  host.params[4].setValue(1.f);
  paced(host, 40);
  assert(host.slotHighlight == 1);
  Dial knob;
  knob.owner = &host;
  knob.index = 4;
  knob.onAction({});
  screen.step();
  std::cerr << "checkpoint 8\n";
  auto* b = host.secondSlot.load();
  assert(b && screen.m == b && host.editorSlot == 1 && !host.slotChooser);
  knob.selectPressed = steady_clock::now() - milliseconds(600);
  knob.onAction({});
  assert(host.slotChooser && host.slotHighlight == 1);
  knob.selectPressed = steady_clock::now() - milliseconds(600);
  knob.onAction({});
  assert(!host.slotChooser && host.editorSlot == 1);
  gate(host, 1, 55, true);
  oldLane = paced(host, 280);
  assert(oldLane.peak[0] > .025f && oldLane.peak[1] == 0.f);
  gate(host, 1, 55, false);

  assert(b->load(fmini, firmware(fmini)));
  paced(host, 900);
  select(4);
  paced(host, 550);
  gate(host, 0, 55, true);
  const auto aOnly = paced(host, 360);
  assert(aOnly.peak[0] > .025f && aOnly.peak[1] < .005f);
  gate(host, 1, 67, true);
  const auto both = paced(host, 400);
  assert(both.peak[0] > .025f && both.peak[1] > .025f);
  assert(host.held[0] == 55 && host.held[1] < 0 && b->held[0] < 0 && b->held[1] == 67);
  std::cout << "Independent pair peaks " << both.peak[0] << " V A, " << both.peak[1] << " V B" << std::endl;

  mouse(slots, {25, 8});
  mouse(screen, {18, 38});
  screen.step();
  assert(screen.m == &host && host.editorSlot == 0);
  const auto duringA = paced(host, 300);
  assert(duringA.peak[0] > .01f && duringA.peak[1] > .01f);
  mouse(slots, {25, 8});
  mouse(screen, {18, 61});
  screen.step();
  assert(screen.m == b && host.editorSlot == 1);
  const auto duringB = paced(host, 300);
  assert(duringB.peak[0] > .01f && duringB.peak[1] > .01f);

  const auto aGeneration = host.generation.load();
  assert(b->load(atek, firmware(atek)));
  const auto replaceB = paced(host, 900);
  assert(host.generation == aGeneration && host.held[0] == 55 && replaceB.peak[0] > .01f);
  gate(host, 1, 67, false);
  paced(host, 130);
  assert(b->load(fmini, firmware(fmini)));
  paced(host, 650);
  select(4);
  paced(host, 450);
  gate(host, 1, 67, true);
  assert(paced(host, 380).peak[1] > .01f);
  const auto bGeneration = b->generation.load();
  assert(host.load(atek, firmware(atek)));
  const auto replaceA = paced(host, 900);
  assert(b->generation == bGeneration && b->held[1] == 67 && replaceA.peak[1] > .01f);
  gate(host, 0, 55, false);
  gate(host, 1, 67, false);

  assert(host.load(adrift, firmware(adrift)));
  host.enterSlot(0);
  paced(host, 750);
  select(2);
  paced(host, 450);
  host.routes[0] = 1;
  b->routes[1] = 1;
  host.laneSlots[2] = 3;
  host.enterSlot(1);
  auto* save = host.dataToJson();
  FM1 restored;
  restored.dataFromJson(save);
  json_decref(save);
  paced(restored, 1600);
  auto* restoredB = restored.secondSlot.load();
  assert(restoredB && restored.editorSlot == 1);
  assert(restored.name == adrift && restoredB->name == fmini);
  assert(restored.routes[0] == 1 && restoredB->routes[1] == 1);
  assert(restored.laneSlots[0] == 1 && restored.laneSlots[1] == 2 && restored.laneSlots[2] == 3);
  {
    std::lock_guard<std::mutex> aLock(restored.guard);
    std::lock_guard<std::mutex> bLock(restoredB->guard);
    assert(restored.selectedNative == 2 && restoredB->selectedNative == 4);
  }
  gate(restored, 0, 55, true);
  gate(restored, 1, 67, true);
  const auto afterReload = paced(restored, 450);
  assert(afterReload.peak[0] > .025f && afterReload.peak[1] > .025f);

  const auto cpuStart = std::clock();
  const auto wallStart = steady_clock::now();
  const auto sustain = paced(restored, 3000);
  const auto wall = duration<double>(steady_clock::now() - wallStart).count();
  const double cpu = double(std::clock() - cpuStart) / CLOCKS_PER_SEC;
  std::cout << "Dual sustained playback " << wall << " s, process CPU " << cpu / wall * 100
            << "% of one core, observed empty FIFO samples " << sustain.emptyFifoSamples[0]
            << " A, " << sustain.emptyFifoSamples[1] << " B out of " << rate * 3 << std::endl;


  FM1 legacy;
  legacy.dataFromJson(oldPatch);
  json_decref(oldPatch);
  assert(!legacy.secondSlot.load() && legacy.editorSlot == 0 && legacy.name == adrift);
  paced(legacy, 850);
  gate(legacy, 1, 55, true);
  const auto legacyAudio = paced(legacy, 460);
  assert(legacyAudio.peak[0] > .025f && legacyAudio.peak[1] == 0.f);
  std::cout << "PASS independent notes, editor knob and mouse focus, two sustained replacements, routing, "
               "preset and patch state reload, and single-slot legacy patch at " << rate << " Hz" << std::endl;
}
