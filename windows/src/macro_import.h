#pragma once

#include "core.h"
#include "win.h"

namespace vkey {

// Asks for an EVKey or UniKey macro file, adds its macros and says how many. True when some were
// added.
bool import_macros(HWND owner, Core &core);

}  // namespace vkey
