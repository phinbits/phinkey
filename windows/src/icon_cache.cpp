#include "icon_cache.h"

#include "registry.h"

namespace vkey {
namespace {

int tray_icon_size() {
  const HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
  const UINT dpi = taskbar ? GetDpiForWindow(taskbar) : GetDpiForSystem();
  return GetSystemMetricsForDpi(SM_CXSMICON, dpi);
}

bool taskbar_is_light() {
  return read_registry_number(HKEY_CURRENT_USER,
                              L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                              L"SystemUsesLightTheme")
             .value_or(0) != 0;
}

}  // namespace

void IconCache::follow_taskbar() {
  size_ = tray_icon_size();
  light_ = taskbar_is_light();
  for (Icon &icon : icons_) icon.reset();
}

HICON IconCache::get(bool vietnamese, Badge badge) {
  Icon &icon = icons_[(vietnamese ? 1u : 0u) + 2 * static_cast<size_t>(badge)];
  if (!icon) {
    IconRequest request{read_icon(core_, vietnamese), size_, light_, badge};
    DrawnIcon drawn = draw_icon(request);
    problem_ = drawn.problem;
    if (!drawn.icon) {
      request.style = {"text", vietnamese ? "V" : "E", "", "", false};
      drawn = draw_icon(request);
    }
    icon = std::move(drawn.icon);
  }
  return icon.get();
}

}  // namespace vkey
