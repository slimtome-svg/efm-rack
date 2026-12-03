#include "../src/module.cpp"
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>

int main(int argc,char **argv) {
  assert(argc==3);
  rack::Context context;
  rack::contextSet(&context);
  auto owner=std::unique_ptr<FM1>(new FM1());
  FM1& m=*owner;
  assert(m.load("April OS Beta 1.1",FM1::readBytes(argv[1])));
  m.routes[0]=1;
  m.routes[1]=2;
  m.inputs[FM1::AUDIO].channels=2;
  constexpr int rate=48000, block=480;
  auto deadline=steady_clock::now();
  int64_t frame=0;
  auto capture=[&](int blocks,bool tone) {
    double sum=0;
    float peak=0;
    for(int b=0;b<blocks;++b) {
      for(int i=0;i<block;++i,++frame) {
        const float x=tone?2.4f*std::sin(frame*6.283185307179586*379/rate):0;
        m.inputs[FM1::AUDIO].setVoltage(x,0);
        m.inputs[FM1::AUDIO].setVoltage(x,1);
        m.process({rate,1.f/rate,frame});
        assert(m.outputs[2].getVoltage()==x && m.outputs[3].getVoltage()==x);
        const auto y=m.outputs[0].getVoltage();
        assert(std::isfinite(y));
        peak=std::max(peak,std::abs(y));
        sum+=y*y;
      }
      deadline+=milliseconds(10);
      std::this_thread::sleep_until(deadline);
    }
    return std::make_pair(peak,std::sqrt(sum/(blocks*block)));
  };
  auto image=[&](const char* label) {
    std::array<uint16_t,57600> fb{};
    {
      std::lock_guard<std::mutex> lock(m.guard);
      fm_lcd(m.core,fb.data());
    }
    std::ofstream out(std::string(argv[2])+"/"+label+".ppm",std::ios::binary);
    out<<"P6\n240 240\n255\n";
    for(uint16_t v:fb) {
      out.put(((v>>11)&31)*255/31);
      out.put(((v>>5)&63)*255/63);
      out.put((v&31)*255/31);
    }
  };
  capture(450,false);
  std::cout<<"Rack audio ingress "<<m.nativeAudioInput<<std::endl;
  m.panelKeys.fetch_or(1u<<13);
  capture(120,true);
  image("arm");
  m.panelKeys.fetch_or(1u<<13);
  capture(850,true);
  image("record");
  const auto idle=capture(70,false);
  m.panelKeys.fetch_or(1u<<12);
  const auto preview=capture(370,false);
  image("preview");
  std::cout<<"48 kHz: input removed, idle "<<idle.first<<" V, native recorded preview peak "
    <<preview.first<<" V RMS "<<preview.second<<" V; dry Thru matched all frames"<<std::endl;
  if(preview.second<.02 || preview.second<4*idle.second) return 3;
  m.params[2].setValue(1.f);
  capture(110,false);
  image("save-page");
  {
    std::lock_guard<std::mutex> lock(m.guard);
    fm_enc(m.core,1,1); // Native Algorithm selects the next sample slot.
  }
  capture(85,false);
  image("slot-two");
  m.params[0].setValue(1.f);
  capture(160,false);
  image("name");
  m.panelKeys.fetch_or(1u<<3); // SEL confirms the name and commits the native save.
  capture(160,false);
  image("saved");
  auto sampleName=[](FM1& engine,int index) {
    uint8_t name[16]{};
    std::lock_guard<std::mutex> lock(engine.guard);
    const int n=fm_april_sample_name(engine.core,index,name);
    return n>0 ? std::string(reinterpret_cast<char*>(name),n) : std::string();
  };
  const auto name=sampleName(m,1);
  std::cout<<"Slot 02 after save: "<<name<<std::endl;
  if(name.empty() || name=="FLUTE") return 4;
  auto *patch=m.dataToJson();
  auto restored=std::unique_ptr<FM1>(new FM1());
  restored->stop=true;
  restored->worker.join();
  restored->worker=std::thread([]{});
  restored->dataFromJson(patch);
  json_decref(patch);
  auto run=[&](int n) {
    int peak=0;
    while(n-->0) {
      const int16_t *audio=nullptr;
      const int frames=fm_step(restored->core,&audio);
      assert(frames>=0);
      for(int i=0;i<2*frames;++i)peak=std::max(peak,std::abs(int(audio[i])));
      restored->advanceExperimental();
    }
    return peak;
  };
  run(67500);
  assert(sampleName(*restored,0)=="FLUTE" && sampleName(*restored,1)==name);
  Screen browser;
  browser.m=restored.get();
  browser.box.size={287,121};
  browser.step();
  browser.chooseNative(browser.native->groups.at(1).items.at(1));
  for(int step=0;step<150 && restored->experimentalSelection.type;++step)run(320);
  assert(restored->selectedNative==1 && !*restored->experimentalMessage);
  for(int b:{0x90,60,110})fm_byte(restored->core,b);
  const auto loaded=run(17000);
  std::cout<<"Recorded sample "<<name<<" restored, browser recall and MIDI peak "<<loaded<<" PCM"<<std::endl;
  return loaded>512 ? 0 : 5;
}
