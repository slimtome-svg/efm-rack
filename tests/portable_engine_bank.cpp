#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>

int main() {
  rack::Context context;
  rack::contextSet(&context);
  context.engine = new engine::Engine;
  Plugin plugin;
  pluginInstance = &plugin;
  FM1 a;
  auto& b = *a.ensureSecondSlot();
  a.bank["shared"].bytes = {1, 2, 3};
  b.bank["shared"].bytes = a.bank["shared"].bytes;
  b.bank["shared"].midiChannel = 5;
  b.bank["shared"].flash = {12, 34};
  a.bank["collision"].bytes = {10};
  b.bank["collision"].bytes = {20};
  b.bank["only B"].bytes = {30};
  a.bank["factory"].bytes = {4, 5};
  a.bank["factory"].factoryBrowserEntry = true;
  b.bank["factory"] = a.bank["factory"];
  b.bank["factory"].midiChannel = 9;
  auto* state = a.dataToJson();
  assert(!json_object_get(json_object_get(state, "engineBank"), "factory"));
  auto* second = json_object_get(json_object_get(state, "slots"), "b");
  auto* entries = json_object_get(second, "engineBank");
  auto* shared = json_object_get(entries, "shared");
  assert(json_is_true(json_object_get(shared, "sameFirmwareAsA")));
  assert(!json_object_get(shared, "bytes"));
  for (const char* key : {"collision", "only B"})
    assert(json_is_string(json_object_get(json_object_get(entries, key), "bytes")));
  FM1 restored;
  restored.dataFromJson(state);
  auto& other = *restored.secondSlot.load();
  for (const auto& item : b.bank)
    assert(other.bank.at(item.first).bytes == item.second.bytes);
  assert(other.bank.at("shared").midiChannel == 5);
  assert(other.bank.at("shared").flash == b.bank.at("shared").flash);
  json_decref(state);
}
