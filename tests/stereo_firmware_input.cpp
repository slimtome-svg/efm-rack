#ifdef PREVIOUS
#include "../../stereo-pan-source/src/module.cpp"
#else
#include "../src/module.cpp"
#endif
#include <cassert>
#include <iostream>

int main(int argc, char** argv) {
  assert(argc==4);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin; plugin.path=argv[1]; pluginInstance=&plugin;
  FM1 a;
  auto& b=*a.ensureSecondSlot();
  const bool reference=std::string(argv[2])=="comparison";
  const bool space=std::string(argv[3])=="space";
  const std::string names[]={reference?"JIANT FM V10.8.42":"Prism 0.5","JIANT FM V10.8.42"};
  FM1* slots[]={&a,&b};
  for (int slot=0;slot<2;++slot)
    assert(slots[slot]->load(names[slot],FM1::readBytes(plugin.path+"/Firmwares/"+names[slot]+".fwsc")));
  a.inputs[FM1::AUDIO].channels=2;
  if(reference) a.inputs[FM1::CV].channels=1;
  for (int n=0;n<8;++n) a.outputs[n].channels=1;
  a.routes[2]=2; // Intentional dry reference on pair 3, kept out of the recorded examples.
  int frame=0;
  std::array<int,2> empty{};
  int late=0;
  constexpr int rate=48000, block=256;
  auto phase=[&](int blocks,bool tone,bool write,int mask,float trimA,float trimB) {
#ifndef PREVIOUS
    a.stereoInputSlots=mask;
    a.setStereoInputTrim(0,trimA);
    a.setStereoInputTrim(1,trimB);
#else
    assert(mask==3 && trimA==1.f && trimB==1.f);
#endif
    std::array<float,4> peak{},rms{};
    empty={};
    late=0;
    auto start=steady_clock::now();
    for (int n=0;n<blocks;++n) {
      auto due=start+nanoseconds(int64_t(n)*block*1000000000/rate);
      if(reference) std::this_thread::sleep_until(due);
      for(int i=0;i<block;++i,++frame) {
        if(!reference) {
          auto limit=steady_clock::now()+seconds(5);
          while((a.audio.size()<3 || b.audio.size()<3) && steady_clock::now()<limit)
            std::this_thread::sleep_for(microseconds(80));
          assert(a.audio.size()>=3 && b.audio.size()>=3);
        }
        const double time=double(frame)/rate;
        const float env=.7f+.2f*std::sin(2*M_PI*2*time);
        const float l=tone?env*(1.7f*std::sin(2*M_PI*223*time)+.7f*std::sin(2*M_PI*647*time)):0;
        const float r=tone?env*(1.2f*std::sin(2*M_PI*317*time)+.5f*std::sin(2*M_PI*919*time)):0;
        if(reference) a.inputs[FM1::CV].setVoltage(std::sin(2*M_PI*997*time));
        a.inputs[FM1::AUDIO].setVoltage(l,0);
        a.inputs[FM1::AUDIO].setVoltage(r,1);
        if(n>=blocks/3) for(int s=0;s<2;++s)
          if(slots[s]->phase+44100.f/rate>=1.f && slots[s]->audio.empty()) ++empty[s];
        a.process({rate,1.f/rate,frame});
        assert(std::abs(a.outputs[4].getVoltage()-l)<1e-5f);
        assert(std::abs(a.outputs[5].getVoltage()-r)<1e-5f);
        for(int ch=0;ch<4;++ch) {
          const float v=a.outputs[ch].getVoltage();
          if(n>=blocks/3) {
            peak[ch]=std::max(peak[ch],std::abs(v));
            rms[ch]+=v*v;
          }
          if(write) std::cout.write(reinterpret_cast<const char*>(&v),sizeof(v));
        }
      }
      if(reference && steady_clock::now()>due+nanoseconds(int64_t(block)*1000000000/rate)) ++late;
    }
    for(float& v:rms) v=std::sqrt(v/((blocks-blocks/3)*block));
    std::cerr<<mask<<' '<<trimA<<' '<<trimB<<' '<<tone;
    for(int ch=0;ch<4;++ch) std::cerr<<' '<<peak[ch]<<' '<<rms[ch];
    std::cerr<<" | FIFO "<<empty[0]<<' '<<empty[1]<<" late "<<late<<'/'<<blocks<<std::endl;
    return rms;
  };
  phase(600,false,false,3,1,1);
  for(int slot=0;slot<2;++slot) {
    auto* e=slots[slot];
    std::lock_guard<std::mutex> lock(e->guard);
    assert(fm_usb_ready(e->core));
    if(names[slot][0]=='J') {
      uint8_t args[]{11,3,64};
      fm_editor_send(e->core,73,args,3);
    }
  }
  phase(380,false,false,3,1,1);
  for (int slot=0;slot<2;++slot) {
    std::lock_guard<std::mutex> lock(slots[slot]->guard);
    slots[slot]->requestedSlot=names[slot][0]=='J'?(space?193:191):62;
    slots[slot]->quietSlices=0;
  }
  phase(180,false,false,3,1,1);
  for(int slot=0;slot<2;++slot) {
    auto* e=slots[slot];
    std::lock_guard<std::mutex> lock(e->guard);
    assert(e->requestedSlot==-1);
    if(names[slot][0]=='P')
      for(int byte:{0x90,60,110,0x90,64,110,0x90,67,110}) fm_byte(e->core,byte);
  }
  if(reference) {
    phase(1125,true,false,3,1,1);
    a.setModulationRoute(0,{0,modulation::LevelB,25,60,-1});
    phase(1125,true,false,3,1,1);
    return 0;
  }
#ifndef PREVIOUS
  auto idle=phase(220,false,true,3,1,1);
  auto both=phase(560,true,true,3,1,1);
  if(space) {
    auto tail=phase(420,false,true,3,1,1);
    assert(both[0]>.015f && both[2]>.015f && idle[0]<both[0]/10 && idle[2]<both[2]/10);
    std::cerr<<"SPACE IN late tail RMS "<<tail[2]<<' '<<tail[3]<<std::endl;
    return 0;
  }
  assert(both[0]>.015f && both[2]>.015f && idle[0]<both[0]/10 && idle[2]<both[2]/10);
  auto split=phase(450,true,false,3,.25f,1);
  auto splitB=phase(450,true,false,3,1,.25f);
  auto justA=phase(495,true,false,1,1,1);
  auto justB=phase(495,true,false,2,1,1);
  auto off=phase(495,true,false,0,1,1);
  auto silentTrim=phase(495,true,false,3,0,0);
  assert(split[0]<both[0] && split[2]>both[2]*.7f);
  assert(splitB[2]<both[2] && splitB[0]>both[0]*.7f);
  assert(justA[0]>.015f && justA[2]<both[2]*.15f);
  assert(justB[2]>.015f && justB[0]<both[0]*.15f);
  assert(off[0]<.02f && off[2]<.02f && silentTrim[0]<.02f && silentTrim[2]<.02f);
  auto* saved=a.dataToJson();
  FM1 restored;
  restored.dataFromJson(saved);
  json_decref(saved);
  assert(restored.stereoInputSlots==3 && restored.stereoInputTrim[0]==0 && restored.stereoInputTrim[1]==0);
  std::cerr<<"PASS processor input enables, stereo-linked trim, no dry bleed, and reload\n";
#endif
}
