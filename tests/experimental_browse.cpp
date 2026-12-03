#include "../src/module.cpp"
#include <cassert>
#include <cstring>
#include <iostream>

using namespace experimental_browser;

static int step(FirmwareMachine *core, const int16_t **audio) {
  int size = fm_step(core, audio);
  assert(size >= 0);
  return size;
}

static void request(FirmwareMachine *core, uint8_t opcode,
                    const std::array<uint8_t, 2> &args, const std::array<uint8_t, 3> &expected) {
  fm_editor_send(core, opcode, args.data(), args.size());
  for (int i = 0; i < 30000; ++i) {
    const int16_t *audio;
    step(core, &audio);
    std::array<uint8_t, 8> data{};
    auto count = fm_editor_reply(core, opcode, data.data(), data.size());
    if (count) {
      assert(count >= expected.size());
      assert(std::equal(expected.begin(), expected.end(), data.begin()));
      return;
    }
  }
  assert(false && "Editor response timed out");
}

int main(int argc, char **argv) {
  assert(argc == 2);
  rack::Context context;
  rack::contextSet(&context);
  unsigned engines = 0, totalRows = 0;
  for (const auto &profile : native_browser::profiles) {
    const auto *info = findEngineInfo("renamed-file", profile.fingerprint);
    if (!info) continue;
    ++engines;
    auto bytes = FM1::readBytes(std::string(argv[1]) + "/" + profile.name + ".fwsc");
    assert(native_browser::identify(bytes) == &profile);
    auto altered = bytes;
    altered.back() ^= 1;
    assert(native_browser::identify(altered) == nullptr);

    FM1 module;
    module.stop = true;
    module.worker.join();
    module.worker = std::thread([] {});
    assert(module.load("renamed-file.fwsc", bytes));
    assert(module.nativeCatalog == &profile);
    auto *reference = fm_open(bytes.data(), bytes.size(), nullptr, 0, 240);
    assert(reference);

    Screen screen;
    screen.m = &module;
    screen.box.size = {287, 121};
    screen.step();
    screen.clickList({5, 25 + 4 * screen.rowH + 2.f});
    assert(screen.infoOpen);
    screen.clickList({280, 7});
    assert(!screen.infoOpen);
    assert(info && std::strlen(info->controls) > 100 && std::strlen(info->summary) > 70);
    assert(std::string(info->url).find("https://") == 0);
    assert(std::string(info->developer).find("https://") == 0);
    screen.clickList({5, 25 + screen.rowH + 2.f});
    assert(screen.presetsOpen && screen.native == &profile);

    auto sendBoth = [&](std::initializer_list<int> bytes) {
      for (int byte : bytes) {
        fm_byte(module.core, byte);
        fm_byte(reference, byte);
      }
    };
    auto compare = [&](int slices) {
      int audible = 0;
      for (int i = 0; i < slices; ++i) {
        const int16_t *a, *b;
        const int count = step(module.core, &a);
        module.advanceExperimental();
        assert(count == step(reference, &b));
        assert(!count || std::memcmp(a, b, count * 4) == 0);
        if (count && std::any_of(a, a + 2 * count, [](int16_t s) {return s != 0;}))
          audible += count;
      }
      return audible;
    };
    compare(68000);
    if (profile.fingerprint == Zp12) sendBoth({0x99, 36, 110, 0xfa});
    else sendBoth({0x90, 60, 110});
    int audible = 0;
    for (size_t g = 0; g < profile.groups.size(); ++g) {
      screen.groupOffset = int(g);
      screen.clickList({5, 27});
      assert(screen.category == int(g) && screen.presetOffset == 0);
      assert(!module.experimentalSelection.type && !module.usbAttached);
      if (profile.fingerprint == Baud) {
        static const char *const starter[] = {
          "EMU E.PNO", "EMU BASS", "EMU BELL", "EMU BRASS",
          "EMU PAD", "EMU CLAV", "EMU MARIMB", "EMU ORGAN",
        };
        const auto &group = profile.groups[g];
        assert(std::string(group.name) == std::string("Bank ") + char('A' + g));
        assert(group.items.size() == 32);
        for (size_t row = 0; row < group.items.size(); ++row) {
          const auto &item = group.items[row];
          const size_t slot = g * 32 + row;
          assert(item.id == int(slot) && item.action == Program);
          const auto *expected = slot < 8 ? starter[slot] : "INIT VOICE";
          assert(screen.nativeLabel(item) == expected);
        }
        assert(!module.experimentalSelection.type && !module.usbAttached);
      }
      if (profile.fingerprint == April) {
        for (const auto &item : profile.groups[g].items)
          if (item.action == Sample)
            assert(screen.nativeLabel(item) ==
              (item.id == 0 ? "FLUTE" : std::string(item.name) + " (empty)"));
        assert(!module.experimentalSelection.type && !module.usbAttached);
      }
      // Browsing while the reference and module sound the same note or pattern
      // must leave both audio streams and native displays byte-identical.
      sendBoth({0xf8});
      audible += compare(1200);
    }
    std::array<uint16_t, 57600> a{}, b{};
    fm_lcd(module.core, a.data());
    fm_lcd(reference, b.data());
    assert(a == b && audible > 0);
    fm_free(reference);
    if (profile.fingerprint == Zp12) {
      for (int byte : {0xfc, 0x89, 36, 0}) fm_byte(module.core, byte);
    } else {
      for (int byte : {0x80, 60, 0}) fm_byte(module.core, byte);
    }

    unsigned checked = 0, empty = 0;
    const int16_t *audio;
    for (size_t g = 0; g < profile.groups.size(); ++g) {
      screen.groupOffset = int(g);
      screen.clickList({5, 27});
      const auto &items = profile.groups[g].items;
      for (size_t i = 0; i < items.size(); ++i) {
        screen.presetOffset = int(i);
        const auto &item = items[i];
        screen.clickList({100, 27});
        assert(module.experimentalSelection.type == item.action);
        assert(module.experimentalSelection.id == item.id);
        int nonzero = 0;
        for (int n = 0; module.experimentalSelection.type || (item.action == Pad && n < 2500); ++n) {
          const int samples = step(module.core, &audio);
          if (item.action == Pad && samples &&
              std::any_of(audio, audio + 2 * samples, [](int16_t s) {return s != 0;}))
            nonzero += samples;
          module.advanceExperimental();
        }
        const std::string msg = module.experimentalMessage;
        const bool emptyProject = item.action == Project;
        const bool emptySample = item.action == Sample && item.id != 0;
        if (emptyProject || emptySample) {
          assert(msg == (emptyProject ? "Empty project" : "Empty sample"));
          ++empty;
        } else {
          if (!msg.empty()) std::cerr << profile.name << " " << item.name << " " << msg << '\n';
          assert(msg.empty());
          assert(module.selectedNative == item.id && module.selectedExperimentalAction == item.action);
          assert(item.action != Pad || nonzero > 0);
        }
        ++checked;
      }
    }
    if (profile.fingerprint == April || profile.fingerprint == Sloop) {
      // Populate one real project via the native editor, then recall it via the browser.
      request(module.core, 9, {1, 0}, {1, 0, 1});
      auto group = std::find_if(profile.groups.begin(), profile.groups.end(),
                                [](const native_browser::Group &g) {return g.items.front().action == Project;});
      screen.groupOffset = int(group - profile.groups.begin());
      screen.clickList({5, 27});
      screen.clickList({100, 27});
      while (module.experimentalSelection.type) {
        step(module.core, &audio);
        module.advanceExperimental();
      }
      assert(!*module.experimentalMessage && module.selectedExperimentalAction == Project);
    }
    FM1 restored;
    restored.stop = true;
    restored.worker.join();
    restored.worker = std::thread([] {});
    auto *saved = module.dataToJson();
    restored.dataFromJson(saved);
    json_decref(saved);
    assert(restored.package == bytes && restored.nativeCatalog == &profile);
    totalRows += checked;
    std::cout << "PASS " << profile.name << " groups=" << profile.groups.size()
              << " rows=" << checked << " empty=" << empty
              << " identical-audio-frames=" << audible << std::endl;
  }
  assert(engines == 7);
  std::cout << "PASS " << engines << " imported engines, " << totalRows << " rows\n";
}
