#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

int main(int argc,char **argv) {
  assert(argc==2);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path=argv[1];
  pluginInstance=&plugin;
  FM1 engine;
  engine.stop=true;
  engine.worker.join();
  engine.worker=std::thread([] {});
  const auto original=FM1::readBytes(plugin.path+"/Firmwares/after-images-3.1.fwsc");
  assert(engine.load("after-images-3.1",original));
  assert(!engine.nativeMailbox && !FM1::hostProfile(engine.nativeCatalog));
  assert(fm_native_factory_slot(engine.core)==-2);
  auto step=[&](int slices) {
    int peak=0;
    while(slices--) {
      const int16_t *pcm;
      const int frames=fm_step(engine.core,&pcm);
      assert(frames>=0);
      for(int i=0;i<2*frames;++i) peak=std::max(peak,std::abs(int(pcm[i])));
    }
    return peak;
  };
  auto readEngine=[&] {
    std::array<uint16_t,57600> fb{};
    fm_lcd(engine.core,fb.data());
    const auto first=fb.begin()+225*240+6;
    return int(std::lround(std::count_if(first,first+48,[](auto px){return px!=0x18e4;})*29./48.));
  };
  step(50000);
  fm_key(engine.core,12,true);
  step(1800);
  fm_key(engine.core,12,false);
  step(2700);
  Screen screen;
  screen.m=&engine;
  screen.box.size={287,121};
  screen.step();
  const auto &strings=engine.nativeCatalog->groups.at(0).items.at(10);
  assert(std::string(strings.name)=="STRINGS");
  screen.chooseNative(strings);
  assert(engine.requestedSlot==-1 && screen.slotHint.find("Layer Sound")!=std::string::npos);
  assert(engine.shortcut(2).key==6);
  engine.applyEvent({3,2,1});
  step(1800);
  engine.shortcutMinimumSlices[0]=0;
  engine.applyEvent({3,2,0});
  step(2700);
  const auto delta=10-readEngine();
  if(delta) engine.applyEvent({1,engine.panelEncoders[0],delta});
  step(6500);
  assert(readEngine()==10);
  step(21000);
  const auto idle=step(10000);
  for(int byte:{0x92,60,112}) fm_byte(engine.core,byte);
  const auto playing=step(24000);
  std::cout << "Pre-note peak " << idle << ", held note peak " << playing << std::endl;
  assert(playing>1000 && playing>idle);
  assert(readEngine()==10);
  for(int byte:{0x82,60,0}) fm_byte(engine.core,byte);
  std::cout<<"PASS stock firmware, Layer Sound B, panel knob 1, STRINGS ID 10, channel 3 held note. PCM peak "<<playing<<" idle "<<idle<<'\n';
}
