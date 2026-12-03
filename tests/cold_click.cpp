#include "../src/module.cpp"
#include <cassert>
#include <iostream>
int main(int argc,char **argv){
 rack::Context ctx;rack::contextSet(&ctx);Plugin plugin;plugin.path="package/FM1Rack";pluginInstance=&plugin;
 FM1 m;m.stop=true;m.worker.join();m.worker=std::thread([]{});
 std::string name=argv[1];auto bytes=FM1::readBytes(plugin.path+"/Firmwares/"+name+".fwsc");assert(m.load(name,bytes));
 if(m.juno106 || m.dreams)fm_usb(m.core);
 m.requestedSlot=5;
 const int16_t* audio;for(int t=0;t<98000;t++){m.advancePreset();assert(fm_step(m.core,&audio)>=0);}
 if(name=="adrift-0.4.0"){
  fm_enc(m.core,6,1);for(int t=0;t<4000;t++)fm_step(m.core,&audio);
 }
 std::array<uint16_t,57600> lcd;fm_lcd(m.core,lcd.data());int got=native_browser::slot(*m.nativeCatalog,lcd.data());
 std::cout<<name<<" got "<<got<<" queued "<<m.requestedSlot<<std::endl;
 return got==5 && m.requestedSlot<0 ? 0 : 1;
}
