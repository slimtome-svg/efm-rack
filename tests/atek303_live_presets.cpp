#include "../src/module.cpp"
#include <cassert>
#include <iostream>
#include <set>

int main(int argc,char **argv) {
  assert(argc==3);
  rack::Context ctx;
  rack::contextSet(&ctx);
  Plugin plug;
  plug.path=argv[1];
  pluginInstance=&plug;
  auto open=[] {
    std::unique_ptr<FM1> m(new FM1());
    m->stop=true;
    m->worker.join();
    m->worker=std::thread([]{});
    return m;
  };
  const auto package=FM1::readBytes(argv[2]);
  auto m=open();
  assert(m->load("atek303-1.4",package) && m->nativeMailbox);
  int frame=0;
  auto process=[&](FM1& engine) {
    engine.process({44100,1.f/44100,frame++});
    while(!engine.events.empty())engine.applyEvent(engine.events.shift());
  };
  auto step=[&](FM1& engine,int n,bool audio=false) {
    float peak=0;
    uint32_t hash=2166136261u;
    while(n-->0) {
      const int16_t *pcm=nullptr;
      engine.advancePreset();
      const int count=fm_step(engine.core,&pcm);
      assert(count>=0);
      if(audio)for(int j=0;j<count;++j) {
        engine.audio.push({pcm[2*j]/32768.f,pcm[2*j+1]/32768.f});
        process(engine);
        const float value=engine.outputs[0].getVoltage();
        assert(std::isfinite(value));
        peak=std::max(peak,std::abs(value));
        hash=(hash^uint16_t(std::lround(value*5000)))*16777619u;
      }
    }
    return std::make_pair(peak,hash);
  };
  auto tap=[&](FM1& engine,int id) {
    fm_key(engine.core,id,true);
    step(engine,1800);
    fm_key(engine.core,id,false);
    step(engine,2500);
  };
  auto setup=[](Screen& screen,FM1& engine) {
    screen.m=&engine;
    screen.box.size={287,121};
    screen.step();
    screen.presetsOpen=true;
    screen.step();
  };
  auto click=[](Screen& screen,int slot) {
    const int count=screen.native->groups.front().items.size();
    screen.presetOffset=std::min(slot-1,count-screen.rows());
    const int row=slot-1-screen.presetOffset;
    screen.clickList({screen.split()+1,27.f+11.f*row});
  };
  auto select=[&](Screen& screen,FM1& engine,int slot) {
    screen.presetsOpen=true;
    click(screen,slot);
    step(engine,11000);
    screen.step();
    assert(screen.lastRequested==slot%32);
  };
  step(*m,53000);
  Screen screen;
  setup(screen,*m);
  const std::vector<std::string> factory={
    "COSMIC TRAX","MELTED BOX","ELECTRIC PULSE","ACID TRAX","DUB ACID","HYPER BLOB",
    "FUZZY SNAKE","SPACE MELT","LASER PULSE","BUBBLE ZAP","BENT LINE","SQUELCH GOO"
  };
  const auto &items=screen.native->groups.front().items;
  assert(items.size()==32);
  for(int i=0;i<32;++i) {
    assert(items[i].id==(i+1)%32);
    const std::string expected=i<12?factory[i]:std::to_string(i+1)+" (empty)";
    assert(screen.nativeLabel(items[i])==expected);
  }
  select(screen,*m,6);
  for(int empty=13;empty<=32;++empty) {
    click(screen,empty);
    screen.step();
    assert(m->requestedSlot==-1 && screen.slotHint=="Empty slot" && screen.lastRequested==6);
  }
  std::cout<<"PASS 12 factory labels, clean native order 1–32, and 20 empty clicks retain the active patch"<<std::endl;

  std::set<std::string> user;
  auto author=[&](int source,int target) {
    select(screen,*m,source);
    tap(*m,8);
    tap(*m,9);
    fm_enc(m->core,6,target-source);
    step(*m,5500);
    tap(*m,9);
    step(*m,16500);
    screen.step();
    assert(screen.lastRequested==target%32);
    const auto name=screen.nativeLabel(items[target-1]);
    assert(!name.empty() && name.find("empty")==std::string::npos);
    assert(user.insert(name).second);
    return name;
  };
  const auto name13=author(1,13);
  const auto name32=author(12,32);
  auto *patch=m->dataToJson();
  auto restored=open();
  restored->dataFromJson(patch);
  json_decref(patch);
  step(*restored,54000);
  Screen restoredBrowser;
  setup(restoredBrowser,*restored);
  const auto &loaded=restoredBrowser.native->groups.front().items;
  assert(restoredBrowser.nativeLabel(loaded[12])==name13);
  assert(restoredBrowser.nativeLabel(loaded[31])==name32);
  std::set<uint32_t> digests;
  process(*restored);
  for(int target:{32,13}) {
    select(restoredBrowser,*restored,target);
    tap(*restored,8);
    restored->inputs[FM1::CV].channels = restored->inputs[FM1::GATE].channels = 1;
    restored->inputs[FM1::CV].setVoltage(-1);
    restored->inputs[FM1::GATE].setVoltage(10);
    process(*restored);
    const auto audio=step(*restored,13000,true);
    assert(audio.first>.01f && digests.insert(audio.second).second);
    restored->inputs[FM1::GATE].setVoltage(0);
    process(*restored);
    step(*restored,18000,true);
    std::cout<<"User slot "<<target<<' '<<restoredBrowser.nativeLabel(loaded[target-1])
             <<", fresh patch trigger peak "<<audio.first<<" V"<<std::endl;
  }
  select(restoredBrowser,*restored,1);
  tap(*restored,8);
  restored->inputs[FM1::RESET].setVoltage(10);
  process(*restored);
  restored->inputs[FM1::RESET].setVoltage(0);
  float clocked=0;
  for(int tick=0;tick<96;++tick) {
    restored->inputs[FM1::CLOCK].setVoltage(10);
    process(*restored);
    clocked=std::max(clocked,step(*restored,240,true).first);
    restored->inputs[FM1::CLOCK].setVoltage(0);
    process(*restored);
    clocked=std::max(clocked,step(*restored,240,true).first);
  }
  assert(clocked>.01f);
  std::cout<<"96 external Rack clock pulses after Reset drove sequence audio, peak "<<clocked<<" V"<<std::endl;
  fm_byte(restored->core,0xfc);
  step(*restored,4000);
  select(restoredBrowser,*restored,32);
  // The native preset-list shortcut uses two ENV presses to delete.
  tap(*restored,4);
  tap(*restored,4);
  step(*restored,13500);
  restoredBrowser.step();
  assert(restoredBrowser.nativeLabel(loaded[31])=="32 (empty)");
  assert(restoredBrowser.lastRequested==-1);
  click(restoredBrowser,32);
  assert(restored->requestedSlot==-1 && restoredBrowser.slotHint=="Empty slot");
  std::cout<<"Deleting the active native user slot updates its Rack label and removes the active highlight"<<std::endl;
}
