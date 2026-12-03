#include "../src/module.cpp"
#include <cassert>
#include <cmath>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc==4);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path=argv[1];
  pluginInstance=&plugin;
  FM1 module;
  const auto name=system::getStem(argv[2]);
  assert(module.load(name,FM1::readBytes(argv[2])));
  module.routes[0]=1;
  module.routes[1]=2;
  module.inputs[FM1::AUDIO].channels=2;
  module.inputs[FM1::CV].setVoltage(0);
  module.inputs[FM1::GATE].setVoltage(0);
  const float rate=std::stof(argv[3]);
  int waits=0;
  int64_t index=0;
  auto capture=[&](int total,bool tone=false) {
    float peak=0;
    long double energy=0;
    for(int i=0;i<total;++i) {
      if(module.audio.size()<3) {
        ++waits;
        auto limit=steady_clock::now()+seconds(20);
        while(module.audio.size()<3 && steady_clock::now()<limit)
          std::this_thread::sleep_for(microseconds(200));
        assert(module.audio.size()>=3);
      }
      const float left=tone?1.5f*std::sin(index*2*M_PI*220/rate):0.f;
      const float right=tone?1.3f*std::sin(index*2*M_PI*660/rate):0.f;
      ++index;
      module.inputs[FM1::AUDIO].setVoltage(left,0);
      module.inputs[FM1::AUDIO].setVoltage(right,1);
      module.process({rate,1.f/rate,i});
      assert(std::abs(module.outputs[2].getVoltage()-left)<.0001f);
      assert(std::abs(module.outputs[3].getVoltage()-right)<.0001f);
      for(int ch=0;ch<2;++ch) {
        const float value=module.outputs[ch].getVoltage();
        assert(std::isfinite(value));
        peak=std::max(peak,std::abs(value));
        energy+=value*value;
      }
    }
    return std::make_pair(peak,std::sqrt(double(energy/total/2)));
  };
  module.process({rate,1.f/rate,0});
  capture(int(rate*4));
  {
    std::lock_guard<std::mutex> lock(module.guard);
    assert(fm_usb_ready(module.core));
    uint8_t mode[]{11,3,64};
    fm_editor_send(module.core,73,mode,sizeof(mode));
  }
  capture(int(rate*2));
  {
    std::lock_guard<std::mutex> lock(module.guard);
    assert(fm_usb_ready(module.core));
    module.requestedSlot=191;
    module.quietSlices=0;
  }
  capture(int(rate*.5));
  const auto idle=capture(int(rate*.4));
  const auto tone=capture(int(rate*1),true);
  const auto silence=capture(int(rate*1));
  std::cout<<name<<" "<<rate<<" Hz | idle "<<idle.first<<"/"<<idle.second
           <<" V | wet tone "<<tone.first<<"/"<<tone.second<<" V | after "
           <<silence.first<<"/"<<silence.second<<" V | dry pair matched exact throughout"<<std::endl;
  return tone.second > .01 && tone.second > 10*idle.second ? 0 : 3;
}
