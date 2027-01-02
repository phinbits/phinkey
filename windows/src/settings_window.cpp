#include "settings_window.h"

#include "edition.h"
#include "process_info.h"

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

// The top-left of the screen the mouse is on, inside the taskbar.
POINT screen_under_mouse() {
  POINT mouse{};
  GetCursorPos(&mouse);
  MONITORINFO screen{};
  screen.cbSize = sizeof screen;
  GetMonitorInfoW(MonitorFromPoint(mouse, MONITOR_DEFAULTTOPRIMARY), &screen);
  return {screen.rcWork.left, screen.rcWork.top};
}

Handle job_that_ends_with_us() {
  Handle job(CreateJobObjectW(nullptr, nullptr));
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  if (job && !SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits,
                                      sizeof limits)) {
    job.reset();
  }
  return job;
}

}  // namespace

std::wstring SettingsWindow::show(const std::string &tab, StartWindow how) {
  if (is_open()) {
    request_ = tab;
    if (const HWND window = main_window(id_)) {
      if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
      // A file window it has open stays in front of it.
      SetForegroundWindow(GetLastActivePopup(window));
    }
    return {};
  }
  Handle job = job_that_ends_with_us();
  if (!job) return error_text(GetLastError());
  const std::wstring program = own_path();
  std::wstring command = L"\"" + program + L"\" " + kWindowArgument;
  if (!tab.empty()) command += L" --tab=" + widen(tab);
  if (how == StartWindow::Welcome) command += L" --welcome";
  if (how == StartWindow::Updated) command += L" --updated";
  STARTUPINFOW start{};
  start.cb = sizeof start;
  // Rune centres the window on the screen it is made on.
  const POINT screen = screen_under_mouse();
  start.dwFlags = STARTF_USEPOSITION;
  start.dwX = static_cast<DWORD>(screen.x);
  start.dwY = static_cast<DWORD>(screen.y);
  PROCESS_INFORMATION process{};
  // Held still until it is in the job.
  if (!CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED,
                      nullptr, nullptr, &start, &process)) {
    return error_text(GetLastError());
  }
  const Handle thread(process.hThread);
  Handle started(process.hProcess);
  if (!AssignProcessToJobObject(job.get(), started.get()) ||
      ResumeThread(thread.get()) == static_cast<DWORD>(-1)) {
    const std::wstring problem = error_text(GetLastError());
    TerminateProcess(started.get(), 1);
    return problem;
  }
  job_ = std::move(job);
  process_ = std::move(started);
  id_ = process.dwProcessId;
  request_.reset();
  return {};
}

bool SettingsWindow::is_open() const {
  return process_ && WaitForSingleObject(process_.get(), 0) == WAIT_TIMEOUT;
}

std::optional<std::string> SettingsWindow::take_request() {
  return std::exchange(request_, std::nullopt);
}

}  // namespace vkey
