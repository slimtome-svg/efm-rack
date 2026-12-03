#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc,char **argv) {
  assert(argc==2);
  rack::Context context;
  rack::contextSet(&context);
  FM1 module;
  module.stop=true;
  module.worker.join();
  module.worker=std::thread([]{});
  assert(module.load("Mutable Dreams 2.4",FM1::readBytes(argv[1])) && module.dreams);
  fm_usb(module.core);
  module.usbAttached=true;
  Screen screen;
  screen.m=&module;
  screen.step();
  auto step=[&](int slices){
    while(slices--){
      module.advancePreset();
      const int16_t *audio=nullptr;
      assert(fm_step(module.core,&audio)>=0);
    }
  };
  auto edit=[&](int command,int value) {
    const int raw=value+8192;
    for(int byte:{0xf0,0x7d,0x4d,0x44,2,0,command,0,raw&127,raw>>7,0xf7})
      fm_usb_byte(module.core,byte);
    step(6000);
  };
  step(68000);
  screen.chooseNative({"Soft Machines",1,3});
  step(24000);
  assert(module.selectedNative==1 && module.dreamAwait==-1 && !module.dreamConfirm);
  edit(4,512); // Make an unsaved edit to the currently active native track.
  screen.chooseNative({"Pearl Lagoon",4,3});
  step(24000);
  assert(module.dreamConfirm && module.dreamAwait==4 && module.selectedNative==1);
  screen.presetsOpen=true;
  screen.step();
  assert(!screen.nativeBusy && screen.experimentalHint=="Confirm on SEL");
  edit(78,0); // Native MD_SCENE_CONFIRM cancel.
  step(12000);
  assert(!module.dreamConfirm && module.dreamAwait==-1 && module.selectedNative==1);
  screen.chooseNative({"Amber Fog",5,3});
  step(14000);
  assert(module.dreamConfirm && module.selectedNative==1);
  edit(78,1);
  step(22000);
  assert(!module.dreamConfirm && module.dreamAwait==-1 && module.selectedNative==5);
  std::cout<<"PASS acknowledged Mutable Dreams clean recall, explicit native cancel/confirm, and dirty edit protection\n";
}
