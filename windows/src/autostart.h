#pragma once

#include <string>

namespace vkey {

// Starts VKey when the user signs in, or stops doing so. Returns what went wrong, or an empty
// string.
std::wstring set_autostart(bool enabled);

}  // namespace vkey
