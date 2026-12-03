#include "../src/knob_motion.hpp"
#include <cassert>

int main() {
  knob_motion::Timeline take;
  assert(take.add(25, 4));
  assert(take.add(75, 5));
  assert(take.add(75, -2));
  assert(take.add(410, -4));
  assert(take.finish(600));
  assert(take.valid());
  assert(take.points.size() == 3);
  assert(take.at(24) == 0 && take.at(25) == 4);
  assert(take.at(74) == 4 && take.at(75) == 7);
  assert(take.at(409) == 7 && take.at(410) == 3);

  knob_motion::Cursor cursor;
  cursor.begin(take);
  int output = take.endpoint;
  auto send = [&](int amount) { output += amount; return true; };
  for (int cycle = 0; cycle < 100; ++cycle) {
    for (int ms = 0; ms < 600; ++ms) {
      assert(cursor.advance(take, 1, send));
      assert(output == take.at(static_cast<uint32_t>(cursor.phaseMs)));
    }
  }
  const double pausedAt = cursor.phaseMs;
  const int pausedValue = cursor.position;
  assert(cursor.phaseMs == pausedAt && output == pausedValue);
  cursor.phaseMs = 24;
  cursor.position = 0;
  assert(!cursor.advance(take, 1, [](int) { return false; }));
  assert(cursor.phaseMs == 24 && cursor.position == 0);

  knob_motion::Timeline empty;
  assert(!empty.finish(100));
  assert(!empty.add(knob_motion::maxDurationMs, 1));
  assert(!empty.add(0, knob_motion::maxOffset + 1));
  auto malformed = take;
  malformed.points[1].ms = malformed.points[0].ms;
  assert(!malformed.valid());
}
