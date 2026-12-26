#include "macro_search.h"
#include "resource.h"
#include "settings_dialogs.h"
#include "strings.h"

namespace vkey {
namespace {

std::string replace_all(std::string text, std::string_view from, std::string_view to) {
  for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) {
    text.replace(at, from.size(), to);
  }
  return text;
}

// Windows edit fields end lines with \r\n; the settings use \n on every system.
std::string to_field(const std::string &text) {
  return replace_all(replace_all(text, "\r\n", "\n"), "\n", "\r\n");
}
std::string from_field(const std::string &text) { return replace_all(text, "\r\n", "\n"); }

}  // namespace

int MacroDialog::template_id() const { return IDD_MACRO; }

void MacroDialog::init() {
  SetWindowTextW(dialog_, original_.key.empty() ? S_ADD_MACRO_TITLE : S_EDIT_MACRO_TITLE);
  // The default limit of 30,000 characters would cut longer text without a word.
  SendDlgItemMessageW(dialog_, IDC_TEXT, EM_SETLIMITTEXT, 0, 0);
  set_text(IDC_SHORTHAND, original_.key);
  set_text(IDC_TEXT, to_field(original_.text));
}

void MacroDialog::on_command(int id, int) {
  if (id == IDOK) return save();
  if (id == IDCANCEL) EndDialog(dialog_, id);
}

void MacroDialog::save() {
  const Macro macro{text(IDC_SHORTHAND), from_field(text(IDC_TEXT))};
  switch (check_macro_name(macro.key, original_.key, read_macros(context_.core))) {
    case NameProblem::Invalid:
      return refuse(IDC_SHORTHAND, S_BAD_SHORTHAND);
    case NameProblem::Taken:
      return refuse(IDC_SHORTHAND, fill(S_TAKEN_SHORTHAND, widen(macro.key)));
    case NameProblem::None:
      break;
  }
  if (macro.text.empty()) return refuse(IDC_TEXT, S_EMPTY_MACRO);
  write(macro);
}

void MacroDialog::refuse(int field, const std::wstring &problem) {
  set_note(IDC_NOTE, problem);
  SendMessageW(dialog_, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(item(field)), TRUE);
}

void MacroDialog::write(const Macro &macro) {
  Core &core = context_.core;
  std::string problem = core.set(json_path({"macros", macro.key}), json_quote(macro.text));
  const bool renamed = !original_.key.empty() && original_.key != macro.key;
  if (problem.empty() && renamed) problem = core.set(json_path({"macros", original_.key}), "null");
  finish(problem);
  if (!problem.empty()) return;
  saved_ = macro.key;
  EndDialog(dialog_, IDOK);
}

}  // namespace vkey
