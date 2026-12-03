#include "../src/module.cpp"
#include <cassert>
#include <iostream>
#include <set>

int main(int argc,char **argv) {
  assert(argc==3);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path=argv[1];
  pluginInstance=&plugin;
  auto make=[] {
    std::unique_ptr<FM1> m(new FM1);
    m->stop=true;m->worker.join();m->worker=std::thread([]{});
    return m;
  };
  auto m=make();
  const auto pkg=FM1::readBytes(argv[2]);
  assert(m->load("baile-0.3",pkg));
  auto run=[](FM1& mod,int n) {
    float peak=0;
    uint32_t hash=2166136261u;
    while(n-->0) {
      mod.advancePreset();
      const int16_t* pcm=nullptr;
      const int count=fm_step(mod.core,&pcm);
      assert(count>=0);
      for(int i=0;i<count*2;++i) {
        peak=std::max(peak,std::abs(float(pcm[i])));
        hash=(hash^uint16_t(pcm[i]))*16777619u;
      }
    }
    return std::make_pair(peak,hash);
  };
  int frameIndex = 0;
  auto request=[&](FM1& mod,uint8_t command,const std::vector<uint8_t>& data) {
    std::vector<uint8_t> frame{0xf0,0x7d,0x4b,0x57,command};
    uint32_t acc=0;
    int bits=0;
    for(auto b:data) {
      acc|=uint32_t(b)<<bits;
      bits+=8;
      while(bits>=7) { frame.push_back(acc&127);acc>>=7;bits-=7; }
    }
    if(bits)frame.push_back(acc&127);
    frame.push_back(0xf7);
    midi::Message message;
    message.frame=frameIndex;
    message.bytes.assign(frame.begin(),frame.end());
    mod.midiInput.onMessage(message);
    mod.process({44100,1.f/44100,frameIndex++});
    while(!mod.events.empty())mod.applyEvent(mod.events.shift());
    for(int attempt=0;attempt<400;++attempt) {
      run(mod,100);
      uint8_t raw[512]{};
      size_t len=fm_tx(mod.core,raw,sizeof(raw));
      if(len<7 || raw[0]!=0xf0 || raw[2]!=0x4b || raw[3]!=0x57 || raw[4]!=command)continue;
      std::vector<uint8_t> result;
      acc=0;
      bits=0;
      for(size_t i=5;i<len-1;++i) {
        acc|=uint32_t(raw[i]&127)<<bits;
        bits+=7;
        if(bits>=8) {result.push_back(acc&255);acc>>=8;bits-=8;}
      }
      return result;
    }
    return std::vector<uint8_t>();
  };
  auto start=[&](FM1& mod) {
    fm_usb(mod.core);mod.usbAttached=true;
    run(mod,59000);
    assert(fm_usb_ready(mod.core));
  };
  auto names=[&](FM1& mod) {
    const auto data=request(mod,6,{});
    assert(data.size()==73 && data[0]==0);
    std::array<std::string,4> result;
    for(int i=0;i<4;++i) {
      const size_t p=1+18*i;
      if(data[p])for(int k=0;k<12 && data[p+6+k];++k)result[i]+=char(data[p+6+k]);
    }
    return result;
  };
  start(*m);
  for(const auto &label:names(*m)) assert(label.empty());
  Screen clean;
  clean.m=m.get();
  clean.box.size={287,121};
  clean.step();
  const auto &sampleRows=clean.native->groups.at(5).items;
  for(int i=0;i<4;++i) {
    const auto &row=sampleRows.at(8+i);
    assert(row.id==51+i && clean.nativeLabel(row)=="MY SAMPLE "+std::to_string(i+1)+" (empty)");
    clean.chooseNative(row);
    assert(m->requestedSlot==-1 && clean.slotHint=="Empty slot");
  }
  std::cout<<"Exact native sample bank, four empty slots, each click leaves prior sound intact"<<std::endl;
  const std::array<std::string,4> wanted{{"QONE TEST","QTWO TEST","QTHR TEST","QFOU TEST"}};
  for(uint8_t slot=0;slot<4;++slot) {
    const auto begin=request(*m,2,{slot});
    assert((begin==std::vector<uint8_t>{0,slot}));
    std::vector<uint8_t> pcm(2048);
    for(size_t i=0;i<pcm.size();++i)
      pcm[i]=(i%(25+slot*11))<(12+slot*5)?uint8_t(0x96+slot*5):uint8_t(0x16+slot*5);
    uint32_t crc=~0u;
    for(const auto b:pcm) {
      crc^=b;
      for(int k=0;k<8;++k) crc=(crc>>1)^((crc&1)?0xedb88320u:0);
    }
    for(size_t p=0;p<pcm.size();p+=256) {
      std::vector<uint8_t> data{slot,uint8_t(p),uint8_t(p>>8),uint8_t(p>>16)};
      data.insert(data.end(),pcm.begin()+p,pcm.begin()+p+256);
      assert((request(*m,3,data)==std::vector<uint8_t>{0,slot,uint8_t(p),uint8_t(p>>8),uint8_t(p>>16)}));
    }
    std::vector<uint8_t> end(37);
    end[0]=slot;
    auto put=[&](int at,uint32_t value){for(int i=0;i<4;++i)end[at+i]=uint8_t(value>>(8*i));};
    put(1,0x504d5342u);put(5,pcm.size());put(9,22050);put(25,~crc);
    std::copy(wanted[slot].begin(),wanted[slot].end(),end.begin()+13);
    assert((request(*m,4,end)==std::vector<uint8_t>{0,slot}));
    std::cout<<"Native import slot "<<int(slot+1)<<" "<<wanted[slot]<<std::endl;
  }
  assert(names(*m)==wanted);
  auto *patch=m->dataToJson();
  auto restored=make();
  restored->dataFromJson(patch);
  json_decref(patch);
  start(*restored);
  assert(names(*restored)==wanted);
  std::cout<<"Four distinct names and samples survived a Rack patch reload"<<std::endl;
  Screen screen;
  screen.m=restored.get();screen.box.size={287,121};screen.step();
  const auto &items=screen.native->groups.at(5).items;
  std::set<uint32_t> hashes;
  for(int index=0;index<4;++index) {
    const auto& item=*std::find_if(items.begin(),items.end(),[&](const native_browser::Item&i){return i.id==51+index;});
    assert(screen.nativeLabel(item)==wanted[index]);
    std::cout<<"Rack sample row "<<index+1<<" label "<<screen.nativeLabel(item)<<std::endl;
    screen.chooseNative(item);
    run(*restored,18500);
    for(int v:{0x90,48,108})fm_usb_byte(restored->core,v);
    const auto audio=run(*restored,9600);
    for(int v:{0x80,48,0})fm_usb_byte(restored->core,v);
    run(*restored,16000);
    assert(audio.first>64 && hashes.insert(audio.second).second);
    std::cout<<"Loaded user sample "<<wanted[index]<<" peak "<<audio.first<<" PCM"<<std::endl;
  }
  const auto &first=items.at(8);
  assert((request(*restored,5,{0})==std::vector<uint8_t>{0,0}));
  assert(screen.nativeLabel(first)=="MY SAMPLE 1 (empty)");
  screen.chooseNative(first);
  assert(restored->requestedSlot==-1 && screen.slotHint=="Empty slot");
  std::cout<<"Native erase clears the Rack name and prevents an empty recall"<<std::endl;
  screen.presetsOpen=true;
  screen.step();
  assert(screen.lastRequested==54);
  for(int key:{8,6}) {
    fm_key(restored->core,key,true);
    run(*restored,1800);
    fm_key(restored->core,key,false);
    run(*restored,2800);
  }
  fm_enc(restored->core,1,-8);
  run(*restored,5500);
  screen.step();
  assert(screen.lastRequested==54);
  fm_enc(restored->core,1,1);
  run(*restored,9500);
  screen.step();
  std::cout<<"Native next track browser readback "<<screen.lastRequested<<std::endl;
  assert(screen.lastRequested==22);
  std::cout<<"Native track change updates the Rack highlight from user sample 4 to factory Tine EP"<<std::endl;
}
