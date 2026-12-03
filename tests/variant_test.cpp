#include "../src/module.cpp"
#include <iostream>
#include <numeric>
#include <random>
extern "C" int fm_native_factory_slot(const FirmwareMachine *);
int main(int argc, char **argv) {
  const std::string name=argv[1], file=name+".fwsc";
  auto original=FM1::readBytes("package/FM1Rack/Firmwares/"+file);
  auto profile=native_browser::identify(original);
  auto bytes=FM1::readBytes("package/FM1Rack/res/host/"+file);
  auto core=fm_open(bytes.data(),bytes.size(),nullptr,0,240);
  if(!profile || !core) return 9;
  const int16_t *audio;
  auto run=[&](int n){while(n--) if(fm_step(core,&audio)<0) std::abort();};
  run(68000);
  std::array<uint16_t,57600> frame;
  const bool nativeState = fm_native_factory_slot(core) != -2;
  auto observe=[&]() {
    if (nativeState) return fm_native_factory_slot(core);
    fm_lcd(core,frame.data());
    return native_browser::slot(*profile,frame.data());
  };
  int previous=observe();
  std::vector<int> targets;
  for(auto &group:profile->groups) for(auto &item:group.items) if(item.action==3)targets.push_back(item.id);
  std::shuffle(targets.begin(),targets.end(),std::mt19937(2026));
  for(int want:targets){
    if(!fm_factory_slot(core,want)){std::cerr<<name<<" mailbox unavailable "<<want<<std::endl;return 1;}
    int got=-1;
    for(int i=0;i<240;i++){
      run(60);got=observe();
      if(!nativeState && got>=0 && got!=previous && got!=want){std::cerr<<name<<" requested "<<want<<" intermediate "<<got<<" from "<<previous<<std::endl;return 2;}
      if(got==want && i>=40) break;
    }
    if(got!=want){std::cerr<<name<<" wanted "<<want<<" got "<<got<<" from "<<previous<<std::endl;return 3;}
    previous=want;
  }
  std::cout<<"PASS "<<name<<" "<<targets.size()<<(nativeState ? " native state acknowledgements" : " LCD fingerprints")<<std::endl;
  fm_free(core);
}
