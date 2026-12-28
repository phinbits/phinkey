#include "wide_text.h"

namespace vkey {

std::wstring fill(std::wstring_view pattern, std::wstring_view first, std::wstring_view second) {
  std::wstring out;
  for (size_t i = 0; i < pattern.size(); ++i) {
    const std::wstring_view here = pattern.substr(i, 2);
    if (here == L"%1" || here == L"%2") {
      out += here == L"%1" ? first : second;
      ++i;
    } else {
      out += pattern[i];
    }
  }
  return out;
}

}  // namespace vkey
