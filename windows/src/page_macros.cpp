#include "dialogs.h"
#include "list_view.h"
#include "macro_import.h"
#include "macro_search.h"
#include "pages.h"
#include "resource.h"
#include "settings_dialogs.h"
#include "strings.h"

#include <algorithm>
#include <utility>

namespace vkey {
namespace {

Row row_of(const Macro &macro) {
  // A new line presses Enter, so it has to show.
  std::wstring text;
  for (const wchar_t unit : widen(macro.text)) {
    if (unit == L'\n') {
      text += L" ⏎ ";
    } else if (unit != L'\r') {
      text += unit;
    }
  }
  return {widen(macro.key), text};
}

}  // namespace

int MacrosPage::template_id() const { return IDD_MACROS; }

void MacrosPage::init() {
  check(IDC_MACROS_ENABLED, read_flag(context_.core, "macros_enabled"));
  check(IDC_MACROS_ENGLISH, read_flag(context_.core, "macros_in_english"));
  add_columns(item(IDC_LIST), {{S_COLUMN_SHORTHAND, 30}, {S_COLUMN_TEXT, 70}});
  SendDlgItemMessageW(dialog_, IDC_SEARCH, EM_SETCUEBANNER, TRUE,
                      reinterpret_cast<LPARAM>(S_SEARCH_HINT));
  refresh();
}

void MacrosPage::refresh() {
  const bool was_filling = std::exchange(filling_, true);
  const std::string query = text(IDC_SEARCH);
  macros_ = read_macros(context_.core);
  std::erase_if(macros_, [&](const Macro &macro) { return !matches_search(macro, query); });
  std::vector<Row> rows;
  std::optional<size_t> selected;
  for (const Macro &macro : macros_) {
    if (macro.key == selected_) selected = rows.size();
    rows.push_back(row_of(macro));
  }
  set_rows(item(IDC_LIST), rows, selected);
  filling_ = was_filling;
  show_selection();
}

void MacrosPage::show_selection() {
  const std::optional<size_t> row = selected_row(item(IDC_LIST));
  selected_ = row ? macros_[*row].key : std::string();
  EnableWindow(item(IDC_REMOVE), row.has_value());
  EnableWindow(item(IDC_EDIT), row.has_value());
}

void MacrosPage::on_notify(const NMHDR &header) {
  if (header.idFrom != IDC_LIST) return;
  if (header.code == NM_DBLCLK) return edit_selected();
  if (header.code != LVN_ITEMCHANGED) return;
  const auto &change = reinterpret_cast<const NMLISTVIEW &>(header);
  if ((change.uNewState ^ change.uOldState) & LVIS_SELECTED) show_selection();
}

void MacrosPage::confirm() {
  if (GetFocus() == item(IDC_LIST)) edit_selected();
}

void MacrosPage::on_command(int id, int code) {
  if (id == IDC_SEARCH && code == EN_CHANGE) return refresh();
  if (code != BN_CLICKED) return;
  switch (id) {
    case IDC_MACROS_ENABLED:
      return save_check(id, "macros_enabled");
    case IDC_MACROS_ENGLISH:
      return save_check(id, "macros_in_english");
    case IDC_ADD:
      return open_editor({});
    case IDC_EDIT:
      return edit_selected();
    case IDC_REMOVE:
      return delete_selected();
    case IDC_IMPORT:
      if (import_macros(dialog_, context_.core)) context_.changed();
      return refresh();
  }
}

void MacrosPage::edit_selected() {
  const std::optional<size_t> row = selected_row(item(IDC_LIST));
  // A copy, because the list is read again when the dialog closes.
  if (row) open_editor(Macro(macros_[*row]));
}

void MacrosPage::open_editor(const Macro &macro) {
  MacroDialog editor(context_, macro);
  editor.run_modal(dialog_);
  if (!editor.saved()) return;
  selected_ = *editor.saved();
  refresh();
  // The search would hide what was just saved.
  if (selected_.empty()) {
    selected_ = *editor.saved();
    set_text(IDC_SEARCH, "");
    refresh();
  }
}

void MacrosPage::delete_selected() {
  if (selected_.empty()) return;
  if (!vkey::confirm(dialog_, fill(S_CONFIRM_DELETE, widen(selected_)))) return;
  finish(context_.core.set(json_path({"macros", selected_}), "null"));
  refresh();
}

}  // namespace vkey
