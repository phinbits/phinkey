#include "preset_button.h"

#include "icon_renderer.h"

namespace vkey {
namespace {

void draw_frame(const DRAWITEMSTRUCT &item, bool in_use) {
  RECT frame = item.rcItem;
  const HBRUSH brush = GetSysColorBrush(in_use ? COLOR_HIGHLIGHT : COLOR_BTNSHADOW);
  const int width = in_use ? GetSystemMetricsForDpi(SM_CXEDGE, GetDpiForWindow(item.hwndItem)) : 1;
  for (int i = 0; i < width; ++i) {
    FrameRect(item.hDC, &frame, brush);
    InflateRect(&frame, -1, -1);
  }
}

void draw_icons(const DRAWITEMSTRUCT &item, const IconPreset &preset) {
  const UINT dpi = GetDpiForWindow(item.hwndItem);
  const int size = GetSystemMetricsForDpi(SM_CXSMICON, dpi) * 5 / 4;
  const COLORREF face = GetSysColor(COLOR_BTNFACE);
  const bool light = GetRValue(face) + GetGValue(face) + GetBValue(face) > 3 * 127;
  const int gap = size / 2;
  int x = (item.rcItem.left + item.rcItem.right - 2 * size - gap) / 2;
  const int y = item.rcItem.top + size / 3;
  for (const IconStyle &style : {preset.vietnamese, preset.english}) {
    const DrawnIcon drawn = draw_icon({style, size, light});
    if (drawn.icon) {
      DrawIconEx(item.hDC, x, y, drawn.icon.get(), size, size, 0, nullptr, DI_NORMAL);
    }
    x += size + gap;
  }
}

}  // namespace

void draw_preset(const DRAWITEMSTRUCT &item, const IconPreset &preset, bool in_use) {
  FillRect(item.hDC, &item.rcItem, GetSysColorBrush(COLOR_BTNFACE));
  draw_frame(item, in_use);
  draw_icons(item, preset);
  RECT label = item.rcItem;
  InflateRect(&label, -4, -4);
  SetBkMode(item.hDC, TRANSPARENT);
  SetTextColor(item.hDC, GetSysColor(COLOR_BTNTEXT));
  DrawTextW(item.hDC, preset.name, -1, &label, DT_CENTER | DT_BOTTOM | DT_SINGLELINE);
  if (item.itemState & ODS_FOCUS) DrawFocusRect(item.hDC, &label);
}

}  // namespace vkey
