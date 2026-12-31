// The parts of the text handling that need Windows, done here for the tests.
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

std::string narrow(std::wstring_view text) {
  std::string out;
  for (const wchar_t ch : text) {
    if (ch < 0x80) {
      out += static_cast<char>(ch);
      continue;
    }
    if (ch < 0x800) {
      out += static_cast<char>(0xC0 | (ch >> 6));
    } else {
      if (ch < 0x10000) {
        out += static_cast<char>(0xE0 | (ch >> 12));
      } else {
        out += static_cast<char>(0xF0 | (ch >> 18));
        out += static_cast<char>(0x80 | ((ch >> 12) & 0x3F));
      }
      out += static_cast<char>(0x80 | ((ch >> 6) & 0x3F));
    }
    out += static_cast<char>(0x80 | (ch & 0x3F));
  }
  return out;
}

}  // namespace vkey
