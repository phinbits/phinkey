#include "dialogs.h"
#include "icon_renderer.h"
#include "resource.h"
#include "settings_dialogs.h"
#include "strings.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace vkey {
namespace {

constexpr const char *kKinds[] = {"text", "symbol", "image"};
constexpr const wchar_t *kKindNames[] = {S_KIND_TEXT, S_KIND_SYMBOL, S_KIND_IMAGE};
constexpr const wchar_t *kKindHints[] = {S_HINT_TEXT, S_HINT_SYMBOL, S_HINT_IMAGE};

size_t kind_index(const std::string &kind) {
  const auto found = std::ranges::find(kKinds, kind);
  return found == std::end(kKinds) ? 0 : static_cast<size_t>(found - std::begin(kKinds));
}

struct Strip {
  RECT area;
  bool light;
};

// Draws both icons at the size the tray uses, and twice as large.
void draw_strip(HDC target, const Strip &strip, const IconStyle (&styles)[2]) {
  const BYTE grey = strip.light ? 0xEE : 0x1F;
  const Brush taskbar(CreateSolidBrush(RGB(grey, grey, grey)));
  FillRect(target, &strip.area, taskbar.get());
  const int small = GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForWindow(WindowFromDC(target)));
  const int height = strip.area.bottom - strip.area.top;
  int x = strip.area.left + small;
  for (const int size : {small, small * 2}) {
    for (const IconStyle &style : styles) {
      const DrawnIcon drawn = draw_icon({style, size, strip.light});
      if (drawn.icon) {
        DrawIconEx(target, x, strip.area.top + (height - size) / 2, drawn.icon.get(), size, size, 0,
                   nullptr, DI_NORMAL);
      }
      x += size + small;
    }
  }
}

}  // namespace

int IconDialog::template_id() const { return IDD_ICON; }

void IconDialog::init() {
  add_choices(IDC_KIND, kKindNames);
  check(IDC_ICON_VIETNAMESE, true);
  show_style();
}

// Fills the fields from the settings of the chosen icon.
void IconDialog::show_style() {
  const bool was_filling = std::exchange(filling_, true);
  const IconStyle style = read_icon(context_.core, vietnamese_);
  choose(IDC_KIND, kind_index(style.kind));
  set_text(IDC_VALUE, style.value);
  set_text(IDC_FOREGROUND, style.foreground);
  set_text(IDC_BACKGROUND, style.background);
  check(IDC_OUTLINE, style.outline);
  show_kind();
  show_problems();
  filling_ = was_filling;
}

void IconDialog::show_kind() {
  const size_t kind = chosen(IDC_KIND);
  set_note(IDC_HINT, kKindHints[kind]);
  EnableWindow(item(IDC_BROWSE), kKinds[kind] == std::string_view("image"));
}

void IconDialog::on_command(int id, int code) {
  if (id == IDOK || id == IDCANCEL) {
    EndDialog(dialog_, id);
    return;
  }
  if (id == IDC_KIND && code == CBN_SELCHANGE) {
    show_kind();
    return save("kind", json_quote(kKinds[chosen(id)]));
  }
  if (code == EN_CHANGE) {
    if (id == IDC_VALUE) return change_field(id, "value");
    if (id == IDC_FOREGROUND) return change_color(id, "foreground");
    if (id == IDC_BACKGROUND) return change_color(id, "background");
  }
  if (code != BN_CLICKED) return;
  switch (id) {
    case IDC_ICON_VIETNAMESE:
    case IDC_ICON_ENGLISH:
      vietnamese_ = id == IDC_ICON_VIETNAMESE;
      return show_style();
    case IDC_OUTLINE:
      return save("outline", checked(id) ? "true" : "false");
    case IDC_PICK_FOREGROUND:
      return pick_color_for(IDC_FOREGROUND);
    case IDC_PICK_BACKGROUND:
      return pick_color_for(IDC_BACKGROUND);
    case IDC_BROWSE:
      return browse();
  }
}

void IconDialog::change_field(int id, const char *setting) { save(setting, json_quote(text(id))); }

void IconDialog::change_color(int id, const char *setting) {
  const std::string color = text(id);
  const bool is_automatic = id == IDC_BACKGROUND && color == kAutomaticColor;
  if (!color.empty() && !is_automatic && !parse_color(color)) {
    return set_note(IDC_NOTE, S_BAD_COLOR);
  }
  change_field(id, setting);
}

void IconDialog::pick_color_for(int id) {
  const std::optional<uint32_t> color = pick_color(dialog_, parse_color(text(id)).value_or(0));
  if (!color) return;
  char code[8];
  std::snprintf(code, sizeof code, "#%06X", static_cast<unsigned>(*color & 0xFFFFFF));
  set_text(id, code);  // the change event saves it
}

void IconDialog::browse() {
  const std::optional<std::wstring> path = pick_file(dialog_, {S_PICK_IMAGE, S_FILTER_IMAGES});
  if (path) set_text(IDC_VALUE, narrow(*path));  // the change event saves it
}

void IconDialog::save(const char *setting, const std::string &json) {
  const char *mode = vietnamese_ ? "vietnamese" : "english";
  finish(context_.core.set(json_path({"icon", mode, setting}), json));
  show_problems();
}

// Says why the chosen icon can't be drawn, and draws the preview again.
void IconDialog::show_problems() {
  set_note(IDC_NOTE, draw_icon({read_icon(context_.core, vietnamese_)}).problem);
  InvalidateRect(item(IDC_PREVIEW), nullptr, FALSE);
}

void IconDialog::on_draw(const DRAWITEMSTRUCT &item) {
  const IconStyle styles[2] = {read_icon(context_.core, true), read_icon(context_.core, false)};
  const LONG middle = (item.rcItem.left + item.rcItem.right) / 2;
  RECT left = item.rcItem, right = item.rcItem;
  left.right = right.left = middle;
  draw_strip(item.hDC, {left, false}, styles);
  draw_strip(item.hDC, {right, true}, styles);
}

}  // namespace vkey
