// Whether PhinKey starts with its window open.
#pragma once

#include <string_view>

namespace vkey {

enum class StartWindow { None, Settings, Welcome };

struct Start {
  std::wstring_view arguments;
  bool has_window = false;    // PhinKey.exe
  bool has_settings = false;  // the settings file was there before this start
  bool took_over = false;     // from a PhinKeyLite.exe that was running
};

inline StartWindow start_window(const Start &start) {
  // Any argument is a quiet start: with the computer, or in the place of a copy that quits.
  if (!start.has_window || !start.arguments.empty()) return StartWindow::None;
  if (!start.has_settings) return StartWindow::Welcome;
  return start.took_over ? StartWindow::Settings : StartWindow::None;
}

}  // namespace vkey
