#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main() {
  using namespace modulation;
  rack::Context ctx;
  rack::contextSet(&ctx);
  FM1 m;
  FM1* b=m.ensureSecondSlot();
  m.firmwareLoaded=b->firmwareLoaded=true;
  m.outputs[2].channels=1;
  for (int i=0;i<8;++i) m.inputs[i].channels=1;
  for (int i=0;i<4;++i) m.setPitchRoute(i,0);
  auto run=[&](int n=1) {
    for (int i=0;i<n;++i) {
      m.audio.push({.2f,.2f}); b->audio.push({.2f,.2f});
      m.process({48000.f,1.f/48000.f,0});
    }
  };
  const auto note = [](FM1& slot, std::initializer_list<int> bytes) {
    assert(slot.events.size()==bytes.size());
    for (int byte : bytes) {auto e=slot.events.shift(); assert(!e.type && e.id==byte);}
  };
  assert(m.inputGateModes==0xf0);
  for(int i=4;i<8;++i) m.toggleInputMode(i);
  assert(m.inputGateModes==0);
  m.setModulationRoute(0,{7,PanA,-100,60,-1});
  m.setModulationRoute(1,{7,PanB,100,60,-1});
  m.inputs[7].setVoltage(10.f); run(4000);
  assert(m.outputs[1].getVoltage()<.001f && m.outputs[2].getVoltage()<.001f);
  m.inputs[7].setVoltage(0.f); run(4000);
  for(int i=0;i<8;++i) m.toggleInputMode(i);
  assert(m.inputGateModes==255);
  run(); // Apply the new roles at low voltage before the next gate. 
  m.setModulationRoute(2,{0,NoteA,100,36,9});
  m.setModulationRoute(3,{0,NoteB,100,38,9});
  m.setModulationRoute(4,{7,KnobB5,100,60,-1});
  m.inputs[0].setVoltage(10.f); run();
  note(m,{0x99,36,100}); note(*b,{0x99,38,100});
  m.toggleInputMode(0);
  run();
  note(m,{0x89,36,0}); note(*b,{0x89,38,0});
  m.toggleInputMode(0); run(600);
  note(m,{}); note(*b,{});
  m.inputs[0].setVoltage(0); run();
  m.inputs[0].setVoltage(10); run();
  note(m,{0x99,36,100}); note(*b,{0x99,38,100});
  m.inputs[0].setVoltage(0); run();
  note(m,{0x89,36,0}); note(*b,{0x89,38,0});
  m.inputs[7].setVoltage(10); run(500);
  assert(b->events.size()==1 && b->events.shift().value==24);
  m.toggleInputMode(7); run(1000);
  assert(b->events.empty()); // 10 V CV equals fully high Gate for the knob.
  m.inputs[7].setVoltage(0); run(500);
  assert(b->events.size()==1 && b->events.shift().value==-24);
  InputModeLabel label;
  label.host=&m;
  label.jack=7;
  widget::EventContext ec;
  widget::Widget::ButtonEvent button{};
  button.context=&ec; button.action=GLFW_PRESS; button.button=GLFW_MOUSE_BUTTON_LEFT;
  label.onButton(button);
  assert(ec.consumed && m.inputGateModes==255);
  auto* saved=m.dataToJson();
  FM1 restored;
  restored.dataFromJson(saved);
  assert(restored.inputGateModes==255 && restored.modulationRoute(3).target==NoteB);
  json_object_del(saved,"modulationInputModes"); // Historical patch format.
  restored.dataFromJson(saved);
  assert(restored.inputGateModes==0xf0 && restored.modulationRoute(3).target==NoteB);
  json_decref(saved);
  std::cout<<"PASS all CV/gate, one-to-many, held mode release/rearm, K5, label, mode recall and legacy defaults\n";
}
