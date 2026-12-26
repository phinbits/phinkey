#include "settings_backup.h"

#include "dialogs.h"
#include "settings_model.h"
#include "strings.h"
#include "text_file.h"

namespace vkey {

void export_settings(HWND owner, const Core &core) {
  const std::optional<std::wstring> path =
      pick_save_file(owner, {S_PICK_EXPORT, S_FILTER_SETTINGS}, S_EXPORT_NAME);
  if (!path) return;
  const std::string problem = take(vk_write(narrow(*path).c_str(), core.get("").c_str()));
  if (!problem.empty()) show_problem(owner, fill(S_EXPORT_FAILED, widen(problem)));
}

bool import_settings(HWND owner, Core &core) {
  const std::optional<std::wstring> path =
      pick_file(owner, {S_PICK_IMPORT, S_FILTER_SETTINGS});
  if (!path) return false;
  const FileText file = read_text_file(*path);
  if (!file.problem.empty() || !is_exported_settings(file.utf8)) {
    show_problem(owner, file.problem.empty() ? S_NOT_SETTINGS : file.problem);
    return false;
  }
  if (!confirm(owner, S_CONFIRM_IMPORT)) return false;
  const std::string problem = core.set("", file.utf8);
  if (!problem.empty()) show_problem(owner, fill(S_NOT_SAVED, widen(problem)));
  return problem.empty();
}

}  // namespace vkey
