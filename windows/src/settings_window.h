// The settings window: a program of its own beside ours, written in Rust and shared with macOS.
#pragma once

#include "win.h"

#include <optional>
#include <string>

namespace vkey {

class SettingsWindow {
 public:
  SettingsWindow() = default;
  ~SettingsWindow() { close(); }
  SettingsWindow(const SettingsWindow &) = delete;
  SettingsWindow &operator=(const SettingsWindow &) = delete;

  // Opens the window or brings it to the front, on this tab when one is named. Returns what went
  // wrong, or an empty string.
  std::wstring show(const std::string &tab = {});
  bool is_open() const;
  void close();
  // The tab asked for since the last call, empty for none in particular. The window asks for it
  // each time it reads the settings.
  std::optional<std::string> take_request();

 private:
  Handle process_;
  DWORD id_ = 0;
  std::optional<std::string> request_;
};

}  // namespace vkey
