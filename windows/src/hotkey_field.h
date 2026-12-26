// A button that shows a shortcut and, once clicked, takes the next one pressed.
#pragma once

#include "win.h"

#include <functional>

namespace vkey {

struct HotkeyOptions {
  std::string current;
  bool takes_escape = false;  // otherwise Esc alone cancels
  std::function<void(bool)> recording;  // keys must reach the field untouched while true
  // Saves the shortcut and returns the one now in effect.
  std::function<std::string(const std::string &)> chosen;
};

void attach_hotkey_field(HWND button, HotkeyOptions options);
// Starts recording, or gives up when already recording.
void toggle_recording(HWND button);
void show_shortcut(HWND button, const std::string &shortcut);

}  // namespace vkey
