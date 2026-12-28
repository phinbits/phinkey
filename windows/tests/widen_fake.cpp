// The one part of the menu's text that needs Windows, done here for the tests.
#include "wide_text.h"

namespace vkey {

std::wstring widen(std::string_view utf8) {
  std::wstring out;
  for (const char ch : utf8) {
    const auto byte = static_cast<unsigned char>(ch);
    if ((byte & 0xC0) == 0x80 && !out.empty()) {
      out.back() = static_cast<wchar_t>((out.back() << 6) | (byte & 0x3F));
    } else {
      out += static_cast<wchar_t>(byte < 0x80 ? byte : byte & (byte < 0xE0 ? 0x1F : 0x0F));
    }
  }
  return out;
}

}  // namespace vkey
