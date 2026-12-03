#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 3);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path = argv[1];
  pluginInstance = &plugin;
  FM1 module;
  module.stop = true;
  module.worker.join();
  module.worker = std::thread([] {});
  module.importBank(plugin.path + "/Firmwares");
  module.importBank(argv[2]);
  assert(module.bank.size() == 57);

  // A distinct bank key can coexist with a firmware's original name.
  const std::string alternate = "Clipper 1.3.1 (2)";
  module.bank[alternate] = module.bank.at("Clipper 1.3.1");
  assert(module.switchEngine(alternate));
  Screen screen;
  screen.m = &module;
  screen.box.size = {287, 121};
  screen.toggle();
  assert(module.picking);
  assert(screen.engines[screen.cursor] == alternate);
  assert(screen.cursor >= screen.offset && screen.cursor < screen.offset + screen.rows());
  const auto sorted = screen.engines;
  assert(std::is_sorted(sorted.begin(), sorted.end(), [](const std::string &a, const std::string &b) {
    return string::lowercase(a) < string::lowercase(b);
  }));
  int choppah = -1;
  int imported = -1;
  for (int i = 0; i < int(sorted.size()); ++i) {
    if (string::lowercase(sorted[i]) == "choppah-1.6") choppah = i;
    if (sorted[i] == "GHOULBOX 2.4") imported = i;
  }
  assert(choppah >= 0 && imported >= 0 && choppah < imported);

  module.browseDelta = choppah - screen.cursor;
  screen.step();
  assert(screen.cursor == choppah);
  module.confirm = true;
  screen.step();
  assert(!module.picking && module.bankKey == sorted[choppah]);
  assert(module.package == module.bank.at(module.bankKey).bytes);

  screen.toggle();
  assert(screen.engines == sorted && screen.cursor == choppah);
  module.browseDelta = imported - screen.cursor;
  screen.step();
  const auto row = screen.cursor - screen.offset;
  assert(row >= 0 && row < screen.rows());
  screen.clickList({10.f, 26.f + row * screen.rowH});
  assert(!module.picking && module.bankKey == "GHOULBOX 2.4");
  assert(module.package == module.bank.at("GHOULBOX 2.4").bytes);
  std::cout << "PASS case-insensitive picker across 50 bundled and seven imported engines, "
               "active bank key, knob confirmation and imported row click\n";
}
