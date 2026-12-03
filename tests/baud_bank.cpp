#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 3);
  rack::Context context;
  rack::contextSet(&context);
  FM1 m;
  m.stop = true;
  m.worker.join();
  m.worker = std::thread([] {});
  const auto package = FM1::readBytes(argv[1]);
  const auto bank = FM1::readBytes(argv[2]);
  assert(bank.size() == 128 * 231);
  assert(m.load("Baud Girl FM-1+VA 102", package));
  m.channel = 3;
  m.bankKey = "User's engine";
  m.bank[m.bankKey].bytes = package;
  const int16_t *samples;
  for (int i = 0; i < 68000; ++i) assert(fm_step(m.core, &samples) >= 0);

  auto damaged = bank;
  damaged[151] ^= 1;
  auto original = m.core;
  auto generation = m.generation.load();
  assert(m.importBaudBank(damaged) == -1 && m.core == original && m.generation == generation);
  assert(m.importBaudBank(bank) == 128);
  assert(m.core != original && m.generation == generation + 1);
  assert(m.channel == 3 && m.bankKey == "User's engine");
  generation = m.generation.load();
  assert(m.importBaudBank(bank) == 0 && m.generation == generation);

  auto *payload = m.dataToJson();
  FM1 restored;
  restored.stop = true;
  restored.worker.join();
  restored.worker = std::thread([] {});
  restored.dataFromJson(payload);
  json_decref(payload);
  assert(restored.package == package && restored.bankKey == m.bankKey && restored.channel == 3);

  Screen browser;
  browser.m = &restored;
  browser.box.size = {287, 121};
  browser.step();
  assert(browser.native == m.nativeCatalog && browser.native->groups.size() == 4);
  for (int group = 0; group < 4; ++group) {
    assert(browser.native->groups[group].items.size() == 32);
    for (int row = 0; row < 32; ++row) {
      const auto &item = browser.native->groups[group].items[row];
      const int slot = group * 32 + row;
      auto expected = std::string(reinterpret_cast<const char *>(bank.data() + slot * 231 + 151), 10);
      expected.erase(expected.find_last_not_of(' ') + 1);
      assert(item.id == slot && browser.nativeLabel(item) == expected);
    }
  }
  // Select every row through the same list coordinates as a normal click.
  for (auto size : {Vec{287, 121}, Vec{310, 132}}) {
    browser.box.size = size;
    browser.presetsOpen = false;
    browser.clickList({8, 37});
    assert(browser.presetsOpen);
    for (int group = 0; group < 4; ++group) {
      browser.clickList({8, float(26 + 11 * group)});
      assert(browser.category == group && browser.presetOffset == 0);
      for (int row = 0; row < 32; ++row) {
        if (row && row % browser.rows() == 0)
          browser.clickList({browser.width() - 5, 20});
        browser.clickList({browser.split() + 10, float(26 + 11 * (row % browser.rows()))});
        assert(restored.experimentalSelection.type == experimental_browser::Program);
        assert(restored.experimentalSelection.id == 32 * group + row);
        restored.experimentalSelection = {};
      }
    }
  }
  std::cout << "PASS factory import on a booted Baud Girl, invalid/repeated import, Rack patch reload, "
               "128 names-only labels, 256 row selections across two layouts, and preserved engine bank and channel\n";
}
