#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc,char** argv) {
  assert(argc==2);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path=argv[1];
  pluginInstance=&plugin;
  FM1 m;
  m.stop=true;
  m.worker.join();
  m.worker=std::thread([]{});
  auto file=plugin.path+"/Firmwares/FMini-1 2.6.0.fwsc";
  assert(m.load("FMini-1 2.6.0",FM1::readBytes(file)));
  assert(m.inputGateModes==0xf0 && m.activeModRoutes==0);
  m.inputs[FM1::CV].channels=1;
  m.inputs[FM1::GATE].channels=1;
  const auto render=[&](int calls) {
    int peak=0;
    while(calls--) {
      const int16_t* pcm;
      const int frames=fm_step(m.core,&pcm);
      assert(frames>=0);
      for(int i=0;i<2*frames;++i) peak=std::max(peak,std::abs(int(pcm[i])));
    }
    return peak;
  };
  render(80000);
  int frame=0;
  const auto tick=[&](bool gate) {
    m.inputs[FM1::GATE].setVoltage(gate?10.f:0.f);
    m.process({48000,1.f/48000,frame++});
    std::vector<int> message;
    while(!m.events.empty()) {
      const auto event=m.events.shift();
      if(event.type==0) message.push_back(event.id);
      m.applyEvent(event);
    }
    return message;
  };
  assert(tick(false).empty());
  for(int volts:{0,1,2}) {
    m.inputs[FM1::CV].setVoltage(float(volts));
    const int note=60+12*volts;
    const auto on=tick(true);
    assert((on==std::vector<int>{0x90,note,100}));
    assert(render(14000)>10);
    assert((tick(false)==std::vector<int>{0x80,note,0}));
    render(12000);
  }
  assert(m.activeModRoutes==0);
  std::cout<<"PASS fresh CV1/Gate5 real FMini playback and notes 60/72/84 at 0/1/2 V with no modulation rows\n";
}
