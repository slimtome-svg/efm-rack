#pragma once
#include <vector>
#include <cstdint>
#include <algorithm>
#include "experimental_browser.hpp"

namespace native_browser {
struct Item { const char *name; int id, action; };
struct Group { const char *name; std::vector<Item> items; };
struct Profile {
  uint32_t fingerprint; size_t bytes; const char *name;
  std::vector<Group> groups;
  int rect[4]; const char *art; int tileWidth, tileHeight; bool wraps; int menuMode, confirmKey;
  std::vector<uint32_t> stamps;
};
static const std::vector<Profile> profiles = {
#include "experimental_data.inc"
#include "native_data.inc"
};
inline const Profile *identify(const std::vector<uint8_t> &bytes) {
  uint32_t h = 2166136261u;
  for (auto v : bytes) h = (h ^ v) * 16777619u;
  for (const auto &p : profiles)
    if (bytes.size() == p.bytes && h == p.fingerprint) return &p;
  return nullptr;
}
inline int slot(const Profile &p, const uint16_t *lcd) {
  if (p.stamps.empty()) return -1;
  uint32_t h = 2166136261u;
  int offset=0;
  if (p.menuMode==2) {
    bool found=false;
    for (int row=0;row<8;++row) if(lcd[(p.rect[1]+20*row+9)*240+5]==8485) {
      offset=20*row; found=true; break;
    }
    if (!found) return -1;
  }
  if (p.menuMode==3) {
    bool found=false;
    for (int row=0;row<6;++row) if(lcd[(63+24*row)*240+165]==64998) {
      offset=24*row; found=true; break;
    }
    if (!found) return -1;
  }
  for (int y=p.rect[1]+offset; y<p.rect[3]+offset; ++y)
    for (int x=p.rect[0]; x<p.rect[2]; ++x)
      h=(h ^ lcd[y*240+x])*16777619u;
  auto i=std::find(p.stamps.begin(),p.stamps.end(),h);
  return i==p.stamps.end() ? -1 : int(i-p.stamps.begin());
}
inline int direction(const Profile &p,int here,int target) {
  int delta=target-here, count=int(p.stamps.size());
  if (p.wraps && std::abs(delta)>count/2) delta += delta>0 ? -count : count;
  return (delta>0)-(delta<0);
}
}
