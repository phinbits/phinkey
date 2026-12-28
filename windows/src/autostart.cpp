#include "autostart.h"

#include "edition.h"
#include "process_info.h"
#include "registry.h"
#include "strings.h"

namespace vkey {
namespace {

// Stays the same when the app gets a new name, so that the old entry is replaced.
constexpr const wchar_t *kRunEntry = L"VKey";

}  // namespace

std::wstring set_autostart(bool enabled) {
  HKEY opened = nullptr;
  LSTATUS status = RegCreateKeyExW(HKEY_CURRENT_USER,
                                   L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0,
                                   nullptr, 0, KEY_SET_VALUE, nullptr, &opened, nullptr);
  const RegistryKey key(status == ERROR_SUCCESS ? opened : nullptr);
  if (key) {
    std::optional<std::wstring> command;
    if (enabled) {
      command = L'"' + own_path() + L'"';
      if (kHasWindow) *command += std::wstring(L" ") + kQuietArgument;
    }
    status = write_registry(key.get(), kRunEntry, command);
  }
  if (status == ERROR_SUCCESS) return {};
  return fill(S_AUTOSTART_FAILED, error_text(static_cast<DWORD>(status)));
}

}  // namespace vkey
