#pragma once
#include <array>
#include <cstdint>
#include <cstddef>

namespace experimental_browser {
enum Fingerprint : uint32_t {
  Frodhes = 3333792226u,
  Niagara = 1159497871u,
  Monodrone = 1884048116u,
  April = 3541022952u, Baud = 1289246039u, Choral = 1200866802u,
  Ghoul = 2890899263u, Jangada = 2483102952u, Sloop = 3693755363u,
  Zp12 = 1596357153u,
};
enum Action { Sound = 4, Project, Kit, Loop, Pad, Program, Sample, SceneRecall };
constexpr uint8_t ValueZero = 64; // Editor protocol adds 8192 before splitting a signed value.
constexpr uint8_t SloopKit = 62;
constexpr uint8_t SloopDrumChannel = 24;
constexpr uint8_t AprilSample = 85;
struct Command {
  uint8_t opcode;
  std::array<uint8_t, 4> data;
  std::size_t size;
};
inline Command command(uint32_t engine, int action, int id) {
  const auto index = uint8_t(id & 127);
  switch (action) {
  case Sound:
    if (engine == Choral)
      return {76, {0, uint8_t(id >> 7), index}, 3};
    return {8, {uint8_t(id >> 7), index}, 2};
  case Project:
    return {9, {0, index}, 2};
  case Kit:
    return {31, {3, SloopKit, index, ValueZero}, 4};
  case Sample:
    return {3, {0, AprilSample, index, ValueZero}, 4};
  default:
    return {};
  }
}
inline bool samplePresent(const uint8_t *reply, std::size_t size, int slot) {
  if (size < 2 || slot < 0 || slot >= reply[0]) return false;
  std::size_t pos = 2;
  for (int i = 0; i <= slot && pos < size; ++i) {
    const bool used = reply[pos++] != 0;
    if (i == slot) return used;
    while (pos < size && reply[pos]) ++pos;
    pos += 2; // Name terminator and length in KiB.
  }
  return false;
}
}
