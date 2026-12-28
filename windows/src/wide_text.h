// Text for Windows, apart from the parts that need it, so that the tests can use it too.
#pragma once

#include <string>
#include <string_view>

namespace vkey {

std::wstring widen(std::string_view utf8);  // in win.cpp

// Puts values in place of %1 and %2.
std::wstring fill(std::wstring_view pattern, std::wstring_view first,
                  std::wstring_view second = {});

// For a menu, which shows a single & as an underline.
std::wstring menu_escaped(std::wstring_view text);

}  // namespace vkey
