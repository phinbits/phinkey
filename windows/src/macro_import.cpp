#include "macro_import.h"

#include "dialogs.h"
#include "strings.h"
#include "text_file.h"

#include <optional>

namespace vkey {
bool import_macros(HWND owner, Core &core) {
  const std::optional<std::wstring> path = pick_file(owner, {S_PICK_MACROS, S_FILTER_MACROS});
  if (!path) return false;
  const FileText file = read_text_file(*path);
  if (!file.problem.empty()) {
    show_problem(owner, file.problem);
    return false;
  }
  const uint32_t count = core.import_macros(file.utf8);
  if (count == 0) {
    show_problem(owner, S_NO_MACROS);
    return false;
  }
  show_message(owner, fill(S_IMPORTED, std::to_wstring(count)));
  return true;
}

}  // namespace vkey
