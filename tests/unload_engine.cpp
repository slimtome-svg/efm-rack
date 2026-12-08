#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>

// Exercise Rack's undo history and patch serialization in both slot directions.
int main(int argc, char** argv) {
  assert(argc == 2);
  rack::Context context;
  rack::contextSet(&context);
  context.engine = new engine::Engine;
  context.history = new history::State;
  Plugin plugin;
  plugin.path = argv[1];
  pluginInstance = &plugin;
  auto* host = new FM1;
  context.engine->addModule(host);
  auto* other = host->ensureSecondSlot();
  std::array<FM1*,2> slots{host, other};
  auto bytes = FM1::readBytes(plugin.path + "/Firmwares/Felucca 1.8.3.fwsc");
  for (auto* e : slots) assert(e->load("Felucca", bytes));
  for (int i = 0; i < 2; ++i) {
    auto& e = *slots[i];
    auto& peer = *slots[1-i];
    auto generation = peer.generation.load();
    e.motionTracks[0].timeline.points = {{0, 0}, {50, 1}};
    assert(e.motionTracks[0].timeline.finish(100));
    auto* action = new UnloadEngineAction(*host, i, e);
    assert(action->state);
    action->redo();
    context.history->push(action);
    assert(!e.firmwareLoaded && !e.core && !e.rfmWobble);
    assert(peer.firmwareLoaded && peer.generation == generation);
    auto* saved = host->dataToJson();
    context.history->undo();
    assert(e.firmwareLoaded && e.package == bytes && e.motionTracks[0].timeline.points.size() == 2);
    context.history->redo();
    assert(!e.firmwareLoaded && peer.generation == generation);
    FM1 reopened;
    reopened.dataFromJson(saved);
    assert(reopened.firmwareLoaded.load() == bool(i));
    assert(reopened.secondSlot.load()->firmwareLoaded.load() == !bool(i));
    context.history->undo();
    json_decref(saved);
  }
}
