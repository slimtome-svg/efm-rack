#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc==2);
  auto bytes=FM1::readBytes(argv[1]);
  auto *core=fm_open(bytes.data(),bytes.size(),nullptr,0,240);
  assert(core);
  fm_enable_audio_input(core);
  fm_usb(core);
  int64_t samples=0;
  auto run=[&](int slices,int tone) {
    uint32_t hash=2166136261u;
    int peak[2]{};
    while(slices--) {
      const int16_t *audio=nullptr;
      int n=fm_step(core,&audio);
      assert(n>=0);
      for(int i=0;i<n;++i) for(int side=0;side<2;++side) {
        peak[side]=std::max(peak[side],std::abs(int(audio[2*i+side])));
        hash=(hash^uint16_t(audio[2*i+side]))*16777619u;
      }
      if(n) {
        std::vector<int16_t> pcm(2*n);
        if(tone) for(int i=0;i<n;++i,++samples) {
          pcm[2*i]=int16_t(217000*std::sin(samples*2*M_PI*220/44100));
          pcm[2*i+1]=int16_t(17000*std::sin(samples*2*M_PI*660/44100));
        }
        fm_audio_input(core,pcm.data(),n);
      }
    }
    return std::array<uint32_t,3>{uint32_t(peak[0]),uint32_t(peak[1]),hash};
  };
  run(50000,0);
  assert(fm_usb_ready(core));
  uint8_t args[]{11,3,64};
  fm_editor_send(core,73,args,sizeof(args));
  run(1200,0);
  uint8_t reply[16]{};
  const auto length=fm_editor_reply(core,73,reply,sizeof(reply));
  std::cout<<"native USB mode reply "<<length;
  for(size_t i=0;i<length;i++) std::cout<<" "<<int(reply[i]);
  std::cout<<std::endl;
  run(18000,0);
  assert(fm_usb_ready(core) && length==4 && reply[2]==3 && reply[3]==64);
  int successes=0;
  for(int slot=188;slot<197;++slot) {
    assert(fm_factory_slot(core,slot));
    run(9000,0);
    const auto base=run(1200,0);
    for(int byte:{0x90,60,110}) fm_byte(core,byte);
    auto signal=run(5500,1);
    if(slot==194) {
      for(int byte:{0x80,60,0}) fm_byte(core,byte);
      run(500,1);
      for(int pitch:{36,48,60,72}) {
        for(int byte:{0x90,pitch,127}) fm_byte(core,byte);
        const auto measured=run(5200,1);
        if(std::max(measured[0],measured[1])>std::max(signal[0],signal[1])) signal=measured;
        for(int byte:{0x80,pitch,0}) fm_byte(core,byte);
        run(500,1);
      }
    }
    for(int byte:{0x80,60,0}) fm_byte(core,byte);
    run(7000,0);
    const bool good=std::max(signal[0],signal[1])>500;
    successes+=good;
    std::cout<<"slot "<<slot<<" baseline "<<base[0]<<","<<base[1]<<" tone "<<signal[0]<<","<<signal[1]
             <<" hash "<<std::hex<<signal[2]<<std::dec<<std::endl;
  }
  fm_free(core);
  return successes!=9;
}
