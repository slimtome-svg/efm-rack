#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

int main(int argc, char** argv) {
    assert(argc == 3);
    std::cerr << "create engine\n";
    rack::Context context;
    rack::contextSet(&context);
    engine::Engine rackEngine;
    context.engine = &rackEngine;
    Plugin plugin;
    plugin.path = argv[1];
    pluginInstance = &plugin;
    FM1 a;
    Module source;
    source.config(0,0,1,0);
    a.id=1; source.id=2;
    std::cerr << "register modules\n";
    rackEngine.addModule(&source);
    rackEngine.addModule(&a);
    engine::Cable cable;
    cable.outputModule = &source;
    cable.id=3; cable.outputId=0;
    cable.inputModule = &a;
    cable.inputId = 2;
    rackEngine.addCable(&cable);
    std::cerr << "save empty\n";
    const std::string path = argv[2];
    assert(a.saveSetup(path + "/empty.efmsetup"));
    auto& b = *a.ensureSecondSlot();
    const auto load = [&](FM1& engine, const char* name) {
        assert(engine.load(name, FM1::readBytes(plugin.path + "/Firmwares/" + name + ".fwsc")));
    };
    for (auto* slot : {&a,&b}) {
        slot->stop=true;
        slot->worker.join();
        slot->worker=std::thread([]{});
    }
    std::cerr << "load firmware\n";
    load(a,"Felucca 1.8.3");
    load(b,"FMini-1 2.6.0");
    a.restorePanelSelection(1,0);
    b.restorePanelSelection(25,0);
    const auto settle = [&](int expectedA, int expectedB) {
        for (auto* slot : {&a,&b}) for (int i=0; i<110000; ++i) {
            const int16_t* pcm = nullptr;
            slot->advancePreset();
            assert(fm_step(slot->core,&pcm)>=0);
        }
        std::cerr << "recalled " << a.selectedNative << " / " << b.selectedNative << '\n';
        assert(a.selectedNative==expectedA && b.selectedNative==expectedB);
    };
    settle(1,25);
    a.params[FM1::mixParam(0,FM1::LEVEL)].setValue(.4f);
    a.params[FM1::mixParam(1,FM1::PAN)].setValue(-.3f);
    a.params[FM1::mixParam(0,FM1::MUTE)].setValue(1);
    a.params[FM1::CROSSFADE].setValue(.65f);
    a.setStereoInputTrim(0,.27f);
    a.setOutputMode(2,true);
    b.monoRoutes[2]=1;
    a.setModulationRoute(4,{2,modulation::LevelB,-43,60,-1});
    assert(a.saveSetup(path+"/duo.efmsetup"));
    assert(a.loadSetup(path+"/empty.efmsetup"));
    assert(!a.firmwareLoaded && !b.firmwareLoaded);
    assert(a.params[FM1::CROSSFADE].getValue()==0 && !a.outputIsMono(2));
    assert(a.loadSetup(path+"/duo.efmsetup"));
    settle(1,25);
    assert(a.firmwareLoaded && b.firmwareLoaded);
    assert(a.name=="Felucca 1.8.3" && b.name=="FMini-1 2.6.0");
    assert(a.params[FM1::mixParam(0,FM1::LEVEL)].getValue()==.4f);
    assert(a.params[FM1::mixParam(1,FM1::PAN)].getValue()==-.3f);
    assert(a.params[FM1::mixParam(0,FM1::MUTE)].getValue()==1);
    assert(a.params[FM1::CROSSFADE].getValue()==.65f);
    assert(a.outputIsMono(2) && b.monoRoutes[2]==1 && a.modulationRoute(4).depth==-43);
    assert(a.stereoInputTrim[0]==.27f);
    std::ofstream(path+"/invalid.efmsetup") << "{truncated";
    assert(!a.loadSetup(path+"/invalid.efmsetup"));
    assert(!a.loadSetup(path+"/missing.efmsetup"));
    assert(!a.saveSetup(path+"/missing/unwritable.efmsetup"));
    auto* document = json_load_file((path+"/duo.efmsetup").c_str(),0,nullptr);
    auto* slot = json_object_get(json_object_get(json_object_get(document,"state"),"slots"),"b");
    json_object_set_new(slot,"package",json_string("AAAA"));
    assert(json_dump_file(document,(path+"/bad-b.efmsetup").c_str(),0)==0);
    json_decref(document);
    assert(!a.loadSetup(path+"/bad-b.efmsetup"));
    const std::string pluginPath = plugin.path;
    plugin.path = path;
    assert(!a.loadSetup(path+"/duo.efmsetup"));
    plugin.path = pluginPath;
    assert(a.name=="Felucca 1.8.3" && b.name=="FMini-1 2.6.0" && a.modulationRoute(4).depth==-43);
    assert(a.inputs[2].isConnected() && cable.inputModule==&a && cable.inputId==2);
    rackEngine.removeCable(&cable);
    rackEngine.removeModule(&a);
    rackEngine.removeModule(&source);
    context.engine=nullptr;
    std::cout << "PASS named setup recall, both slots, empty slots, mixer, routing, external cable and rejected files\n";
}
