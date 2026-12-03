#ifndef EFM_KNOB_MOTION_JSON_HPP
#define EFM_KNOB_MOTION_JSON_HPP

#include "knob_motion.hpp"
#include <jansson.h>
#include <optional>

namespace knob_motion {

inline json_t *serialize(const Timeline &timeline) {
  auto *points = json_array();
  for (const auto &point : timeline.points)
    json_array_append_new(points, json_pack("[i,i]", static_cast<int>(point.ms), point.position));
  return json_pack("{s:i,s:o}", "durationMs", static_cast<int>(timeline.durationMs), "points", points);
}

inline std::optional<Timeline> deserialize(json_t *value) {
  auto *duration = json_object_get(value, "durationMs");
  auto *points = json_object_get(value, "points");
  if (!json_is_integer(duration) || !json_is_array(points) || json_array_size(points) > maxPoints)
    return std::nullopt;
  const auto total = json_integer_value(duration);
  if (total < 1 || total > maxDurationMs)
    return std::nullopt;
  Timeline result;
  for (size_t i=0; i<json_array_size(points); ++i) {
    auto *row = json_array_get(points, i);
    auto *time = json_array_get(row, 0);
    auto *offset = json_array_get(row, 1);
    if (json_array_size(row) != 2 || !json_is_integer(time) || !json_is_integer(offset))
      return std::nullopt;
    const auto ms = json_integer_value(time);
    const auto position = json_integer_value(offset);
    if (ms < 0 || ms >= total || position < -maxOffset || position > maxOffset)
      return std::nullopt;
    result.points.push_back({static_cast<uint32_t>(ms), static_cast<int>(position)});
  }
  if (result.points.empty())
    return std::nullopt;
  result.durationMs = static_cast<uint32_t>(total);
  result.endpoint = result.points.back().position;
  if (!result.valid())
    return std::nullopt;
  return result;
}

} // namespace knob_motion

#endif
