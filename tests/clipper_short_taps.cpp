#include "../src/module.cpp"
#include <cassert>
#include <iostream>
int main(int argc, char** argv) {
    assert(argc == 2 || argc == 4);
    rack::Context context;
    rack::contextSet(&context);
    Plugin plugin;
    plugin.path = argv[1];
    pluginInstance = &plugin;
    FM1 module;
    module.stop = true;
    module.worker.join();
    module.worker = std::thread([]{});
    assert(module.load("Clipper 1.3.1", FM1::readBytes(argc == 4 ? argv[2] : plugin.path + "/Firmwares/Clipper 1.3.1.fwsc"), argc == 4 ? FM1::readBytes(argv[3]) : std::vector<uint8_t>{}));
    Screen screen;
    screen.m = &module;
    screen.box.size = {287,121};
    screen.step();
    auto run = [&](int slices) {
        while (slices--) {
            const int16_t* audio;
            module.advancePreset();
            assert(fm_step(module.core, &audio) >= 0);
            module.advanceShortcuts();
            module.advanceEffects();
        }
    };
    auto lcd = [&] {
        std::array<uint16_t,57600> frame{};
        fm_lcd(module.core, frame.data());
        return frame;
    };
    const Vec effects{screen.width()-20,5};
    run(68000);
    auto before = lcd();
    screen.clickList(effects);
    run(9000);
    std::cout << "First Effects view token " << fm_felucca_fx_view(module.core) << std::endl;
    assert(before != lcd());
    before = lcd();
    screen.clickList(effects);
    run(9000);
    assert(before != lcd());
    screen.clickList({5,38});
    assert(screen.presetsOpen);
    assert(std::string(screen.native->groups[0].items[2].name) == "STRINGS");
    screen.clickList({screen.split()+5, 25 + 2 * screen.rowH + 2});
    run(9000);
    assert(module.selectedNative == 2 && module.requestedSlot == -1);
    for (auto button : {2,3,4}) {
        before = lcd();
        module.applyShortcut(button, true);
        run(128);
        module.applyShortcut(button, false);
        run(7500);
        std::cout << "Button " << button << " LCD changed " << (before != lcd()) << std::endl;
        assert(before != lcd());
    }
    for (auto button : {2,3,4}) {
        before = lcd();
        module.applyEvent({3, button, 1});
        module.applyEvent({3, button, 0});
        run(7500);
        std::cout << "Coalesced B/C/D " << button << " LCD changed " << (before != lcd()) << std::endl;
        assert(before != lcd());
    }
    before = lcd();
    fm_key(module.core,8,true);
    run(128);
    fm_key(module.core,8,false);
    run(7500);
    assert(before != lcd());
    std::cout << "PASS Clipper Effects sends, next Filter page, Strings browser recall and normal and coalesced B/C/D/Home after recall\n";
}
