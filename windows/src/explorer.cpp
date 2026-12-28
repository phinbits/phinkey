#include "explorer.h"

#include "debug_log.h"
#include "win.h"

#include <shellapi.h>

namespace vkey {
namespace {

std::wstring explorer(const std::wstring &arguments) {
  // By its full path: a program of the same name beside ours must not run instead.
  wchar_t windows[MAX_PATH] = {};
  GetWindowsDirectoryW(windows, MAX_PATH);
  const std::wstring program = std::wstring(windows) + L"\\explorer.exe";
  const auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(
      nullptr, L"open", program.c_str(), arguments.c_str(), nullptr, SW_SHOWNORMAL));
  // Values up to 32 are errors.
  return result > 32 ? std::wstring() : error_text(GetLastError());
}

}  // namespace

std::wstring open_file(const std::filesystem::path &file) {
  return explorer(L"\"" + file.wstring() + L"\"");
}

std::wstring show_log(const std::filesystem::path &settings_path) {
  const std::filesystem::path log = log_path(settings_path);
  std::error_code ignored;
  // Nothing is written until something happens, so until then only the folder can be shown.
  return std::filesystem::exists(log, ignored) ? explorer(L"/select,\"" + log.wstring() + L"\"")
                                               : open_file(log.parent_path());
}

}  // namespace vkey
