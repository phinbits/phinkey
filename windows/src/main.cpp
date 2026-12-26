#include "app.h"
#include "dialogs.h"
#include "single_instance.h"
#include "strings.h"

#include <commctrl.h>
#include <objbase.h>
#include <shlobj.h>

namespace {

using namespace vkey;

constexpr DWORD kReplaceWaitMs = 10000;

// Some of the system's file windows need COM.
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

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR arguments, int) {
  const bool replacing = std::wstring_view(arguments) == L"--replace";
  const SingleInstance instance(replacing ? kReplaceWaitMs : 0);
  if (!instance.alone()) {
    show_running_copy();
    return 0;
  }
  const Com com;
  const INITCOMMONCONTROLSEX controls{sizeof(INITCOMMONCONTROLSEX), ICC_STANDARD_CLASSES |
                                                                        ICC_LISTVIEW_CLASSES |
                                                                        ICC_TAB_CLASSES |
                                                                        ICC_UPDOWN_CLASS};
  InitCommonControlsEx(&controls);
  const std::wstring path = settings_path();
  if (path.empty()) {
    show_problem(nullptr, S_NO_APPDATA);
    return 1;
  }
  App app(path);
  return app.run();
}
