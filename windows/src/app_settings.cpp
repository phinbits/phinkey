// Opens the settings window, which is a program of its own, and answers it.
#include "app.h"
#include "autostart.h"
#include "dialogs.h"
#include "icon_renderer.h"
#include "settings_model.h"
#include "strings.h"

#include <shellapi.h>

namespace vkey {
namespace {
constexpr UINT kLongestRecordingMs = 10000;
constexpr int kLargestPicture = 256;

// Returns what went wrong, or an empty string.
std::wstring show_log(const std::filesystem::path &settings_path) {
  const std::filesystem::path log = log_path(settings_path);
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
      nullptr, L"open", explorer.c_str(), target.c_str(), nullptr, SW_SHOWNORMAL));
  // Values up to 32 are errors.
  return result > 32 ? std::wstring() : error_text(GetLastError());
}
}

std::string App::answer(const Question &question) {
  const std::string &command = question.command;
  if (command == "get") return json_answer(core_.get("[]"));
  if (command == "set") return change(question);
  if (command == "status") return json_answer(status());
  if (command == "import_settings") return import_settings(question.value);
  if (command == "import_macros") {
    const uint32_t count = core_.import_macros(Json::parse(question.value).value_or(Json{}).text);
    settings_changed();
    return json_answer(std::to_string(count));
  }
  if (command == "recording") {
    record_for_window(question.value == "true");
    return json_answer("true");
  }
  if (command == "draw_icon") return draw_for_window(Json::parse(question.value).value_or(Json{}));
  if (command == "show_log") {
    const std::wstring problem = show_log(settings_path_);
    return problem.empty() ? json_answer("true") : json_error(narrow(problem));
  }
  return json_error("Lệnh lạ: " + command + ".");
}

std::string App::status() {
  const ProcessInfo front = foreground_.front();
  const std::wstring name = front.name.empty() ? S_THIS_APP : front.name;
  const std::wstring problem = front.above_us ? fill(S_MENU_BLOCKED, name) : std::wstring();
  std::error_code ignored;
  const bool has_log = std::filesystem::exists(log_path(settings_path_), ignored);
  std::string status = "{\"trusted\":true,\"problem\":" + json_quote(narrow(problem)) +
                       ",\"has_log\":" + (has_log ? "true" : "false");
  if (const std::optional<std::string> tab = settings_.take_request()) {
    status += ",\"tab\":" + json_quote(*tab);
  }
  return status + "}";
}

std::string App::change(const Question &question) {
  // An empty path replaces everything, so a missing one must not pass for it.
  if (question.path.size() <= 2) return json_error("Cửa sổ cài đặt gửi thiếu 'path'.");
  if (question.path == json_path({"start_at_login"})) {
    const std::wstring problem = set_autostart(question.value == "true");
    if (!problem.empty()) return json_error(narrow(problem));
  }
  const std::string problem = core_.set(question.path, question.value);
  if (!problem.empty()) return json_error(problem);
  settings_changed();
  return json_answer("true");
}

std::string App::import_settings(const std::string &settings) {
  if (!is_exported_settings(settings)) return json_error(narrow(S_NOT_SETTINGS));
  const std::string problem = core_.set("", settings);
  if (!problem.empty()) return json_error(problem);
  settings_changed();
  const std::wstring autostart = set_autostart(read_flag(core_, "start_at_login"));
  return autostart.empty() ? json_answer("true") : json_error(narrow(autostart));
}

std::string App::draw_for_window(const Json &request) {
  const Json *style = request.find("style");
  const Json *light = request.find("light");
  const Json *size = request.find("size");
  if (!style || !size || size->number < 1 || size->number > kLargestPicture) {
    return json_error(narrow(S_ICON_FAILED));
  }
  const int side = static_cast<int>(size->number);
  const DrawnPixels drawn = draw_pixels({icon_of(*style), side, light && light->flag});
  if (!drawn.problem.empty()) return json_error(narrow(drawn.problem));
  const std::string length = std::to_string(side);
  return json_answer("{\"width\":" + length + ",\"height\":" + length + ",\"rgba\":\"" +
                     drawn.rgba + "\"}");
}

void App::show_settings(const std::string &tab) {
  if (const std::wstring problem = settings_.show(tab); !problem.empty()) {
    show_problem(nullptr, fill(S_WINDOW_FAILED, problem));
  }
}

void App::record_for_window(bool recording) {
  router_.set_paused(recording);
  if (recording) {
    SetTimer(window_, kRecordingTimer, kLongestRecordingMs, nullptr);
  } else {
    KillTimer(window_, kRecordingTimer);
  }
}

}  // namespace vkey
