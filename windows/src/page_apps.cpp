#include "app_choices.h"
#include "command_line.h"
#include "dialogs.h"
#include "list_view.h"
#include "pages.h"
#include "resource.h"
#include "settings_dialogs.h"
#include "strings.h"

#include <utility>

namespace vkey {
namespace {

Row row_of(const AppRule &app) {
  std::wstring name = widen(app.id);
  if (!app.method.empty()) {
    name = fill(S_APP_METHOD, name, app.method == "telex" ? S_MENU_TELEX : S_MENU_VNI);
  }
  std::wstring language = S_NOT_SET;
  if (app.vietnamese) language = *app.vietnamese ? S_VIETNAMESE : S_ENGLISH;
  if (language_of(app) != AppLanguage::Last) language = fill(S_ALWAYS, language);
  return {name, language};
}

}  // namespace

int AppsPage::template_id() const { return IDD_APPS; }

void AppsPage::init() {
  check(IDC_APP_MEMORY, read_flag(context_.core, "per_app_memory"));
  add_columns(item(IDC_LIST), {{S_COLUMN_APP, 60}, {S_COLUMN_LANGUAGE, 40}});
  add_choices(IDC_LANGUAGE, kLanguageNames);
  refresh();
}

void AppsPage::refresh() {
  const bool was_filling = std::exchange(filling_, true);
  const std::vector<AppRule> all = read_apps(context_.core);
  apps_ = listed_apps(all, kept_, all_);
  std::vector<Row> rows;
  std::optional<size_t> selected;
  for (const AppRule &app : apps_) {
    if (app.id == selected_) selected = rows.size();
    rows.push_back(row_of(app));
  }
  set_rows(item(IDC_LIST), rows, selected);
  show_more_button(all.size() - listed_apps(all, kept_, false).size());
  filling_ = was_filling;
  show_selection();
}

// hidden counts the apps only the long list shows.
void AppsPage::show_more_button(size_t hidden) {
  set_note(IDC_MORE_APPS,
           all_ ? std::wstring(S_HIDE_REMEMBERED)
                : fill(S_SHOW_REMEMBERED, std::to_wstring(hidden)));
  EnableWindow(item(IDC_MORE_APPS), all_ || hidden > 0);
}

void AppsPage::show_selection() {
  const bool was_filling = std::exchange(filling_, true);
  const std::optional<size_t> row = selected_row(item(IDC_LIST));
  const AppRule app = row ? apps_[*row] : AppRule{};
  selected_ = app.id;
  for (const int id : {IDC_LANGUAGE, IDC_APP_OPTIONS, IDC_REMOVE}) {
    EnableWindow(item(id), row.has_value());
  }
  choose(IDC_LANGUAGE, static_cast<size_t>(language_of(app)));
  filling_ = was_filling;
}

void AppsPage::on_notify(const NMHDR &header) {
  if (header.idFrom != IDC_LIST) return;
  if (header.code == NM_DBLCLK) return open_options();
  if (header.code != LVN_ITEMCHANGED) return;
  const auto &change = reinterpret_cast<const NMLISTVIEW &>(header);
  if ((change.uNewState ^ change.uOldState) & LVIS_SELECTED) show_selection();
}

void AppsPage::confirm() {
  if (GetFocus() == item(IDC_LIST)) open_options();
}

void AppsPage::on_command(int id, int code) {
  if (id == IDC_LANGUAGE && code == CBN_SELCHANGE) return change_language();
  if (code != BN_CLICKED) return;
  switch (id) {
    case IDC_APP_MEMORY:
      return save_check(id, "per_app_memory");
    case IDC_APP_OPTIONS:
      return open_options();
    case IDC_ADD:
      return add_app();
    case IDC_REMOVE:
      return remove_app();
    case IDC_MORE_APPS:
      all_ = !all_;
      return refresh();
  }
}

void AppsPage::change_language() {
  if (selected_.empty()) return;
  kept_.insert(selected_);
  const auto language = static_cast<AppLanguage>(chosen(IDC_LANGUAGE));
  finish(write_app_language(context_.core, selected_, language));
  refresh();
}

void AppsPage::open_options() {
  if (selected_.empty()) return;
  kept_.insert(selected_);
  AppDialog(context_, selected_).run_modal(dialog_);
  refresh();
}

void AppsPage::add_app() {
  const std::optional<std::wstring> path = pick_file(dialog_, {S_PICK_APP, S_FILTER_APPS});
  if (!path) return;
  selected_ = narrow(lowercase(base_name(*path)));
  kept_.insert(selected_);
  // An app that already has a rule keeps it.
  const std::string rule = context_.core.get(json_path({"apps", selected_}));
  if (rule.empty()) finish(context_.core.set(json_path({"apps", selected_}), "{}"));
  refresh();
}

void AppsPage::remove_app() {
  if (selected_.empty()) return;
  kept_.erase(selected_);
  finish(context_.core.set(json_path({"apps", selected_}), "null"));
  refresh();
}

}  // namespace vkey
