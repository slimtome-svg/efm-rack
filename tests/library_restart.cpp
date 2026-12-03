#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

using Job=FM1::UserSoundJob;
void detach(FM1& m) { m.stop=true; m.worker.join(); m.worker=std::thread([]{}); }
void step(FM1& m,int n) {
    while(n--) {
        m.advancePreset();
        const int16_t* pcm=nullptr;
        assert(fm_step(m.core,&pcm)>=0);
        m.advanceUserSound();
        if(m.userLibraryWrite) m.serviceUserLibraryWrite();
    }
}
void finish(FM1& m) {
    for(int i=0;i<2000 && m.userSoundJob!=Job::Idle;++i) step(m,256);
    assert(m.userSoundJob==Job::Idle);
}
std::vector<uint16_t> filter(FM1& m) {
    std::array<uint16_t,57600> pixels{};
    fm_lcd(m.core,pixels.data());
    std::vector<uint16_t> region;
    for(int y=28;y<61;++y) for(int x=0;x<112;++x) region.push_back(pixels[y*240+x]);
    return region;
}
int main(int argc,char** argv) {
    assert(argc==5);
    rack::Context context;
    rack::contextSet(&context);
    asset::userDir=argv[2];
    Plugin plugin;
    plugin.path=argv[1];
    pluginInstance=&plugin;
    const std::string engine=argv[3], mode=argv[4];
    const auto bytes=FM1::readBytes(plugin.path+"/Firmwares/"+engine+".fwsc");
    FM1 a;
    auto& b=*a.ensureSecondSlot();
    for(auto* m : {&a,&b}) {
        detach(*m);
        assert(m->load(engine,bytes));
        step(*m,105000);
    }
    const auto folder=a.userSoundFolder();
    const auto path=FM1::librarySoundPath(folder,"XYZ");
    const auto fingerprint=a.nativeCatalog->fingerprint;
    if (mode=="save") {
        fm_enc(a.core,2,-6); fm_enc(a.core,3,8); step(a,25000);
        const auto expected=filter(a);
        assert(a.requestUserSound(Job::SaveNew,-1,"OLD SOUND"));
        finish(a);
        const auto localFilter = filter(a);
        assert(a.requestUserSound(Job::Export,0,"OLD SOUND"));
        a.userLibrarySave=true;
        finish(a);
        assert(a.userSoundStatus=="Saved to sound library" && filter(a)==localFilter);
        assert(FM1::recordName(FM1::readLibrarySound(FM1::librarySoundPath(folder,"OLD SOUND"),fingerprint))=="OLD SOUND");
        assert(a.requestUserSound(Job::SaveNew,-1,"XYZ"));
        a.userLibrarySave=true;
        finish(a);
        assert(a.userSoundStatus=="Saved to sound library");
        assert(a.userSounds[1].name=="XYZ" && b.selectedUserSound==-1);
        const auto record=FM1::readLibrarySound(path,fingerprint);
        assert(FM1::recordName(record)=="XYZ");
        assert(FM1::readLibrarySound(path,fingerprint^1).empty());
        std::ofstream file(folder+"/expected.bin",std::ios::binary);
        file.write(reinterpret_cast<const char*>(expected.data()),expected.size()*sizeof(uint16_t));
        std::cout<<engine<<": saved from A without saving Rack patch\n";
    } else {
        const auto record=FM1::readLibrarySound(path,fingerprint);
        assert(FM1::recordName(record)=="XYZ");
        const auto baseline=filter(a);
        auto verify=[&](FM1& m) {
            const auto actual=filter(m);
            std::vector<uint16_t> expected(actual.size());
            std::ifstream file(folder+"/expected.bin",std::ios::binary);
            file.read(reinterpret_cast<char*>(expected.data()),expected.size()*sizeof(uint16_t));
            assert(file && actual==expected);
        };
        for(int i=0;i<2;++i) {
            assert(b.requestUserSound(Job::Import,-1,"XYZ"));
            b.userLibraryRecord=record;
            finish(b);
            if(b.userSoundStatus!="Loaded") std::cerr<<b.userSoundStatus<<std::endl;
            assert(b.userSoundStatus=="Loaded" && b.selectedUserSound==0);
            step(b,35000);
            verify(b);
            assert(filter(a)==baseline && !b.userSounds[1].occupied);
        }
        assert(a.requestUserSound(Job::Import,-1,"XYZ"));
        a.userLibraryRecord=record;
        finish(a);
        assert(a.userSoundStatus=="Loaded");
        step(a,35000);
        verify(a);
        verify(b);
        std::cout<<engine<<": new process and module recalled exact cutoff and resonance in B and A, with no duplicate slot\n";
    }
}
