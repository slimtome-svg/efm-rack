#include "../src/module.cpp"
#include <random>
#include <numeric>
#include <iostream>
int main(){
 std::string name="adrift-0.4.0";
 auto bytes=FM1::readBytes("package/FM1Rack/Firmwares/"+name+".fwsc");
 auto profile=native_browser::identify(bytes);auto c=fm_open(bytes.data(),bytes.size(),nullptr,0,240);
 const int16_t* audio;auto run=[&](int n){while(n--) if(fm_step(c,&audio)<0) std::abort();};
 run(68000);std::vector<int> order(24);std::iota(order.begin(),order.end(),1);std::shuffle(order.begin(),order.end(),std::mt19937(27));
 for(int want:order){
  for(int b:{0xb0,0,0,0xc0,want-1})fm_byte(c,b);
  run(4000);fm_enc(c,6,1);run(4000);
  std::array<uint16_t,57600> frame;fm_lcd(c,frame.data());
  int got=native_browser::slot(*profile,frame.data());if(got!=want){std::cerr<<want<<" got "<<got<<std::endl;return 1;}
  fm_key(c,0,true);run(1400);fm_key(c,0,false);run(2400);
 }
 std::cout<<"PASS Adrift 24 loaded performances, confirmed from current-preset menu"<<std::endl;
}
