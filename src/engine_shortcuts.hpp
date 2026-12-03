#pragma once

#include <array>
#include <cstdint>

namespace engine_shortcuts {

enum { Browser = 14, Info };
struct Action {
  int key;
  const char *label;
};
using Actions = std::array<Action, 3>;

struct Profile {
  uint32_t fingerprint;
  Actions actions;
};

static constexpr Profile profiles[] = {
#include "engine_shortcuts.inc"
};

inline const Actions *find(uint32_t fingerprint) {
  for (const auto &profile : profiles)
    if (profile.fingerprint == fingerprint) return &profile.actions;
  return nullptr;
}

static constexpr Actions fallback{{{4, "Envelope"}, {5, "LFO"}, {6, "Edit"}}};

} // namespace engine_shortcuts
