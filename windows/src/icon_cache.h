#pragma once

#include "icon_renderer.h"

#include <array>

namespace vkey {

// The tray icons, drawn when first needed and kept, so that switching the language never draws.
class IconCache {
 public:
  explicit IconCache(const Core &core) : core_(core) { follow_taskbar(); }

  // Reads the taskbar's size and theme again. Forgets the icons.
  void follow_taskbar();

  // The chosen icon, or a plain letter when it can't be drawn; problem() then says why.
  HICON get(bool vietnamese, Badge badge);
  const std::wstring &problem() const { return problem_; }

 private:
  const Core &core_;
  int size_ = 16;
  bool light_ = false;
  std::array<Icon, 6> icons_;  // each language with each badge
  std::wstring problem_;
};

}  // namespace vkey
