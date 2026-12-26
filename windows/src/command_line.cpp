#include "command_line.h"

namespace vkey {

std::wstring base_name(std::wstring_view path) {
  const size_t slash = path.find_last_of(L"\\/");
  return std::wstring(slash == std::wstring_view::npos ? path : path.substr(slash + 1));
}

std::wstring command_executable(std::wstring_view command) {
  if (command.starts_with(L'"')) {
    command.remove_prefix(1);
    return base_name(command.substr(0, command.find(L'"')));
  }
  // An unquoted path may hold spaces, so it ends at the first ".exe" and not at the first space.
  for (size_t at = command.find(L'.'); at != std::wstring_view::npos;
       at = command.find(L'.', at + 1)) {
    const std::wstring_view end = command.substr(at + 1, 3);
    if (end == L"exe" || end == L"EXE") return base_name(command.substr(0, at + 4));
  }
  return {};
}

}  // namespace vkey
