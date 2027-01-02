// The settings window: our own program run a second time, so that typing carries none of it. The
// window is written in Rust and shared with macOS.
#pragma once

#include "start_window.h"
#include "win.h"

#include <optional>
#include <string>

namespace vkey {

class SettingsWindow {
 public:
  SettingsWindow() = default;
  SettingsWindow(const SettingsWindow &) = delete;
  SettingsWindow &operator=(const SettingsWindow &) = delete;

  // Opens the window or brings it to the front, on this tab when one is named. how tells a window
  // that is opened what to greet with. Returns what went wrong, or an empty string.
  std::wstring show(const std::string &tab = {}, StartWindow how = StartWindow::Settings);
  bool is_open() const;
  void close() { job_.reset(); }
  // The tab asked for since the last call, empty for none in particular. The window asks for it
  // each time it reads the settings.
  std::optional<std::string> take_request();

 private:
  // The window goes when this closes, however we quit, so that two are never on screen.
  Handle job_;
  Handle process_;
  DWORD id_ = 0;
  std::optional<std::string> request_;
};

}  // namespace vkey
