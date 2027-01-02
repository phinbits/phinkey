#include "app.h"
#include "dialogs.h"
#include "edition.h"
#include "single_instance.h"
#include "start_window.h"
#include "strings.h"

#include <objbase.h>
#include <shlobj.h>

#include <filesystem>
#include <optional>

#ifdef PHINKEY_GUI
// The settings window, from settings/src/lib.rs.
extern "C" void phinkey_settings_run();
#endif

namespace {

using namespace vkey;

constexpr DWORD kReplaceWaitMs = 10000;
constexpr DWORD kTakeOverPollMs = 100;
// Showing a file in Explorer needs COM.
class Com {
 public:
  Com() : ready_(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {}
  ~Com() {
    if (ready_) CoUninitialize();
  }
  Com(const Com &) = delete;
  Com &operator=(const Com &) = delete;

 private:
  bool ready_;
};

std::wstring settings_path() {
  wchar_t *folder = nullptr;
  const HRESULT result = SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &folder);
  const std::unique_ptr<wchar_t, Closer<CoTaskMemFree>> owned(folder);
  if (FAILED(result)) return {};
  return std::wstring(folder) + L"\\VKey\\settings.json";
}

void show_running_copy() {
  const HWND window = FindWindowW(kMainWindowClass, nullptr);
  if (!window) return;
  DWORD process = 0;
  GetWindowThreadProcessId(window, &process);
  // Only the program the user just started may let another one come to the front.
  AllowSetForegroundWindow(process);
  PostMessageW(window, kShowSettingsMessage, 0, 0);
}

// Closes PhinKeyLite.exe and takes its place. Returns false when this copy has nothing left to do.
bool take_over(SingleInstance &instance) {
  bool asked = false;
  for (DWORD waited = 0; waited < kReplaceWaitMs; waited += kTakeOverPollMs) {
    // Another PhinKey.exe got there first.
    if (FindWindowW(kMainWindowClass, kGuiWindowTitle)) {
      show_running_copy();
      return false;
    }
    // The other copy may still be starting and have no window yet.
    const HWND other = asked ? nullptr : FindWindowW(kMainWindowClass, S_APP);
    if (other) {
      // It saves and quits. Windows refuses this when it runs as administrator and we don't.
      asked = PostMessageW(other, WM_CLOSE, 0, 0);
      if (!asked && GetLastError() == ERROR_ACCESS_DENIED) break;
    }
    if (instance.wait(kTakeOverPollMs)) return true;
  }
  show_problem(nullptr, S_CANNOT_TAKE_OVER);
  return false;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR arguments, int) {
#ifdef PHINKEY_GUI
  if (std::wstring_view(arguments).starts_with(kWindowArgument)) {
    phinkey_settings_run();
    return 0;
  }
#endif
  const bool replacing = std::wstring_view(arguments) == L"--replace";
  // Before the wait: see AskedRestart.
  std::optional<AskedRestart> asked;
  if (replacing) asked.emplace();
  SingleInstance instance;
  bool took_over = false;
  // --replace is for a copy that is about to quit. After an update that waits until the user has
  // closed its windows, however long that takes: giving up would leave no keyboard once it quits.
  if (!instance.wait(replacing ? INFINITE : 0)) {
    if (!kHasWindow || FindWindowW(kMainWindowClass, kGuiWindowTitle)) {
      show_running_copy();
      return 0;
    }
    if (!take_over(instance)) return 0;
    took_over = true;
  }
  const bool updated = asked && asked->is_set();
  // Kept, it would still be set for the copy that replaces us one day.
  asked.reset();
  const Com com;
  const std::wstring path = settings_path();
  if (path.empty()) {
    show_problem(nullptr, S_NO_APPDATA);
    return 1;
  }
  // Asked before the app, which moves a broken file away.
  std::error_code ignored;
  const bool has_settings = std::filesystem::exists(path, ignored);
  App app(path);
  return app.run(start_window({arguments, kHasWindow, has_settings, took_over, updated}));
}
