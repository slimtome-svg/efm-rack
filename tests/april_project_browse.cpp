#include "../src/module.cpp"
#include <cassert>
#include <iostream>
#include <set>

int main(int argc,char **argv) {
  assert(argc==3);
  rack::Context context;
  rack::contextSet(&context);
  FM1 m;
  m.stop=true;
  m.worker.join();
  m.worker=std::thread([] {});
  auto package=FM1::readBytes(argv[1]);
  auto flash=FM1::readBytes(argv[2]);
  assert(!flash.empty() && m.load("April OS Beta 1.1",package,flash));
  int currentFrame=0;
  auto process=[&] {
    m.process({44100,1.f/44100,currentFrame++});
    while(!m.events.empty())m.applyEvent(m.events.shift());
  };
  auto run=[&](int n,bool capture=false) {
    uint32_t digest=2166136261u;
    float peak=0;
    while(n-->0) {
      const int16_t *audio=nullptr;
      const int count=fm_step(m.core,&audio);
      assert(count>=0);
      if(capture) for(int j=0;j<count;++j) {
        m.audio.push({audio[2*j]/32768.f,audio[2*j+1]/32768.f});
        process();
        const float x=m.outputs[0].getVoltage();
        assert(std::isfinite(x));
        peak=std::max(peak,std::abs(x));
        digest=(digest^uint16_t(std::lround(x*5000)))*16777619u;
      }
      m.advanceExperimental();
    }
    return std::make_pair(peak,digest);
  };
  auto query=[&](uint8_t opcode,std::initializer_list<uint8_t> args){
    std::vector<uint8_t> payload(args);
    fm_editor_send(m.core,opcode,payload.data(),payload.size());
    for(int attempt=0;attempt<220;++attempt) {
      run(80);
      uint8_t reply[512]{};
      const auto size=fm_editor_reply(m.core,opcode,reply,sizeof reply);
      if(size)return std::vector<uint8_t>(reply,reply+size);
    }
    return std::vector<uint8_t>();
  };
  process();
  run(68000);
  Screen browser;
  browser.m=&m;
  browser.box.size={287,121};
  browser.step();
  browser.presetsOpen=true;
  const float boundary=browser.split();
  assert(browser.native->groups.front().items.size()==4);
  auto click=[&](int project){
    browser.clickList({boundary-1,27.f});
    browser.clickList({boundary+1,27.f+project*11.f});
    assert(m.experimentalSelection.type==experimental_browser::Project);
    for(int i=0;i<220 && m.experimentalSelection.type;++i)run(240);
    assert(!m.experimentalSelection.type);
  };
  const uint8_t expected[]{0,8,17,31};
  std::set<uint32_t> digests;
  for(int project:{1,3,0,2}) {
    click(project);
    if(*m.experimentalMessage)std::cerr<<m.experimentalMessage<<std::endl;
    assert(m.selectedNative==project && !*m.experimentalMessage);
    const auto selectedTrack=query(27,{0});
    assert(!selectedTrack.empty() && selectedTrack.front()==0);
    const auto actual=query(2,{0,85});
    assert((actual==std::vector<uint8_t>{0,85,expected[project],64}));
    m.inputs[FM1::CV].channels = m.inputs[FM1::GATE].channels = 1;
    m.inputs[FM1::CV].setVoltage(0);
    m.inputs[FM1::GATE].setVoltage(10);
    process();
    const auto sound=run(4300,true);
    m.inputs[FM1::GATE].setVoltage(0);
    process();
    run(10000,true);
    assert(sound.first>.006f && digests.insert(sound.second).second);
    std::cout<<"Project "<<project+1<<" track 1 sample "<<int(expected[project]+1)
             <<" CV peak "<<sound.first<<" V, distinct PCM hash "<<std::hex<<sound.second<<std::dec<<std::endl;
  }
  assert(m.load("April OS Beta 1.1",package));
  process();
  run(68000);
  browser.step();
  browser.presetsOpen=true;
  for(int project=0;project<4;++project) {
    click(project);
    assert(m.selectedNative==-1 && std::string(m.experimentalMessage)=="Empty project");
  }
  std::cout<<"PASS four saved project recalls with distinct CV audio, and four clean empty projects ignored"<<std::endl;
}
