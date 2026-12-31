#include "dialogs.h"

#include "strings.h"
#include "win.h"

namespace vkey {

bool shows_window() {
  bool found = false;
  EnumThreadWindows(
      GetCurrentThreadId(),
      [](HWND window, LPARAM shown) -> BOOL {
        if (!IsWindowVisible(window)) return TRUE;
        *reinterpret_cast<bool *>(shown) = true;
        return FALSE;
      },
      reinterpret_cast<LPARAM>(&found));
  return found;
}

void show_problem(HWND owner, const std::wstring &text) {
  MessageBoxW(owner, text.c_str(), S_APP, MB_OK | MB_ICONWARNING);
}

}  // namespace vkey
