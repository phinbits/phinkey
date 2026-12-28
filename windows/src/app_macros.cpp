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
  return true;
}

// At start: what was saved while we weren't running is newer than the settings.
void App::resume_macro_file() {
  const std::filesystem::path path = macro_path(settings_path_);
  std::error_code missing;
  const auto saved = std::filesystem::last_write_time(path, missing);
  if (missing) return;
  std::error_code no_settings;
  const auto settings = std::filesystem::last_write_time(settings_path_, no_settings);
  std::string content;
  if (!no_settings && saved <= settings && read_file(path, content) == ERROR_SUCCESS) {
    macro_file_.stale(content);
  } else {
    load_macro_file();
  }
  watch_macro_file();
}

void App::watch_macro_file() {
  const DWORD error = macro_watcher_.watch(
      macro_path(settings_path_),
      {[this] { PostMessageW(window_, kMacroFileChanged, 0, 0); },
       [this](DWORD ended) { log_.write("macro file watch ended, error " + std::to_string(ended)); }});
  if (error != ERROR_SUCCESS) tray_->notify(fill(S_MACRO_FILE_FAILED, error_text(error)));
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
      log_.write("macro file loaded");
      return settings_changed();
    case MacroFile::Load::Blank:
      return tray_->notify(S_MACRO_BLANK);
    case MacroFile::Load::BadLine:
      return tray_->notify(fill(S_MACRO_BAD_LINE, std::to_wstring(result.line)));
  }
}

}  // namespace vkey
