#pragma once

#include <string>
#include <string_view>

namespace vkey {

// The file name in a path.
std::wstring base_name(std::wstring_view path);

// The executable's file name in a registered command such as "C:\\a b\\x.exe" -- "%1". Empty when
// there is none.
std::wstring command_executable(std::wstring_view command);

}  // namespace vkey
