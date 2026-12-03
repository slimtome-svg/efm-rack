#pragma once

#include <cstdint>

namespace native_effects {

enum Mode { Unavailable, Page, Sends, Hold, ChoralEditor };
struct Access {
  Mode mode;
  int key;
};

inline Access access(uint32_t fingerprint) {
  switch (fingerprint) {
  case 0: // Unrecognized import.
  case 1573687350u: // Chipbox has punch-in effects on its native keybed.
    return {Unavailable, -1};
  case 1289246039u: // Baud Girl's Effects list.
    return {Page, 2};
  case 1200866802u: // ChoralRoot's PLAY key is FX only inside the editor.
    return {ChoralEditor, 12};
  case 1452045643u: // FMLarynx's momentary effects layer.
  case 1534382318u: // MAKU's momentary SINK effect and its timing controls.
    return {Hold, 2};
  case 2962478199u: // Bubba Machine exposes delay and reverb sends on HOME.
    return {Sends, 8};
  case 475496251u: // FM1 AMY displays Echo but implements EQ.
    return {Page, 8};
  default:
    return {Page, 2};
  }
}

} // namespace native_effects
