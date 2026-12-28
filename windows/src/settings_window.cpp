#include "settings_window.h"

#include "process_info.h"

#include <filesystem>
#include <utility>

namespace vkey {
namespace {

struct Search {
  DWORD process;
  HWND found;
};

BOOL CALLBACK match(HWND window, LPARAM data) {
  auto &search = *reinterpret_cast<Search *>(data);
  DWORD process = 0;
  GetWindowThreadProcessId(window, &process);
  const bool is_main = IsWindowVisible(window) && !GetWindow(window, GW_OWNER);
  if (process == search.process && is_main) search.found = window;
  return search.found == nullptr;
}

HWND main_window(DWORD process) {
  Search search{process, nullptr};
  EnumWindows(match, reinterpret_cast<LPARAM>(&search));
  return search.found;
}

}  // namespace

std::wstring SettingsWindow::show(const std::string &tab) {
  if (is_open()) {
    request_ = tab;
    if (const HWND window = main_window(id_)) {
      if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
      // A file window it has open stays in front of it.
      SetForegroundWindow(GetLastActivePopup(window));
    }
    return {};
  }
  const std::filesystem::path program =
      std::filesystem::path(own_path()).replace_filename(L"VNKeySettings.exe");
  std::wstring command = L"\"" + program.wstring() + L"\"";
  if (!tab.empty()) command += L" --tab=" + widen(tab);
  STARTUPINFOW start{};
  start.cb = sizeof start;
  PROCESS_INFORMATION process{};
  if (!CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                      &start, &process)) {
    return error_text(GetLastError());
  }
  CloseHandle(process.hThread);
  process_.reset(process.hProcess);
  id_ = process.dwProcessId;
  request_.reset();
  return {};
}

bool SettingsWindow::is_open() const {
  return process_ && WaitForSingleObject(process_.get(), 0) == WAIT_TIMEOUT;
}

void SettingsWindow::close() {
  if (!is_open()) return;
  if (const HWND window = main_window(id_)) PostMessageW(window, WM_CLOSE, 0, 0);
}

std::optional<std::string> SettingsWindow::take_request() {
  return std::exchange(request_, std::nullopt);
}

}  // namespace vkey
