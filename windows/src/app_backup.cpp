// Settings written to a file of the user's choice and read back from one.
#include "app.h"
#include "dialogs.h"
#include "files.h"
#include "settings_model.h"
#include "strings.h"

namespace vkey {

void App::export_settings() {
  std::wstring failed;
  const auto path = pick_settings_file(PickFor::Export, failed);
  if (!failed.empty()) return show_problem(nullptr, fill(S_DIALOG_FAILED, failed));
  if (!path) return;
  const std::string problem =
      take(vk_write(narrow(path->wstring()).c_str(), core_.get("[]").c_str()));
  if (!problem.empty()) show_problem(nullptr, fill(S_EXPORT_FAILED, widen(problem)));
}

void App::replace_settings() {
  std::wstring failed;
  const auto path = pick_settings_file(PickFor::Import, failed);
  if (!failed.empty()) return show_problem(nullptr, fill(S_DIALOG_FAILED, failed));
  if (!path) return;
  std::string content;
  if (const DWORD error = read_file(*path, content); error != ERROR_SUCCESS) {
    return show_problem(nullptr, fill(S_READ_FAILED, error_text(error)));
  }
  if (content.starts_with("\xEF\xBB\xBF")) content.erase(0, 3);
  if (!is_exported_settings(content)) return show_problem(nullptr, S_NOT_SETTINGS);
  const int answer = MessageBoxW(nullptr, S_IMPORT_CONFIRM, S_APP,
                                 MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 | MB_SETFOREGROUND);
  if (answer != IDYES) return;
  bool skipped = false;
  const std::string problem = import_settings(content, skipped);
  if (!problem.empty()) return show_problem(nullptr, widen(problem));
  if (skipped) MessageBoxW(nullptr, S_IMPORT_SKIPPED, S_APP, MB_ICONINFORMATION | MB_SETFOREGROUND);
}

}  // namespace vkey
