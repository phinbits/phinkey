#pragma once

#include "tray_model.h"
#include "win.h"

namespace vkey {

// Shows the menu and waits. Returns the MenuCommand chosen.
UINT show_tray_menu(HWND owner, POINT at, const std::vector<MenuItem> &items);

}  // namespace vkey
