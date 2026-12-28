// The macro table as a file, for the edition without the settings window.
#include "app.h"
#include "dialogs.h"
#include "explorer.h"
#include "files.h"
#include "strings.h"

namespace vkey {
namespace {
constexpr UINT kBusyRetryMs = 500;

std::filesystem::path macro_path(const std::filesystem::path &settings_path) {
  return std::filesystem::path(settings_path).replace_filename(L"go-tat.txt");
}

// Holds the content of the macro file that the settings last took or gave.
std::filesystem::path taken_path(const std::filesystem::path &settings_path) {
  return macro_path(settings_path).replace_extension(L".taken");
}
}  // namespace

void App::open_macro_file() {
  const std::filesystem::path path = macro_path(settings_path_);
  std::string content;
  const DWORD error = read_file(path, content);
  // A program still writing it has edits of its own there, so it is only opened.
  if (error == ERROR_SUCCESS || error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
    std::optional<std::string> existing;
    if (error == ERROR_SUCCESS) {
      macro_file_.retry();
      take_macros(content);
      existing = std::move(content);
    }
    if (!write_macro_file(existing)) return;
  } else if (error != ERROR_SHARING_VIOLATION) {
    return show_problem(nullptr, fill(S_MACRO_FILE_FAILED, error_text(error)));
  }
  watch_macro_file();
  if (const std::wstring problem = open_file(path); !problem.empty()) {
    show_problem(nullptr, fill(S_MACRO_FILE_FAILED, problem));
  }
}

bool App::write_macro_file(const std::optional<std::string> &existing) {
  const std::optional<std::string> text = macro_file_.next(core_, existing);
  if (!text) return true;
  const std::string path = narrow(macro_path(settings_path_).wstring());
  const std::string problem = take(vk_write(path.c_str(), text->c_str()));
  if (!problem.empty()) {
    show_problem(nullptr, fill(S_MACRO_FILE_FAILED, widen(problem)));
    return false;
  }
  macro_file_.wrote(*text);
  remember_macro_file(*text);
  return true;
}

// So that the next start can tell an edit from what the settings have. They are saved first: the
// other way round, an edit lost with them would look taken.
void App::remember_macro_file(const std::string &content) {
  save();
  if (!reported_save_problem_.empty()) return;
  const std::string path = narrow(taken_path(settings_path_).wstring());
  const std::string problem = take(vk_write(path.c_str(), content.c_str()));
  if (!problem.empty()) log_.write("macro file not remembered: " + problem);
}

// At start: the file may have been edited while we weren't running.
void App::resume_macro_file() {
  std::error_code ignored;
  if (!std::filesystem::exists(macro_path(settings_path_), ignored)) return;
  std::string taken;
  const DWORD error = read_file(taken_path(settings_path_), taken);
  if (error == ERROR_SUCCESS) {
    macro_file_.resume(taken);
  } else {
    // Without it nothing is replaced: the file's macros are added to the table.
    log_.write("macro file not known, error " + std::to_string(error));
  }
  load_macro_file();
  watch_macro_file();
}

void App::watch_macro_file() {
  const DWORD error = macro_watcher_.watch(
      macro_path(settings_path_),
      {[this] { PostMessageW(window_, kMacroFileChanged, 0, 0); },
       [this](DWORD ended) { PostMessageW(window_, kMacroWatchEnded, ended, 0); }});
  if (error != ERROR_SUCCESS) macro_watch_ended(error);
}

void App::macro_watch_ended(DWORD error) {
  tray_->notify(fill(S_MACRO_WATCH_ENDED, error_text(error)));
}

void App::load_macro_file() {
  std::string content;
  const DWORD error = read_file(macro_path(settings_path_), content);
  if (error == ERROR_SUCCESS) return take_macros(content);
  // Between an editor's delete and rename there is no file; the rename is told of too.
  if (error == ERROR_FILE_NOT_FOUND) return;
  if (error == ERROR_SHARING_VIOLATION) {
    SetTimer(window_, kMacroTimer, kBusyRetryMs, nullptr);
    return;
  }
  tray_->notify(fill(S_MACRO_FILE_FAILED, error_text(error)));
}

void App::take_macros(const std::string &content) {
  const MacroFile::Result result = macro_file_.load(core_, content);
  switch (result.load) {
    case MacroFile::Load::Unchanged:
      return;
    case MacroFile::Load::Loaded:
    case MacroFile::Load::Merged:
      log_.write("macro file loaded");
      settings_changed();
      remember_macro_file(content);
      if (result.load == MacroFile::Load::Merged) tray_->notify(S_MACRO_MERGED);
      return;
    case MacroFile::Load::Blank:
      return tray_->notify(S_MACRO_BLANK);
    case MacroFile::Load::BadLine:
      return tray_->notify(fill(S_MACRO_BAD_LINE, std::to_wstring(result.line)));
  }
}

}  // namespace vkey
