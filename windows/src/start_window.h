// Whether PhinKey starts with its window open, and how.
#pragma once

#include <string_view>

namespace vkey {

// Welcome greets a first start, Updated says that the version is new.
enum class StartWindow { None, Settings, Welcome, Updated };

struct Start {
  std::wstring_view arguments;
  bool has_window = false;    // PhinKey.exe
  bool has_settings = false;  // the settings file was there before this start
  bool took_over = false;     // from a PhinKeyLite.exe that was running
  bool updated = false;       // after an update the user asked to restart into
};

inline StartWindow start_window(const Start &start) {
  if (!start.has_window) return StartWindow::None;
  if (start.updated) return StartWindow::Updated;
  // Any argument is a quiet start: with the computer, or in the place of a copy that quits.
  if (!start.arguments.empty()) return StartWindow::None;
  if (!start.has_settings) return StartWindow::Welcome;
  return start.took_over ? StartWindow::Settings : StartWindow::None;
}

}  // namespace vkey
