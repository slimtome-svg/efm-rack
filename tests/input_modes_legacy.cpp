#include "../src/module.cpp"
#include <cassert>
#include <iostream>

int main(int argc,char** argv) {
  assert(argc==3);
  rack::Context ctx;
  rack::contextSet(&ctx);
  Plugin plugin;
  plugin.path=argv[1];
  pluginInstance=&plugin;
  auto* patch=json_load_file(argv[2],0,nullptr);
  assert(patch);
  auto* modules=json_object_get(patch,"modules");
  json_t* row=nullptr;
  size_t index;
  json_t* m;
  json_array_foreach(modules,index,m) {
    const auto* name=json_string_value(json_object_get(m,"plugin"));
    if(name && std::string(name)=="FM1Rack") { row=m; break; }
  }
  assert(row);
  auto* state=json_object_get(row,"data");
  assert(!json_object_get(state,"modulationInputModes"));
  auto* originalSlots=json_object_get(state,"slots");
  FM1 host;
  host.dataFromJson(state);
  assert(host.inputGateModes==0xf0);
  assert(host.monoOutputPairs==0);
  for (const auto& route : host.monoRoutes) assert(route==-1);
  assert(host.secondSlot.load() && host.firmwareLoaded && host.secondSlot.load()->firmwareLoaded);
  auto* saved=host.dataToJson();
  for(auto key:{"routes"}) {
    assert(json_equal(json_object_get(state,key),json_object_get(saved,key)));
    assert(json_equal(json_object_get(json_object_get(originalSlots,"b"),key),
                      json_object_get(json_object_get(json_object_get(saved,"slots"),"b"),key)));
  }
  auto* savedB=json_object_get(json_object_get(saved,"slots"),"b");
  auto* originalB=json_object_get(originalSlots,"b");
  for (auto pair : {std::pair{state,saved}, std::pair{originalB,savedB}})
    assert(json_equal(json_object_get(json_object_get(pair.first,"midiIn"),"channel"),
                      json_object_get(json_object_get(pair.second,"midiIn"),"channel")));
  assert(!json_object_get(saved,"modulationInputModes"));
  json_decref(saved);
  json_decref(patch);
  std::cout<<"PASS actual saved dual-engine patch loads the default input roles and original output routes/MIDI channels\n";
}
