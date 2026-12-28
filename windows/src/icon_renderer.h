#pragma once

#include "settings_model.h"
#include "win.h"

namespace vkey {

// Starts GDI+ for as long as it lives. Nothing here can be drawn without one.
class GdiPlus {
 public:
  GdiPlus();
  ~GdiPlus();
  GdiPlus(const GdiPlus &) = delete;
  GdiPlus &operator=(const GdiPlus &) = delete;

 private:
  ULONG_PTR token_ = 0;
};

struct IconRequest {
  IconStyle style;
  int size = 16;
  bool light_taskbar = false;
  bool warning = false;  // adds a badge
};

struct DrawnIcon {
  Icon icon;             // null when there is a problem
  std::wstring problem;
};

DrawnIcon draw_icon(const IconRequest &request);

struct DrawnPixels {
  std::string rgba;  // straight colours, row by row from the top, in hex
  std::wstring problem;
};

// The same drawing, for the settings window to show.
DrawnPixels draw_pixels(const IconRequest &request);

}  // namespace vkey
