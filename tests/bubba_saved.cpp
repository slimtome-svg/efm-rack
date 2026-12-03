#include "../src/module.cpp"
#include <cassert>
#include <iostream>
#include <fstream>

int main(int argc,char**argv) {
  assert(argc==3);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path=argv[1];
  pluginInstance=&plugin;
  auto make=[] {
    std::unique_ptr<FM1> module(new FM1);
    module->stop=true;
    module->worker.join();
    module->worker=std::thread([]{});
    return module;
  };
  auto m=make();
  assert(m->load("bubba-machine-0.10.0-beta",FM1::readBytes(argv[2])));
  auto run=[](FM1& m,int slices) {
    int peak=0;
    const int16_t *samples;
    while(slices--){
      m.advancePreset();
      const int frames=fm_step(m.core,&samples);
      assert(frames>=0);
      for(int i=0;i<2*frames;++i)peak=std::max(peak,std::abs(int(samples[i])));
    }
    return peak;
  };
  auto snapshot=[](FM1& m) {
    const uint8_t* bytes=nullptr;
    auto size=fm_snapshot(m.core,&bytes);
    return size?std::vector<uint8_t>(bytes,bytes+size):std::vector<uint8_t>{};
  };
  auto tap=[&](FM1& m,int key) {
    fm_key(m.core,key,true);run(m,5500);
    fm_key(m.core,key,false);run(m,6500);
  };
  auto pitch=[&](FM1& m,int channel) {
    for(int byte:{0x90|channel,60,100})fm_usb_byte(m.core,byte);
    const int peak=run(m,6500);
    for(int byte:{0x80|channel,60,0})fm_usb_byte(m.core,byte);
    run(m,3500);
    return peak;
  };

  fm_usb(m->core);
  run(*m,36000);
  assert(fm_usb_ready(m->core));
  const auto before=snapshot(*m);
  Screen browser;
  browser.m=m.get();
  browser.box.size={287,121};
  browser.step();
  auto& item=browser.native->groups[1].items[5];
  assert(item.id==8);
  browser.chooseNative(item);
  run(*m,36000);
  assert(fm_native_factory_slot(m->core)==8);
  const auto noteBefore=pitch(*m,2);
  assert(noteBefore>128);
  tap(*m,9);
  tap(*m,9);
  run(*m,58000);
  const auto saved=snapshot(*m);
  assert(saved.size()>=4100 && saved!=before);
  auto* patch=m->dataToJson();
  auto restored=make();
  restored->dataFromJson(patch);
  json_decref(patch);
  assert(snapshot(*restored)==saved);
  fm_usb(restored->core);
  run(*restored,53000);
  assert(fm_usb_ready(restored->core));
  const auto noteAfter=pitch(*restored,2);
  assert(noteAfter>128);
  std::cout<<"PASS saved native pattern and its "<<saved.size()<<" patch flash bytes; "
           <<noteBefore<<" PCM before save, "<<noteAfter<<" after reload"<<std::endl;
}
