// Saves all settings to a file the user keeps, and puts such a file back.
#pragma once

#include "core.h"
#include "win.h"

namespace vkey {

void export_settings(HWND owner, const Core &core);
// True when the settings were replaced.
bool import_settings(HWND owner, Core &core);

}  // namespace vkey
