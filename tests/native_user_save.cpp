#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

int main(int argc,char** argv) {
    assert(argc==4);
    rack::Context context;
    rack::contextSet(&context);
    Plugin plugin;
    plugin.path=argv[1];
    pluginInstance=&plugin;
    FM1 m;
    m.stop=true; m.worker.join(); m.worker=std::thread([]{});
    const std::string name=argv[2], dir=argv[3];
    const bool felucca=name.find("Felucca")==0;
    assert(m.load(name,FM1::readBytes(plugin.path+"/Firmwares/"+name+".fwsc")));
    auto step=[&](int count) {
        while(count--) {
            const int16_t* pcm;
            m.advancePreset();
            assert(fm_step(m.core,&pcm)>=0);
        }
    };
    auto turn=[&](int index,int ticks) {
        fm_enc(m.core,index+1,ticks);
        step(2000);
    };
    auto tap=[&](int key) {
        fm_key(m.core,key,true); step(4300);
        fm_key(m.core,key,false); step(4300);
    };
    auto lcd=[&](const std::string& tag) {
        std::array<uint16_t,57600> pixels{};
        fm_lcd(m.core,pixels.data());
        std::ofstream out(dir+"/"+(felucca?"felucca":"clipper")+"-"+tag+".ppm",std::ios::binary);
        out<<"P6\n240 240\n255\n";
        for(auto pixel:pixels) for(auto value:{(pixel>>11)*255/31,((pixel>>5)&63)*255/63,(pixel&31)*255/31})
            out.put(char(value));
        return pixels;
    };
    auto flash=[&] {
        const uint8_t* bytes=nullptr;
        const auto count=fm_snapshot(m.core,&bytes);
        return count ? std::vector<uint8_t>(bytes,bytes+count) : std::vector<uint8_t>{};
    };
    auto knobRegion=[](const auto& pixels) {
        std::vector<uint16_t> crop;
        for(int y=28;y<61;++y) for(int x=0;x<57;++x) crop.push_back(pixels[y*240+x]);
        return crop;
    };
    auto noteEnergy=[&] {
        for(int b : {0x90,60,105}) fm_byte(m.core,b);
        uint64_t sum=0;
        for(int i=0;i<16000;++i) {
            const int16_t* pcm=nullptr;
            const int frames=fm_step(m.core,&pcm);
            assert(frames>=0);
            for(int sample=0;sample<2*frames;++sample) sum+=std::abs(int(pcm[sample]));
        }
        for(int b : {0x80,60,0}) fm_byte(m.core,b);
        step(25000);
        assert(sum>0);
        return sum;
    };
    step(100000);
    const auto initial=knobRegion(lcd("original"));
    turn(1,-12);
    step(25000);
    const auto edited=knobRegion(lcd("edited"));
    assert(edited!=initial);
    const auto editedEnergy=noteEnergy();
    tap(9); // System > Save
    if (!felucca) tap(9); // PRESETS -> USER on a fresh Clipper boot
    turn(1,1);
    const auto beforeSave=flash();
    lcd("choose");
    if (felucca) {
        turn(4,1);
        tap(1);
        lcd("confirm");
        tap(1);
    } else {
        turn(4,1);
        lcd("confirm");
        turn(4,1);
    }
    step(20000);
    lcd("saved");
    assert(flash()!=beforeSave);
    tap(8); // Home
    turn(1,10);
    step(25000);
    const auto altered=knobRegion(lcd("changed"));
    assert(altered!=edited);
    const auto changedEnergy=noteEnergy();
    tap(9);
    if (felucca) {
        turn(2,1);
        tap(1);
    } else {
        turn(2,1);
        turn(2,1);
    }
    step(20000);
    lcd("loaded");
    tap(8);
    const auto recalled=knobRegion(lcd("recalled"));
    assert(recalled==edited);
    const auto recalledEnergy=noteEnergy();
    std::cout << "Saved, changed, loaded and matched the edited cutoff on " << name << "; note energy " << editedEnergy << " / " << changedEnergy << " / " << recalledEnergy << '\n';
}
