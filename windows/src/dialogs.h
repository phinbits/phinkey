#pragma once

#include "win.h"

namespace vkey {

void show_problem(HWND owner, const std::wstring &text);
// Whether this thread has a window on screen: a dialog of ours or the tray menu.
bool shows_window();

}  // namespace vkey
