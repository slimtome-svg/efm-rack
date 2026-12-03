#include "../src/module.cpp"
#include <numeric>
#include <random>
#include <iostream>
int main(int argc,char**argv){
 rack::Context ctx;rack::contextSet(&ctx);FM1 m;m.stop=true;m.worker.join();m.worker=std::thread([]{});
 std::string name=argv[1];auto b=FM1::readBytes("package/FM1Rack/Firmwares/"+name+".fwsc");if(!m.load(name,b))return 1;
 const auto *p=m.nativeCatalog;
 const int16_t*audio;auto run=[&](int n){while(n--){m.advancePreset();if(fm_step(m.core,&audio)<0)std::abort();}};
 run(68000);std::array<uint16_t,57600>lcd;auto observe=[&](){fm_lcd(m.core,lcd.data());return native_browser::slot(*p,lcd.data());};
 std::vector<int> ids;
 for(auto &g:p->groups)for(auto &v:g.items)if(v.action==3)ids.push_back(v.id);
 std::shuffle(ids.begin(),ids.end(),std::mt19937(335));int prev=observe();
 for(int want:ids){
  m.requestedSlot=want;m.quietSlices=0;int got=-1;
  for(int i=0;i<160;i++){run(50);got=observe();
    if(got>=0 && got!=prev && got!=want){std::cerr<<name<<" intermediate "<<got<<" from "<<prev<<" to "<<want<<std::endl;return 2;}
    if(got==want && i>=20 && m.requestedSlot<0)break;
  }
  if(got!=want || m.requestedSlot>=0){std::cerr<<name<<" want "<<want<<" got "<<got<<std::endl;return 3;}
  prev=got;
 }
 std::cout<<"PASS "<<name<<" "<<ids.size()<<std::endl;
}
