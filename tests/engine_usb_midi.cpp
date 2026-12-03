#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc,char **argv) {
  assert(argc==4);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path=argv[1];
  pluginInstance=&plugin;
  FM1 module;
  module.stop=true;
  module.worker.join();
  module.worker=std::thread([] {});
  const auto name=system::getStem(argv[2]);
  assert(module.load(name,FM1::readBytes(argv[2])));
  const bool enabled=atoi(argv[3]);
  assert(module.usbMidiInput);
  module.followBubbaTrack=false;
  module.usbMidiInput=enabled;
  if(enabled) {
    fm_usb(module.core);
    module.usbAttached=true;
  }
  auto run=[&](int slices) {
    int peak=0;
    while(slices--) {
      module.advancePreset();
      const int16_t *audio=nullptr;
      const int frames=fm_step(module.core,&audio);
      assert(frames>=0);
      for(int i=0;i<frames*2;++i) peak=std::max(peak,std::abs(int(audio[i])));
      module.advanceShortcuts();
      module.advanceExperimental();
    }
    return peak;
  };
  auto process=[&] {
    module.process({44100,1.f/44100,0});
    while(!module.events.empty()) module.applyEvent(module.events.shift());
  };
  auto gate=[&](int note,int volts) {
    module.inputs[FM1::CV].channels = module.inputs[FM1::GATE].channels = 1;
    module.inputs[FM1::CV].setVoltage((note-60)/12.f);
    module.inputs[FM1::GATE].setVoltage(volts);
    process();
  };
  run(50000);
  if(enabled) assert(fm_usb_ready(module.core));
  Screen screen;
  screen.m=&module;
  screen.step();
  std::cout<<name<<" path "<<(enabled?"USB":"UART")<<std::endl;
  std::vector<int> wanted;
  if(name.find("bubba")!=std::string::npos) wanted={0,3,15,33,64,90};
  else if(name.find("baile")!=std::string::npos) wanted={23,29};
  else wanted={0,64};
  int missing=0;
  for(int id:wanted) {
    const native_browser::Item *item=nullptr;
    for(const auto &group:module.nativeCatalog->groups)
      for(const auto &row:group.items)
        if(row.id==id && row.action==3) item=&row;
    assert(item);
    screen.chooseNative(*item);
    for(int tries=0; tries<120 && module.requestedSlot>=0; ++tries) run(300);
    assert(module.requestedSlot<0);
    run(2600);
    int best=0, bestChannel=0;
    for(int ch=0;ch<(wanted.size()>2?6:1);++ch) {
      module.channel=ch;
      const int before=run(1200);
      gate(id==0 && wanted.size()>2 ? 48 : 60,10);
      const int peak=run(3400);
      gate(60,0);
      run(2200);
      if(peak>std::max(best, before*2)) {best=peak;bestChannel=ch+1;}
    }
    std::cout<<item->name<<" slot "<<id<<" best channel "<<bestChannel<<" peak "<<best<<std::endl;
    if(best<512) ++missing;
  }
  return enabled ? (missing!=0) : 0;
}
