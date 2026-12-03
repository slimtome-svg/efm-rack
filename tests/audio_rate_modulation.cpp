#ifdef PREVIOUS
#include "../../stereo-pan-source/src/module.cpp"
#else
#include "../src/module.cpp"
#endif
#include <cassert>
#include <iostream>

struct VoltageSource : Module {
  float voltage=0;
  VoltageSource() {config(0,0,1,0);}
  void process(const ProcessArgs&) override { outputs[0].setVoltage(voltage); }
};

int main(int argc,char** argv) {
  assert(argc==2);
  rack::Context context; rack::contextSet(&context);
  engine::Engine rackEngine;
  context.engine=&rackEngine;
  rackEngine.setSampleRate(48000);
  Plugin plugin; plugin.path=argv[1]; pluginInstance=&plugin;
  FM1 a; auto& b=*a.ensureSecondSlot();
  std::array<FM1*,2> slots{&a,&b};
  Module sink; sink.config(0,4,0,0);
  VoltageSource external;
  a.id=1; sink.id=2; external.id=3;
  for(auto* e:slots) {
    e->stop=true; e->worker.join(); e->worker=std::thread([]{});
    assert(e->load("FMini-1 2.6.0",FM1::readBytes(plugin.path+"/Firmwares/FMini-1 2.6.0.fwsc")));
    for(int n=0;n<50000;++n) {
      const int16_t* pcm;
      assert(fm_step(e->core,&pcm)>=0);
    }
    for (int byte:{0x90,e==&a?48:60,110}) fm_byte(e->core,byte);
  }
  rackEngine.addModule(&a); rackEngine.addModule(&sink); rackEngine.addModule(&external);
  std::array<engine::Cable,5> cables;
  for(int port=0; port<4; ++port) {
    auto& c=cables[port]; c.id=port+8; c.outputModule=&a; c.inputModule=&sink;
    c.outputId=port; c.inputId=port;
    rackEngine.addCable(&c);
  }
  auto& modCable=cables[4]; modCable.id=20; modCable.inputModule=&a; modCable.inputId=1;
  int frame=0;
  auto phase=[&](int source,int targetSlot,int depth,int frequency) {
    modCable.outputModule=source<0?static_cast<Module*>(&external):static_cast<Module*>(&a);
    modCable.outputId=source<0?0:source;
    rackEngine.addCable(&modCable);
    const bool pan=frequency==7000;
    a.setModulationRoute(0,{1,pan?modulation::PanA:
      targetSlot?modulation::LevelB:modulation::LevelA,depth,60,-1});
    float error=0,voltagePeak=0,dryPeak=0, cableError=0, cableNowError=0;
    double gainEnergy=0;
    float lastOutput=0,lastExternal=0;
    for(int i=0;i<12000;++i,++frame) {
      for(auto* e:slots) while(e->audio.size()<64) {
        const int16_t* pcm;
        const int n=fm_step(e->core,&pcm);
        assert(n>=0);
        for(int i=0;i<n;++i) e->audio.push({pcm[2*i]/32768.f,pcm[2*i+1]/32768.f});
      }
      external.voltage=std::sin(2*M_PI*frequency*frame/48000.);
      const float input=a.inputs[1].getVoltage();
      rackEngine.stepBlock(1);
      const auto raw=slots[targetSlot]->previousSynth;
      const float l=a.outputs[2*targetSlot].getVoltage(), r=a.outputs[2*targetSlot+1].getVoltage();
      if(i>=2000) {
        const float d=input*depth*.001f;
        const float level=pan?1.f:clamp(1.f+1.5f*d,0.f,1.5f);
        const float expectedL=raw.l*level*(pan?1.f-std::max(0.f,d):1.f);
        const float expectedR=raw.r*level*(pan?1.f+std::min(0.f,d):1.f);
        error=std::max({error,std::abs(l-expectedL),std::abs(r-expectedR)});
        dryPeak=std::max({dryPeak,std::abs(raw.l),std::abs(raw.r)});
        voltagePeak=std::max(voltagePeak,std::abs(input));
        if(std::abs(raw.l)>.015f) gainEnergy+=(l/raw.l-1.f)*(l/raw.l-1.f);
        cableError=std::max(cableError,std::abs(input-(source<0?lastExternal:lastOutput)));
        cableNowError=std::max(cableNowError,std::abs(input-(source<0?external.voltage:a.outputs[source].getVoltage())));
      }
      lastExternal=external.voltage;
      lastOutput=source<0?0:a.outputs[source].getVoltage();
    }
    rackEngine.removeCable(&modCable);
    std::cout<<source<<','<<targetSlot<<','<<depth<<','<<frequency<<','<<dryPeak<<','
             <<voltagePeak<<','<<error<<','<<cableError<<','<<cableNowError<<','<<std::sqrt(gainEnergy/10000)<<std::endl;
    assert(dryPeak>.01f && voltagePeak>.01f && cableError<1e-5f);
#ifndef PREVIOUS
    assert(error<.0001f);
#endif
  };
  std::cout<<"Source output (-1 external),Target slot (0 A),Amount,External Hz,Dry peak V,CV peak V,Max sample error V,One sample cable error V,Same sample cable error V,Gain modulation RMS"<<std::endl;
  for(int depth:{100,25,0,-100}) phase(-1,0,depth,997);
  phase(-1,0,100,7000);
  phase(0,1,100,0);
  phase(2,0,100,0);
  for(int port=0;port<4;++port) rackEngine.removeCable(&cables[port]);
  rackEngine.removeModule(&external); rackEngine.removeModule(&sink); rackEngine.removeModule(&a);
  context.engine=nullptr;
}
