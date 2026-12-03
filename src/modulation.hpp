#pragma once

#include <array>
#include <cstdint>

namespace modulation {
constexpr int routeCount = 16;
constexpr int sourceCount = 8;
enum Target {
  Off, LevelA, PanA, LevelB, PanB, Crossfade, PitchA, PitchB,
  KnobA1, KnobA2, KnobA3, KnobA4, KnobA5,
  KnobB1, KnobB2, KnobB3, KnobB4, KnobB5, NoteA, NoteB, TargetCount
};
inline constexpr const char* targets[] = {
  "Off", "A level", "A pan", "B level", "B pan", "Crossfader", "A pitch", "B pitch",
  "A knob 1", "A knob 2", "A knob 3", "A knob 4", "A knob 5",
  "B knob 1", "B knob 2", "B knob 3", "B knob 4", "B knob 5", "A note", "B note"
};

struct Route {
  int source = 0;
  int target = Off;
  int depth = 100;
  int note = 60;
  int channel = -1; // Follow the destination slot's pitch/gate channel.
  uint32_t pack() const {
    if (source == 0 && target == Off && depth == 100 && note == 60 && channel == -1) return 0;
    return uint32_t(source | (target << 3) | ((depth + 100) << 8) |
                    (note << 16) | ((channel + 1) << 23));
  }
  static Route unpack(uint32_t word) {
    if (!word) return {};
    return {int(word & 7), int((word >> 3) & 31), int((word >> 8) & 255) - 100,
            int((word >> 16) & 127), int((word >> 23) & 31) - 1};
  }
};

using Notes = std::array<int, routeCount + 4>;
struct Values {
  std::array<float, TargetCount> sum{};
  std::array<Notes, 2> notes{};
  Values() { for (auto& slot : notes) slot.fill(-1); }
};
}
