#include "../src/module.cpp"
#undef NDEBUG
#include <cassert>
#include <iostream>

int main(int argc, char **argv) {
  assert(argc == 2);
  rack::Context context;
  rack::contextSet(&context);
  Plugin plugin;
  plugin.path = argv[1];
  pluginInstance = &plugin;

  auto engine = std::make_unique<FM1>();
  auto *b = engine->ensureSecondSlot();
  const auto firmware = FM1::readBytes(plugin.path + "/Firmwares/Felucca 1.8.3.fwsc");
  for (FM1 *slot : {engine.get(), b}) {
    slot->stop = true;
    slot->worker.join();
    slot->worker = std::thread([] {});
    assert(slot->load("Felucca 1.8.3.fwsc", firmware));
    const int16_t *pcm;
    for (int i=0; i<60000; ++i)
      assert(fm_step(slot->core,&pcm)>=0);
  }

  knob_motion::Timeline take;
  assert(take.add(100,5) && take.add(700,-2) && take.finish(900));
  auto install = [&](FM1 &slot,unsigned index) {
    auto token = slot.beginMotionTake(index);
    assert(token);
    slot.replaceMotionTake(index,token,take);
  };
  install(*engine,0);
  install(*engine,1);
  engine->advanceMotion(4410);
  assert(engine->playingMotion==3);
  assert(engine->motionTracks[0].cursor.position==5);
  assert(engine->motionTracks[1].cursor.position==5);
  engine->toggleMotion(0);
  const auto paused = engine->motionTracks[0].cursor.phaseMs;
  engine->enterSlot(1);
  install(*b,0);
  b->advanceMotion(4410);
  assert(b->motionTracks[0].cursor.position==5);
  engine->advanceMotion(4410);
  assert(engine->motionTracks[0].cursor.phaseMs==paused);
  engine->toggleMotion(0);
  engine->advanceMotion(4410);
  assert(engine->motionTracks[0].cursor.phaseMs>paused);
  engine->clearMotion(0);
  assert(engine->playingMotion==2 && engine->motionTracks[0].timeline.points.empty());
  const auto preserved = engine->motionTracks[0].cursor.position;
  engine->advanceMotion(4410);
  assert(engine->motionTracks[0].cursor.position==preserved);
  assert(b->playingMotion==1);

  auto *state=engine->dataToJson();
  auto *aTakes=json_object_get(state,"knobMotion");
  auto *bTakes=json_object_get(json_object_get(json_object_get(state,"slots"),"b"),"knobMotion");
  assert(knob_motion::deserialize(json_array_get(aTakes,1))->valid());
  assert(knob_motion::deserialize(json_array_get(bTakes,0))->valid());
  auto recovered=std::make_unique<FM1>();
  recovered->dataFromJson(state);
  json_decref(state);
  assert(recovered->motionTracks[1].timeline.valid());
  assert(recovered->secondSlot.load()->motionTracks[0].timeline.valid());
  recovered->toggleMotion(1);
  assert(recovered->playingMotion==0); // Inactive until the native target can be identified.

  const auto beforeNavigation = b->motionTracks[0].cursor.position;
  b->applyEvent({2,13,1});
  b->advanceMotion(4410);
  assert(b->playingMotion==0 && b->motionTracks[0].cursor.position==beforeNavigation);
  assert(engine->playingMotion==2);
  std::cout << "PASS slot isolation, elapsed control trace, concurrent encoders, pause, clear, navigation, serialized inactive recall and teardown\n";
}
