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
  FM1 reference;
  for(auto* engine:{&a,&b,&reference}) {
    engine->stop=true;
    engine->worker.join();
    engine->worker=std::thread([]{});
  }
  struct Layout { int profile; const char* label; std::array<int,4> cc; };
  const Layout layouts[]={
    {FM1::ClipperHybridHome,"HYBRID",{74,71,16,17}},
    {FM1::ClipperSampleHome,"SAMPLE",{-1,74,73,72}},
    {FM1::ClipperAnalogHome,"ANALOG",{74,71,73,72}},
    {FM1::ClipperWaveHome,"WAVE",{-1,74,71,-1}},
    {FM1::ClipperMacros,"MACROS",{16,17,18,19}},
  };
  const std::string path=std::string(argv[1])+"/Firmwares/";
  const std::array<std::pair<std::string,int>,3> receivers{{{"JIANT FM V10.8.42",0},{"maku-1.0",-1},{"Clipper 1.3.1",2}}};
  auto step=[](FM1& f,int n) {
    const int16_t* audio;
    while(n--) { f.advancePreset(); assert(fm_step(f.core,&audio)>=0); }
  };
  auto load=[&](FM1& f,const std::string& engine,int preset) {
    assert(f.load(engine,FM1::readBytes(path+engine+".fwsc")));
    step(f,75000);
    if(preset>=0) {
      f.restorePanelSelection(preset,0);
      step(f,7000);
      assert(f.selectedNative==preset);
    }
  };
  auto lcd=[](FM1& f) {
    std::array<uint16_t,57600> pixels{};
    fm_lcd(f.core,pixels.data());
    return pixels;
  };
  for(int slot=0;slot<2;++slot) {
    auto& focused=slot?b:a;
    auto& inactive=slot?a:b;
    a.enterSlot(slot);
    for(const auto& [receiver,preset]:receivers) {
      load(focused,receiver,preset);
      load(reference,receiver,preset);
      tick();
      drain(focused,1); drain(inactive,1);
      for(const auto& layout:layouts) {
        focused.clipperProfile=inactive.clipperProfile=layout.profile;
        tick();
        int tested=0, visible=0;
        for(int k=0;k<4;++k) {
          if(layout.cc[k]<0) continue;
          const auto cc=uint8_t(layout.cc[k]);
          send({0xb0,cc,64});
          drain(focused,1); drain(inactive,1);
          const auto pictureBefore=lcd(focused);
          const float before=a.params[k].getValue();
          send({0xb0,cc,69});
          const auto midi=drain(focused,1);
          assert((midi==Events{{k+2,5}}));
          assert(drain(inactive,1).empty() && a.params[k].getValue()==before+5);
          // The manual parameter turn goes through the real mouse dispatch path.
          a.params[k].setValue(before+10);
          tick();
          const auto mouse=drain(focused,1);
          assert(mouse==midi);
          fm_enc(focused.core,midi.front().first,midi.front().second);
          fm_enc(reference.core,mouse.front().first,mouse.front().second);
          step(focused,2800);
          step(reference,2800);
          const auto pictureAfter=lcd(focused);
          assert(pictureAfter==lcd(reference));
          visible+=pictureAfter!=pictureBefore;
          send({0xb0,cc,68});
          assert((drain(focused,1)==Events{{k+2,-1}}));
          assert(drain(inactive,1).empty());
          ++tested;
        }
        std::cout<<slot+1<<','<<receiver<<','<<layout.label<<','<<tested<<','<<visible<<std::endl;
      }
    }
  }
}
