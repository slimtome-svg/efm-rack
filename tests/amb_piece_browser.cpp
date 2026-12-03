#include "../src/module.cpp"
#include <cassert>
#include <iostream>
#include <memory>
int main(int argc,char **argv) {
    assert(argc==3);
    rack::Context context;
    rack::contextSet(&context);
    Plugin plug;
    plug.path=argv[1];
    pluginInstance=&plug;
    auto create=[] {
      std::unique_ptr<FM1> m(new FM1());
      m->stop=true;
      m->worker.join();
      m->worker=std::thread([]{});
      return m;
    };
    auto module=create();
    auto &m=*module;
    assert(m.load("AMB-1 1.3.2",FM1::readBytes(argv[2])) && m.nativeMailbox);
    auto run=[](FM1 &engine,int slices) {
      while(slices--) {
        const int16_t *audio=nullptr;
        engine.advancePreset();
        assert(fm_step(engine.core,&audio)>=0);
      }
    };
    auto tap=[&](FM1 &engine,int key) {
      fm_key(engine.core,key,true);
      run(engine,1800);
      fm_key(engine.core,key,false);
      run(engine,2600);
    };
    auto native=[](FM1& engine) {
      std::array<uint16_t,57600> fb{};
      fm_lcd(engine.core,fb.data());
      engine.lcd=fb;
      return native_browser::slot(*engine.nativeCatalog,fb.data());
    };
    auto probe=[&](Screen& browser,FM1& engine,const char *phase,int expected) {
      browser.presetsOpen=true;
      const auto actual=native(engine);
      browser.step();
      std::cout<<phase<<": expected "<<expected<<", native "<<actual<<", Rack highlighted "
               <<browser.lastRequested<<std::endl;
      return actual==expected && browser.lastRequested==expected;
    };
    run(m,54000);
    Screen browser;
    browser.m=&m;
    browser.box.size={287,121};
    browser.step();
    browser.chooseNative(m.nativeCatalog->groups.at(0).items.at(5));
    run(m,37000);
    if(!probe(browser,m,"Rack selected Shoreline",5)) return 3;
    fm_enc(m.core,6,1);
    run(m,37000);
    if(!probe(browser,m,"Native PRESETS advances to Glass",6)) return 4;
    tap(m,9);
    run(m,36000);
    const uint8_t *stored=nullptr;
    const auto size=fm_snapshot(m.core,&stored);
    assert(size>0);
    const std::vector<uint8_t> savedFlash(stored,stored+size);
    auto *patch=m.dataToJson();
    auto restored=create();
    restored->dataFromJson(patch);
    json_decref(patch);
    run(*restored,50000);
    const uint8_t *after=nullptr;
    const auto restoredBytes=fm_snapshot(restored->core,&after);
    assert(restoredBytes==size && std::equal(savedFlash.begin(),savedFlash.end(),after));
    Screen newBrowser;
    newBrowser.m=restored.get();
    newBrowser.box.size={287,121};
    newBrowser.step();
    if(!probe(newBrowser,*restored,"Restored Glass",6)) return 5;
    std::cout<<"Saved native pieces restored "<<size<<" flash bytes"<<std::endl;
}
