#include "dialogs.h"

#include "strings.h"

namespace vkey {

void show_problem(HWND owner, const std::wstring &text) {
  MessageBoxW(owner, text.c_str(), S_APP, MB_OK | MB_ICONWARNING);
}

}  // namespace vkey
