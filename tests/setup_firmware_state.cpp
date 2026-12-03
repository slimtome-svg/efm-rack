#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

struct SetupMidiDriver : midi::Driver {
    midi::InputDevice device;
    std::vector<int> getInputDeviceIds() override { return {0}; }
    int getDefaultInputDeviceId() override { return 0; }
    std::string getInputDeviceName(int) override { return "Clipper"; }
    midi::InputDevice* subscribeInput(int, midi::Input* input) override {
        device.subscribe(input);
        return &device;
    }
    void unsubscribeInput(int, midi::Input* input) override { device.unsubscribe(input); }
};

void detachWorker(FM1& engine) {
    engine.stop=true;
    engine.worker.join();
    engine.worker=std::thread([]{});
}

void step(FM1& engine,int n) {
    while(n--) {
        const int16_t* pcm=nullptr;
        engine.advancePreset();
        assert(fm_step(engine.core,&pcm)>=0);
    }
}

std::vector<uint8_t> flash(FM1& engine) {
    const uint8_t* bytes=nullptr;
    const size_t count=fm_snapshot(engine.core,&bytes);
    return count ? std::vector<uint8_t>(bytes,bytes+count) : std::vector<uint8_t>{};
}

void writePatch(FM1& engine,int slot,const std::string& name,int multiple) {
    fm_usb(engine.core);
    step(engine,24000);
    assert(fm_usb_ready(engine.core));
    auto cc=[&](int id,int value) {
        for(int byte : {0xbf,id,value}) fm_usb_byte(engine.core,byte);
        step(engine,48);
    };
    int checksum=0;
    cc(0x5b,slot);
    for(unsigned char ch : name) { cc(0x59,ch); checksum+=ch; }
    auto reg=[&](int value) {
        cc(0x52,value&127);
        cc(0x53,value>>7);
        checksum+=value;
    };
    reg(7); reg(192);
    for(int op=0;op<4;++op) {
        reg(op==3 ? multiple : 1);
        reg(op==3 ? 4 : 127);
        for(int value : {31,8,3,31,0}) reg(value);
    }
    cc(0x54,checksum&127);
    cc(0x55,(checksum>>7)&127);
    step(engine,3500);
    cc(0x4e,0);
    step(engine,90000);
}

void recall(FM1& engine,int id,const std::string& text) {
    Screen screen;
    screen.m=&engine;
    screen.box.size={287,121};
    screen.step();
    const auto& item=engine.nativeCatalog->groups.front().items.at(id);
    assert(screen.nativeLabel(item).find(text)!=std::string::npos);
    screen.chooseNative(item);
    step(engine,16000);
    assert(engine.selectedNative==id);
}

int main(int argc,char** argv) {
    assert(argc==3);
    rack::Context context;
    rack::contextSet(&context);
    Plugin plugin;
    plugin.path=argv[1];
    pluginInstance=&plugin;
    midi::addDriver(4301,new SetupMidiDriver);
    const auto package=FM1::readBytes(plugin.path+"/Firmwares/opn1-2.0.1.fwsc");
    const auto file=std::string(argv[2])+"/state.efmsetup";
    std::array<std::vector<uint8_t>,2> expected;
    {
        FM1 a;
        auto& b=*a.ensureSecondSlot();
        int i=0;
        for(auto* engine : {&a,&b}) {
            detachWorker(*engine);
            assert(engine->load("opn1-2.0.1",package));
            step(*engine,92000);
            writePatch(*engine,i*3,i?"SAVED B":"SAVED A",i+1);
            recall(*engine,i*3,i?"SAVED B":"SAVED A");
            expected[i]=flash(*engine);
            assert(!expected[i].empty());
            engine->midiInput.setDriverId(4301);
            engine->midiInput.setDeviceId(0);
            engine->midiInput.setChannel(2+i);
            ++i;
        }
        a.openSlotChooser();
        assert(a.saveSetup(file));
        assert(a.load("opn1-2.0.1",package) && b.load("opn1-2.0.1",package));
        step(a,92000); step(b,92000);
        writePatch(a,0,"CHANGED A",4);
        writePatch(b,3,"CHANGED B",7);
        recall(a,0,"CHANGED A"); recall(b,3,"CHANGED B");
        assert(flash(a)!=expected[0] && flash(b)!=expected[1]);
        assert(a.loadSetup(file) && a.slotChooser);
        assert(flash(a)==expected[0] && flash(b)==expected[1]);
        std::cout<<"Both changed OPN1 operator parameters reverted with exact saved flash bytes\n";
    }
    {
        FM1 a;
        auto& b=*a.ensureSecondSlot();
        detachWorker(a); detachWorker(b);
        assert(a.loadSetup(file));
        assert(flash(a)==expected[0] && flash(b)==expected[1]);
        step(a,100000); step(b,100000);
        assert(a.selectedNative==0 && b.selectedNative==3);
        assert(a.midiInput.getChannel()==2 && b.midiInput.getChannel()==3);
        assert(a.midiInput.getDeviceId()==0 && b.midiInput.getDeviceId()==0);
        std::cout<<"Fresh module restored both saved patches and MIDI assignments\n";
    }
    {
        FM1 a;
        detachWorker(a);
        assert(a.load("Felucca 1.8.3",FM1::readBytes(plugin.path+"/Firmwares/Felucca 1.8.3.fwsc")));
        step(a,90000);
        const auto before=flash(a);
        std::array<uint16_t,57600> lcdBefore{},lcdAfter{};
        fm_lcd(a.core,lcdBefore.data());
        fm_enc(a.core,2,22);
        step(a,15000);
        fm_lcd(a.core,lcdAfter.data());
        assert(lcdBefore!=lcdAfter && flash(a)==before);
        std::cout<<"Felucca unsaved Home edit changed the LCD with no persisted flash delta\n";
    }
}
