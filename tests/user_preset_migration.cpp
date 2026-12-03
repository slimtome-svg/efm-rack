#define main existingLibraryTest
#include "library_restart.cpp"
#undef main
#include <set>

int main(int argc,char** argv) {
    assert(argc==4);
    rack::Context context;
    rack::contextSet(&context);
    asset::userDir=argv[2];
    Plugin plugin;
    plugin.path=argv[1];
    pluginInstance=&plugin;
    const std::string engine=argv[3];
    const auto bytes=FM1::readBytes(plugin.path+"/Firmwares/"+engine+".fwsc");
    FM1 source;
    detach(source);
    auto oldPatch=[&](int cutoff,int resonance) {
        assert(source.load(engine,bytes));
        step(source,105000);
        fm_enc(source.core,2,cutoff);
        fm_enc(source.core,3,resonance);
        step(source,35000);
        assert(source.requestUserSound(Job::SaveNew,-1,"XYZ"));
        finish(source);
        assert(source.userSoundStatus=="Saved");
        auto* patch=source.dataToJson();
        json_object_del(patch,"userPresetLibraryReady");
        return patch;
    };
    auto* old=oldPatch(-6,8);
    const auto original=filter(source);
    auto* conflict=oldPatch(10,-7);
    assert(filter(source)!=original);
    const auto variant=filter(source);
    auto* slots=json_object();
    json_object_set(slots,"b",old);
    // Keep the B fixture free of the outer slot list.
    auto* aState=json_deep_copy(old);
    json_object_set_new(aState,"slots",slots);
    const std::string folder=source.userSoundFolder();
    const auto fingerprint=source.nativeCatalog->fingerprint;
    const auto library=[&] {
        std::set<std::string> names;
        for (const auto& path : system::getEntries(folder)) {
            if (system::getExtension(path)!=".efmsound") continue;
            names.insert(FM1::recordName(FM1::readLibrarySound(path,fingerprint)));
        }
        return names;
    };
    FM1 reopened;
    auto& b=*reopened.ensureSecondSlot();
    detach(reopened);
    detach(b);
    auto finishMigration=[&](FM1& a,FM1& b) {
        for(int i=0;i<2500 && (a.legacyUserPresetsPending || b.legacyUserPresetsPending);++i) {
            step(a,128);
            step(b,128);
        }
        assert(!a.legacyUserPresetsPending && !b.legacyUserPresetsPending);
    };
    reopened.dataFromJson(aState);
    finishMigration(reopened,b);
    assert((library()==std::set<std::string>{"XYZ"}));
    reopened.dataFromJson(conflict);
    finishMigration(reopened,b);
    assert((library()==std::set<std::string>{"XYZ","XYZ 2"}));
    reopened.dataFromJson(aState);
    finishMigration(reopened,b);
    reopened.dataFromJson(conflict);
    finishMigration(reopened,b);
    assert((library()==std::set<std::string>{"XYZ","XYZ 2"}));
    auto* upgraded=reopened.dataToJson();
    assert(json_is_true(json_object_get(upgraded,"userPresetLibraryReady")));
    reopened.dataFromJson(upgraded);
    assert(!reopened.legacyUserPresetsPending);
    const auto read=[&](const std::string& name) {
        return FM1::readLibrarySound(FM1::librarySoundPath(folder,name),fingerprint);
    };
    FM1 fresh;
    auto& fb=*fresh.ensureSecondSlot();
    detach(fresh);
    detach(fb);
    auto recall=[&](FM1& slot,const char* name,const std::vector<uint16_t>& expected) {
        assert(slot.load(engine,bytes));
        step(slot,105000);
        assert(slot.requestUserSound(Job::Import,-1,name));
        slot.userLibraryRecord=read(name);
        finish(slot);
        assert(slot.userSoundStatus=="Loaded");
        step(slot,35000);
        assert(filter(slot)==expected);
    };
    recall(fb,"XYZ",original);
    recall(fresh,"XYZ 2",variant);
    auto* associatedState=fresh.dataToJson();
    assert(std::string(json_string_value(json_object_get(associatedState,"userPresetName")))=="XYZ 2");
    fresh.dataFromJson(associatedState);
    finish(fresh);
    assert(fresh.userSoundStatus=="Loaded" && fresh.userPresetName=="XYZ 2");
    json_decref(associatedState);
    const auto replaced=FM1::renamedLibraryRecord(read("XYZ 2"),"XYZ 2","XYZ");
    assert(FM1::writeLibrarySound(FM1::librarySoundPath(folder,"XYZ"),fingerprint,replaced,true));
    reopened.dataFromJson(aState);
    finishMigration(reopened,b);
    assert((library()==std::set<std::string>{"XYZ","XYZ 2"}));
    recall(fb,"XYZ",variant);
    std::atomic<int> successes{0};
    const auto concurrent=FM1::renamedLibraryRecord(replaced,"XYZ","Race");
    auto migrate=[&] { if(FM1::migrateLibrarySound(folder,fingerprint,concurrent)) ++successes; };
    std::thread first(migrate),second(migrate);
    first.join();
    second.join();
    assert(successes==2 && (library()==std::set<std::string>{"Race","XYZ","XYZ 2"}));
    assert(FM1::readLibrarySound(FM1::librarySoundPath(folder,"XYZ"),fingerprint^1).empty());
    json_decref(upgraded);
    json_decref(aState);
    json_decref(old);
    json_decref(conflict);
    std::cout<<engine<<": legacy A/B dedup, distinct XYZ conflict, reopen, concurrent imports, receipt after replace, and exact fresh-slot cutoff/resonance passed\n";
}
