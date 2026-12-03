#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main() {
  rack::Context context; rack::contextSet(&context);
  FM1 a; auto& b=*a.ensureSecondSlot();
  a.nativeAudioInput=b.nativeAudioInput=true;
  a.firmwareLoaded=b.firmwareLoaded=true;
  assert(a.stereoInputSlots==3 && a.stereoInputTrim[0]==1.f && a.stereoInputTrim[1]==1.f);
  a.inputs[FM1::AUDIO].channels=2;
  a.inputs[FM1::AUDIO].setVoltage(2,0);
  a.inputs[FM1::AUDIO].setVoltage(-1,1);
  a.routes[2]=2; // dry monitor
  a.outputs[2].channels=1;
  int frame=0;
  auto capture=[&](float trimA,float trimB,unsigned mask) {
    a.stereoInputSlots=mask;
    a.setStereoInputTrim(0,trimA);
    a.setStereoInputTrim(1,trimB);
    Frame lastA{},lastB{};
    for(int i=0;i<4000;++i) {
      a.process({48000,1.f/48000,frame++});
      if(!a.audioInput.empty()) lastA=a.audioInput.shift();
      if(!b.audioInput.empty()) lastB=b.audioInput.shift();
      assert(a.outputs[4].getVoltage()==2.f && a.outputs[5].getVoltage()==-1.f);
    }
    float expectedA=(mask&1)?trimA:0, expectedB=(mask&2)?trimB:0;
    for(auto [value,g]:{std::pair{lastA,expectedA},std::pair{lastB,expectedB}}) {
      assert(std::abs(value.l-2*g)<.0001f && std::abs(value.r+g)<.0001f);
    }
  };
  capture(1,1,3);
  capture(.25f,.7f,3);
  capture(.25f,.7f,2);
  capture(.25f,.7f,1);
  capture(.25f,.7f,0);
  capture(0,0,3);
  capture(.25f,.7f,2);
  auto* state=a.dataToJson();
  FM1 restore;
  restore.dataFromJson(state);
  assert(restore.stereoInputSlots==2 && restore.stereoInputTrim[0]==.25f &&
         restore.stereoInputTrim[1]==.7f);
  json_object_del(state,"stereoInputSlots");
  json_object_del(state,"stereoInputTrim");
  restore.dataFromJson(state);
  assert(restore.stereoInputSlots==3 && restore.stereoInputTrim[0]==1.f &&
         restore.stereoInputTrim[1]==1.f);
  json_decref(state);
  std::cout<<"PASS linked stereo trim and mask for both/either/neither, dry independent, saved trim and legacy unity\n";
}
