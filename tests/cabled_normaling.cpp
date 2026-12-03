#include "../src/module.cpp"
#include <cassert>
#include <iostream>

struct PatchEndpoint : rack::engine::Module {
    PatchEndpoint() { config(0, 4, 2, 0); }
    void process(const ProcessArgs&) override {
        outputs[0].setVoltage(1);
        outputs[1].setVoltage(10);
    }
};

int main() {
  rack::Context ctx;
  rack::engine::Engine engine;
  ctx.engine = &engine;
  rack::contextSet(&ctx);
  engine.setSampleRate(48000);
  FM1 module;
  PatchEndpoint endpoint;
  module.id = 1;
  endpoint.id = 2;
  engine.addModule(&module);
  engine.addModule(&endpoint);
  auto* b = module.ensureSecondSlot();
  module.firmwareLoaded = b->firmwareLoaded = true;
  module.params[FM1::mixParam(0, FM1::MUTE)].setValue(1);
  std::array<rack::engine::Cable, 4> audio;
  for (int i = 0; i < 4; ++i) {
    audio[i].id = i + 3;
    audio[i].inputModule = &endpoint; audio[i].inputId = i;
    audio[i].outputModule = &module; audio[i].outputId = i;
  }
  engine.addCable(&audio[0]);
  engine.addCable(&audio[1]);
  const auto run = [&] {
    for (int i = 0; i < 4000; ++i) b->audio.push({.2f, -.4f});
    // The audio FIFO contains enough frames for this block.
    engine.stepBlock(4000);
  };
  const auto connections = [&](int bits) {
    assert(module.outputs[2].isConnected() == bool(bits & 1));
    assert(module.outputs[3].isConnected() == bool(bits & 2));
  };
  const auto close = [](float actual, float expected) { assert(std::abs(actual - expected) <= .001f); };
  const auto pair1 = [&](float left, float right) {
    close(endpoint.inputs[0].getVoltage(), left); close(endpoint.inputs[1].getVoltage(), right);
  };
  run(); connections(0); pair1(1, -2);
  engine.addCable(&audio[2]); run(); connections(1); pair1(0, 0);
  close(endpoint.inputs[2].getVoltage(), 1);
  engine.addCable(&audio[3]); run(); connections(3); pair1(0, 0);
  close(endpoint.inputs[2].getVoltage(), 1); close(endpoint.inputs[3].getVoltage(), -2);
  engine.removeCable(&audio[2]); run(); connections(2); pair1(0, 0);
  close(endpoint.inputs[3].getVoltage(), -2);
  engine.removeCable(&audio[3]); run(); connections(0); pair1(1, -2);
  module.routes[1] = 1;
  run(); pair1(0, 0);
  auto* saved = module.dataToJson();
  FM1 reloaded;
  reloaded.dataFromJson(saved);
  json_decref(saved);
  auto* restoredB = reloaded.secondSlot.load();
  assert(!reloaded.defaultOutputRouting(restoredB));
  reloaded.routes[1] = 0;
  assert(reloaded.defaultOutputRouting(restoredB));
  module.routes[1] = 0;
  run(); pair1(1, -2);

  rack::engine::Cable cv, gate;
  cv.id = 7;
  gate.id = 8;
  cv.outputModule = gate.outputModule = &endpoint;
  cv.inputModule = gate.inputModule = &module;
  cv.outputId = 0; gate.outputId = 1;
  cv.inputId = FM1::CV; gate.inputId = FM1::GATE;
  engine.addCable(&cv); engine.addCable(&gate);
  run();
  assert(module.held[0] == 72 && b->held[1] == 72 && !module.inputs[FM1::GATE + 1].isConnected());
  engine.removeCable(&gate);
  run();
  assert(module.held[0] < 0 && b->held[1] < 0);
  engine.removeCable(&cv);
  engine.removeCable(&audio[1]);
  engine.removeCable(&audio[0]);
  engine.removeModule(&endpoint);
  engine.removeModule(&module);
  ctx.engine = nullptr;
  std::cout << "PASS Rack-managed cables, all pair-2 states, custom reload, and independent input normaling\n";
}
