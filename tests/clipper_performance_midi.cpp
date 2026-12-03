#include "../src/module.cpp"
#include <cassert>
#include <iostream>

struct ClipperDevice : midi::InputDevice {
  std::string getName() override { return "Clipper"; }
};
struct ClipperDriver : midi::Driver {
  ClipperDevice device;
  std::vector<int> getInputDeviceIds() override { return {0}; }
  int getDefaultInputDeviceId() override { return 0; }
  std::string getInputDeviceName(int id) override { return id == 0 ? device.getName() : ""; }
  midi::InputDevice* subscribeInput(int id, midi::Input* input) override {
    if (id != 0) return nullptr;
    device.subscribe(input);
    return &device;
  }
  void unsubscribeInput(int, midi::Input* input) override { device.unsubscribe(input); }
};

int main(int argc,char** argv) {
  assert(argc==3);
  rack::Context context;
  rack::contextSet(&context);
  assert(FM1PerformanceInput::isPhysicalFM1("M-VAVE FM-1 SINCO"));
  assert(FM1PerformanceInput::isPhysicalFM1("Clipper"));
  assert(!FM1PerformanceInput::isPhysicalFM1("Clipper loopback"));
  Plugin plugin;
  plugin.path=argv[1];
  pluginInstance=&plugin;
  assert(!FM1PerformanceInput::isPhysicalFM1("Scarlett 8i6 USB"));
  FM1 a;
  auto& b=*a.ensureSecondSlot();
  a.firmwareLoaded=b.firmwareLoaded=true;
  auto* driver=new ClipperDriver;
  midi::addDriver(4301,driver);
  for (auto* slot:{&a,&b}) {
    slot->midiInput.setDriverId(4301);
    slot->midiInput.setDeviceId(0);
    assert(slot->midiInput.physicalFM1);
  }
  a.midiInput.setChannel(0);
  b.midiInput.setChannel(0);
  auto& device=driver->device;
  int frame=0;
  const auto tick=[&] { a.process({48000,1.f/48000,frame++}); };
  const auto send=[&](std::initializer_list<uint8_t> bytes) {
    midi::Message message;
    message.bytes.assign(bytes.begin(),bytes.end());
    message.frame=frame;
    device.onMessage(message);
    tick();
  };
  auto drain=[](FM1& engine, int type) {
    std::vector<std::pair<int,int>> events;
    while (!engine.events.empty()) {
      const auto event=engine.events.shift();
      if(event.type==type) events.emplace_back(event.id,event.value);
    }
    return events;
  };
  using Events = std::vector<std::pair<int,int>>;
  assert(a.clipperProfile==FM1::ClipperHybridHome && b.clipperProfile==FM1::ClipperHybridHome);
  for(int slot=0;slot<2;++slot) {
    a.enterSlot(slot);
    tick();
    auto& focused=slot?b:a;
    auto& inactive=slot?a:b;
    for(int index=0;index<4;++index) {
      const auto cc=std::array<uint8_t,4>{74,71,16,17}[index];
      const auto baseline=uint8_t(slot?91:90);
      send({0xb0,cc,baseline});
      assert(drain(focused,0).empty() && drain(inactive,0).empty());
      send({0xb0,cc,uint8_t(slot?90:91)});
      assert((drain(focused,1)==Events{{index+2,slot?-1:1}}));
      assert(drain(inactive,1).empty());
    }
  }
  {
    FM1 legacyNoData;
    plugin.slug="FM1Rack";
    init(&plugin);
    rack::plugin::plugins.push_back(&plugin);
    legacyNoData.model=modelFM1;
    auto* mod=json_pack("{s:s,s:s,s:s}","plugin","FM1Rack","model","FM1Rack","version","2.1.56");
    legacyNoData.fromJson(mod);
    rack::plugin::plugins.pop_back();
    json_decref(mod);
    assert(legacyNoData.clipperProfile==FM1::FirmwareCC);
  }
  auto* fresh=a.dataToJson();
  a.clipperProfile=b.clipperProfile=FM1::FirmwareCC;
  a.dataFromJson(fresh);
  json_decref(fresh);
  assert(a.clipperProfile==FM1::ClipperHybridHome && b.clipperProfile==FM1::ClipperHybridHome);
  auto* legacy=json_pack("{s:{s:{}}}","slots","b");
  a.dataFromJson(legacy);
  json_decref(legacy);
  assert(a.clipperProfile==FM1::FirmwareCC && b.clipperProfile==FM1::FirmwareCC);
  std::cout<<"PASS fresh A/B all four HYBRID CCs, reload, and legacy JSON"<<std::endl;
  auto* bypass=a.dataToJson();
  assert(json_integer_value(json_object_get(bypass,"clipperEncoderProfile"))==0);
  a.clipperProfile=b.clipperProfile=FM1::ClipperHybridHome;
  a.dataFromJson(bypass);
  json_decref(bypass);
  assert(a.clipperProfile==FM1::FirmwareCC && b.clipperProfile==FM1::FirmwareCC);
  for (auto* slot:{&a,&b}) {
    slot->midiInput.setDriverId(4301);
    slot->midiInput.setDeviceId(0);
    slot->midiInput.setChannel(0);
  }
  a.enterSlot(0);
  tick();
  send({0xb0,74,90});
  assert((drain(a,0)==Events{{0xb0,0},{74,0},{90,0}}));
  assert((drain(b,0)==Events{{0xb0,0},{74,0},{90,0}}));
  a.clipperProfile=b.clipperProfile=FM1::ClipperHybridHome;
  for (int slot=0;slot<4;++slot) {
    const uint8_t cc=std::array<uint8_t,4>{74,71,16,17}[slot];
    send({0xb0,cc,50});
    assert(drain(a,1).empty() && drain(b,1).empty());
    send({0xb0,cc,53});
    assert((drain(a,1)==Events{{slot+2,3}}));
    assert(drain(b,1).empty());
    tick();
    assert(drain(a,1).empty());
    send({0xb0,cc,51});
    assert((drain(a,1)==Events{{slot+2,-2}}));
    assert(drain(b,1).empty());
  }
  send({0xb1,74,80});
  assert(drain(a,1).empty() && drain(b,1).empty());
  a.enterSlot(1);
  tick();
  send({0xb0,74,52});
  assert(drain(a,1).empty() && (drain(b,1)==Events{{2,1}}));
  send({0xb0,11,88});
  assert((drain(a,0)==Events{{0xb0,0},{11,0},{88,0}}));
  assert((drain(b,0)==Events{{0xb0,0},{11,0},{88,0}}));
  send({0x90,60,100});
  assert((drain(a,0)==Events{{0x90,0},{60,0},{100,0}}));
  assert((drain(b,0)==Events{{0x90,0},{60,0},{100,0}}));
  a.openSlotChooser();
  tick();
  const float before=a.params[0].getValue();
  send({0xb0,74,58});
  assert(a.params[0].getValue()==before+6);
  assert(drain(a,1).empty() && (drain(b,1)==Events{{2,6}}));
  a.params[0].setValue(before+4);
  tick();
  assert(drain(a,1).empty() && (drain(b,1)==Events{{2,-2}}));
  assert(a.slotChooser);
  a.enterSlot(1);
  b.clipperProfile=FM1::FirmwareCC;
  send({0xb0,74,59});
  assert(drain(a,0).empty() && (drain(b,0)==Events{{0xb0,0},{74,0},{59,0}}));
  b.clipperProfile=FM1::ClipperHybridHome;
  b.midiInput.physicalFM1=false;
  send({0xb0,71,57});
  assert(drain(a,0).empty() && (drain(b,0)==Events{{0xb0,0},{71,0},{57,0}}));
  b.clipperProfile=FM1::FirmwareCC;
  auto* saved=a.dataToJson();
  a.dataFromJson(saved);
  json_decref(saved);
  assert(a.clipperProfile==FM1::ClipperHybridHome && b.clipperProfile==FM1::FirmwareCC);
  a.enterSlot(0);
  tick();
  a.clipperProfile=b.clipperProfile=FM1::ClipperMacros;
  for (int i=0;i<4;++i) {
    const auto cc=uint8_t(16+i);
    const int start=EncoderQuantity::position(a.params[i].getValue());
    int prior=0, sum=0;
    send({0xb0,cc,0});
    assert(drain(a,1).empty());
    for(int value:{127,127,126,127,1,0,1,0}) {
      send({0xb0,cc,uint8_t(value)});
      const int delta=value-prior;
      const auto events=drain(a,1);
      if(delta) assert((events==Events{{i+2,delta}}));
      else assert(events.empty());
      assert(drain(b,1).empty());
      sum+=delta;
      assert(a.params[i].getValue()==start+sum);
      prior=value;
    }
    send({0xc0,3});
    drain(a,0); drain(b,0);
    send({0xb0,cc,80});
    assert(drain(a,1).empty());
    send({0xb0,cc,81});
    assert((drain(a,1)==Events{{i+2,1}}));
  }
  a.clipperProfile=FM1::ClipperHybridHome;
  b.clipperProfile=FM1::FirmwareCC;
  a.clipperProfile=b.clipperProfile=FM1::ClipperSampleHome;
  for (int slot=0;slot<2;++slot) {
    auto& active=slot?b:a;
    auto& inactive=slot?a:b;
    a.enterSlot(slot);
    a.openSlotChooser();
    tick();
    const float knob1=a.params[0].getValue();
    for (int index=1;index<4;++index) {
      const auto cc=uint8_t(75-index);
      send({0xb0,cc,60});
      drain(active,1); drain(inactive,1);
      const float before=a.params[index].getValue();
      send({0xb0,cc,63});
      assert((drain(active,1)==Events{{index+2,3}}));
      assert(drain(inactive,1).empty() && a.params[index].getValue()==before+3);
      send({0xb0,cc,62});
      assert((drain(active,1)==Events{{index+2,-1}}));
      assert(drain(inactive,1).empty() && a.params[index].getValue()==before+2);
      tick();
      assert(drain(active,1).empty());
    }
    assert(a.params[0].getValue()==knob1);
    send({0xb0,71,43});
    assert((drain(active,0)==Events{{0xb0,0},{71,0},{43,0}}));
    assert((drain(inactive,0)==Events{{0xb0,0},{71,0},{43,0}}));
  }
  saved=a.dataToJson();
  a.dataFromJson(saved);
  json_decref(saved);
  assert(a.clipperProfile==FM1::ClipperSampleHome && b.clipperProfile==FM1::ClipperSampleHome);
  std::cout<<"PASS SAMPLE Home knobs 2/3/4, both slots, overview, signed direction, untouched knob 1, and recall\n";
  a.clipperProfile=FM1::ClipperHybridHome;
  b.clipperProfile=FM1::FirmwareCC;
  for (auto* engine:{&a,&b}) {
    engine->stop=true;
    engine->worker.join();
    engine->worker=std::thread([]{});
  }
  a.enterSlot(0);
  a.midiInput.setDriverId(4301);
  a.midiInput.setDeviceId(0);
  a.midiInput.setChannel(0);
  const std::string assets=argv[1];
  for (const auto& fixture:std::array<std::pair<std::string,std::string>,3>{{
      {"Clipper 1.3.1",assets+"/Firmwares/Clipper 1.3.1.fwsc"},
      {"Nebula 0.5",assets+"/Firmwares/Nebula 0.5.fwsc"},
      {"SHRUB",argv[2]},
  }}) {
    assert(a.load(fixture.first,FM1::readBytes(fixture.second)));
    tick();
    drain(a,1);
    for (int i=0;i<4;++i) {
      const auto cc=std::array<uint8_t,4>{74,71,16,17}[i];
      send({0xb0,cc,60});
      drain(a,1);
      const float initial=a.params[i].getValue();
      send({0xb0,cc,65});
      const auto incoming=drain(a,1);
      assert((incoming==Events{{i+2,5}}));
      assert(a.params[i].getValue()==initial+5);
      a.params[i].setValue(initial+10);
      tick();
      assert(drain(a,1)==incoming);
      tick();
      assert(drain(a,1).empty());
    }
    std::cout<<"PASS matching MIDI and mouse parameter event paths in "<<fixture.first<<"\n";
  }
  std::cout<<"PASS four CCs, direction, focus, channel filtering, single action, unrelated MIDI, and per-slot bypass recall\n";
}
