#ifndef EFM_KNOB_MOTION_HPP
#define EFM_KNOB_MOTION_HPP

#include <algorithm>
#include <cstdint>
#include <cmath>
#include <vector>

namespace knob_motion {

constexpr uint32_t maxDurationMs = 60000;
constexpr unsigned maxPoints = 4096;
constexpr int maxOffset = 4096;

struct Point {
  uint32_t ms;
  int position;
};

struct Timeline {
  uint32_t durationMs = 0;
  int endpoint = 0;
  std::vector<Point> points;

  bool add(uint32_t elapsedMs, int delta) {
    if (!delta) return true;
    if (elapsedMs >= maxDurationMs || points.size() == maxPoints ||
        (!points.empty() && elapsedMs < points.back().ms))
      return false;
    const int next = endpoint + delta;
    if (next < -maxOffset || next > maxOffset)
      return false;
    endpoint = next;
    if (!points.empty() && points.back().ms == elapsedMs)
      points.back().position = endpoint;
    else
      points.push_back({elapsedMs, endpoint});
    return true;
  }

  bool finish(uint32_t elapsedMs) {
    if (points.empty()) return false;
    durationMs = std::clamp(elapsedMs, points.back().ms + 1, maxDurationMs);
    return true;
  }

  bool valid() const {
    if (points.empty() || points.size() > maxPoints || !durationMs || durationMs > maxDurationMs)
      return false;
    uint32_t last = 0;
    bool first = true;
    for (const auto &point : points) {
      if (point.ms >= durationMs || (!first && point.ms <= last) ||
          point.position < -maxOffset || point.position > maxOffset)
        return false;
      first = false;
      last = point.ms;
    }
    return endpoint == points.back().position;
  }

  int at(uint32_t phaseMs) const {
    const auto it = std::upper_bound(points.begin(), points.end(), phaseMs,
        [](uint32_t time, const Point &point) { return time < point.ms; });
    return it == points.begin() ? 0 : (it - 1)->position;
  }
};

struct Cursor {
  double phaseMs = 0;
  int position = 0;

  // The end of the first pass is the value the musician just played.
  // At the next time point, repeat from the captured starting offset.
  void begin(const Timeline &loop) {
    phaseMs = loop.durationMs;
    position = loop.endpoint;
  }

  template<class Send>
  bool advance(const Timeline &loop, double deltaMs, Send send) {
    double phase = phaseMs + deltaMs;
    if (phase >= loop.durationMs)
      phase = std::fmod(phase,loop.durationMs);
    const int desired = loop.at(static_cast<uint32_t>(phase));
    const int offset = desired - position;
    if (offset && !send(offset))
      return false;
    phaseMs = phase;
    position = desired;
    return true;
  }
};

} // namespace knob_motion

#endif
