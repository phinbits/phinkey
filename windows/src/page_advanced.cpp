#include "autostart.h"
#include "debug_log.h"
#include "dialogs.h"
#include "pages.h"
#include "resource.h"
#include "settings_backup.h"
#include "strings.h"

#include <utility>

#include <shellapi.h>

namespace vkey {
namespace {

constexpr const wchar_t *kStartNames[] = {S_VIETNAMESE, S_ENGLISH};
constexpr Shortcut kShortcuts[] = {
    {IDC_SECOND_KEY, IDC_SECOND_CLEAR, "switch_hotkey_2", false},
};

}  // namespace

int AdvancedPage::template_id() const { return IDD_ADVANCED; }

void AdvancedPage::init() {
  add_choices(IDC_START_LANGUAGE, kStartNames);
  attach_shortcuts(kShortcuts);
  set_note(IDC_FILE_LOCATION, fill(S_FILE_LOCATION, context_.settings_path));
  show_settings();
}

void AdvancedPage::refresh() {
  const bool was_filling = std::exchange(filling_, true);
  show_settings();
  filling_ = was_filling;
}

void AdvancedPage::show_settings() {
  const Core &core = context_.core;
  choose(IDC_START_LANGUAGE, read_flag(core, "start_vietnamese") ? 0 : 1);
  check(IDC_MODERN, read_flag(core, "modern_tone"));
  check(IDC_CLASSIC, !read_flag(core, "modern_tone"));
  check(IDC_TELEX_W, read_flag(core, "telex_w"));
  check(IDC_TELEX_BRACKETS, read_flag(core, "telex_brackets"));
  const bool telex = telex_used(core);
  for (const int id : {IDC_TELEX_TITLE, IDC_TELEX_NOTE, IDC_TELEX_W, IDC_TELEX_BRACKETS}) {
    set_visible(id, telex);
  }
  check(IDC_DEBUG_LOG, read_flag(core, "debug_log"));
  show_log_button();
}

void AdvancedPage::show_log_button() {
  std::error_code ignored;
  EnableWindow(item(IDC_SHOW_LOG),
               checked(IDC_DEBUG_LOG) ||
                   std::filesystem::exists(log_path(context_.settings_path), ignored));
}

void AdvancedPage::on_command(int id, int code) {
  if (id == IDC_START_LANGUAGE && code == CBN_SELCHANGE) {
    return finish(write_flag(context_.core, "start_vietnamese", chosen(id) == 0));
  }
  if (code != BN_CLICKED) return;
  switch (id) {
    case IDC_MODERN:
    case IDC_CLASSIC:
      return finish(write_flag(context_.core, "modern_tone", id == IDC_MODERN));
    case IDC_TELEX_W:
      return save_check(id, "telex_w");
    case IDC_TELEX_BRACKETS:
      return save_check(id, "telex_brackets");
    case IDC_DEBUG_LOG:
      save_check(id, "debug_log");
      return show_log_button();
    case IDC_SHOW_LOG:
      return show_log();
    case IDC_EXPORT:
      return export_settings(dialog_, context_.core);
    case IDC_IMPORT:
      return import_all();
  }
  on_shortcut(kShortcuts, id);
}

void AdvancedPage::show_log() {
  const std::filesystem::path log = log_path(context_.settings_path);
  std::error_code ignored;
  // Nothing is written until something happens, so until then only the folder can be shown.
  const std::wstring target = std::filesystem::exists(log, ignored)
                                  ? L"/select,\"" + log.wstring() + L"\""
                                  : L"\"" + log.parent_path().wstring() + L"\"";
  // By its full path: a program of the same name beside ours must not run instead.
  wchar_t windows[MAX_PATH] = {};
  GetWindowsDirectoryW(windows, MAX_PATH);
  const std::wstring explorer = std::wstring(windows) + L"\\explorer.exe";
  const auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(
      dialog_, L"open", explorer.c_str(), target.c_str(), nullptr, SW_SHOWNORMAL));
  // Values up to 32 are errors.
  if (result <= 32) show_problem(dialog_, error_text(GetLastError()));
}

void AdvancedPage::import_all() {
  if (!import_settings(dialog_, context_.core)) return;
  context_.changed();
  refresh();
  show_shortcuts(kShortcuts);
  const std::wstring problem = set_autostart(read_flag(context_.core, "start_at_login"));
  if (!problem.empty()) show_problem(dialog_, problem);
}

}  // namespace vkey
