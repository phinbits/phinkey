#pragma once

#include <bitset>
#include <cstdint>

namespace vkey {

// Remembers which presses the app never saw, so it doesn't get a release out of nowhere.
class KeyLedger {
 public:
  void delivered(uint16_t vk) {
    delivered_.set(vk & 0xFF);
    hidden_.reset(vk & 0xFF);
  }

  void swallowed(uint16_t vk) {
    if (!delivered_[vk & 0xFF]) hidden_.set(vk & 0xFF);
  }

  // True when the release must be swallowed too.
  bool released(uint16_t vk) {
    const bool hide = hidden_[vk & 0xFF];
    delivered_.reset(vk & 0xFF);
    hidden_.reset(vk & 0xFF);
    return hide;
  }

 private:
  std::bitset<256> delivered_;
  std::bitset<256> hidden_;
};

}  // namespace vkey
