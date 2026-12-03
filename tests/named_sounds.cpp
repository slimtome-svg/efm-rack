#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

using Job=FM1::UserSoundJob;
using Clock=std::chrono::steady_clock;

void stopWorker(FM1& slot) {
    slot.stop=true;
    slot.worker.join();
    slot.worker=std::thread([]{});
}
void step(FM1& slot,int count) {
    while(count--) {
        slot.advancePreset();
        const int16_t* pcm=nullptr;
        assert(fm_step(slot.core,&pcm)>=0);
        slot.advanceUserSound();
    }
}
void finish(FM1& slot) {
    for(int i=0;i<2000 && slot.userSoundJob!=Job::Idle;++i) step(slot,256);
    assert(slot.userSoundJob==Job::Idle);
}
std::vector<uint16_t> filter(FM1& slot) {
    std::array<uint16_t,57600> pixels{};
    fm_lcd(slot.core,pixels.data());
    std::vector<uint16_t> region;
    for(int y=28;y<61;++y) for(int x=0;x<112;++x) region.push_back(pixels[y*240+x]);
    return region;
}
std::vector<uint8_t> savedFlash(FM1& slot) {
    const uint8_t* bytes=nullptr;
    const size_t size=fm_snapshot(slot.core,&bytes);
    return size ? std::vector<uint8_t>(bytes,bytes+size) : std::vector<uint8_t>{};
}
void adjust(FM1& slot,int cutoff,int resonance) {
    fm_enc(slot.core,2,cutoff);
    fm_enc(slot.core,3,resonance);
    step(slot,25000);
}

int main(int argc,char** argv) {
    assert(argc==3 || argc==4);
    rack::Context context;
    rack::contextSet(&context);
    Plugin plugin;
    plugin.path=argv[1];
    pluginInstance=&plugin;
    const std::string engine=argv[2];
    const auto pkg=FM1::readBytes(plugin.path+"/Firmwares/"+engine+".fwsc");
    FM1 a;
    FM1& b=*a.ensureSecondSlot();
    for (auto* slot : {&a,&b}) {
        stopWorker(*slot);
        assert(slot->load(engine,pkg));
        step(*slot,105000);
    }
    a.params[FM1::CROSSFADE].setValue(.4f);
    a.setModulationRoute(4,{1,modulation::LevelB,-20,60,-1});
    adjust(a,-7,6);
    const auto original=filter(a);
    assert(a.requestUserSound(Job::Read));
    assert(a.requestUserSound(Job::SaveNew,-1,"XYZ"));
    assert(a.userSoundStatus=="Saving…" && !a.requestUserSound(Job::SaveNew,-1,"DUP"));
    finish(a);
    assert(a.selectedUserSound==0 && a.userSounds[0].name=="XYZ");
    assert(b.selectedUserSound==-1 && !b.userSounds[0].occupied);
    adjust(b,-3,10);
    const auto bValue=filter(b);
    assert(b.requestUserSound(Job::SaveNew,-1,"OTHER"));
    finish(b);
    assert(b.userSounds[0].name=="OTHER");
    adjust(a,5,-4);
    const auto replacement=filter(a);
    assert(original!=replacement);
    assert(a.requestUserSound(Job::Replace,0,"UNRELATED"));
    finish(a);
    assert(a.userSounds[0].name=="XYZ" && a.userSoundStatus=="Bank changed. Try again.");
    assert(a.requestUserSound(Job::Replace,0,"XYZ"));
    finish(a);
    assert(a.userSoundStatus=="Saved");
    assert(!a.requestUserSound(Job::SaveNew,-1,""));
    assert(a.requestUserSound(Job::SaveNew,-1,"xyz"));
    finish(a);
    assert(a.userSoundStatus=="Name exists. Use Replace." && !a.userSounds[1].occupied);
    assert(a.requestUserSound(Job::SaveNew,-1,"SECOND"));
    finish(a);
    assert(a.selectedUserSound==1 && a.userSounds[1].name=="SECOND");
    adjust(a,-12,14);
    assert(filter(a)!=replacement);
    assert(a.requestUserSound(Job::Load,0));
    assert(a.userSoundStatus=="Loading…" && !a.requestUserSound(Job::Load,1));
    finish(a);
    step(a,30000);
    assert(filter(a)==replacement && filter(b)==bValue);
    assert(a.params[FM1::CROSSFADE].getValue()==.4f && a.modulationRoute(4).depth==-20);
    auto* state=a.dataToJson();
    FM1 recall;
    stopWorker(recall);
    auto& other=*recall.ensureSecondSlot();
    stopWorker(other);
    recall.dataFromJson(state);
    json_decref(state);
    finish(recall); finish(other);
    step(recall,40000); step(other,40000);
    assert(filter(recall)==replacement && filter(other)==bValue);
    assert(recall.selectedUserSound==0 && other.selectedUserSound==0);
    if (argc==4) {
        for (int i=2;i<FM1::userSoundCapacity;++i) {
            assert(a.requestUserSound(Job::SaveNew,-1,"FILL "+std::to_string(i)));
            finish(a);
            assert(a.selectedUserSound==i);
        }
        const auto before=savedFlash(a);
        assert(a.requestUserSound(Job::SaveNew,-1,"FULL"));
        finish(a);
        assert(a.userSoundStatus=="Bank full. Use Replace." && savedFlash(a)==before);
        std::cout<<"Full bank preserved all saved bytes\n";
    }
    std::cout<<engine<<": save new, replace, duplicate-click and name protection, cutoff/resonance, independent slot, and fresh recall passed\n";
}
