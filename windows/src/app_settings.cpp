// Opens the settings window, which is our own program run a second time, and answers it.
#include "app.h"
#include "autostart.h"
#include "dialogs.h"
#include "explorer.h"
#include "icon_renderer.h"
#include "settings_model.h"
#include "strings.h"

namespace vkey {
namespace {
constexpr UINT kLongestRecordingMs = 10000;
constexpr int kLargestPicture = 256;

std::string json_done(const std::string &problem) {
  return problem.empty() ? json_answer("true") : json_error(problem);
}

}  // namespace

std::string App::answer(const Question &question) {
  const std::string &command = question.command;
  if (command == "get") return json_answer(core_.get("[]"));
  if (command == "set") {
    // An empty path replaces everything, so a missing one must not pass for it.
    if (question.path.size() <= 2) return json_error("Cửa sổ cài đặt gửi thiếu 'path'.");
    return json_done(write_setting({question.path, question.value}));
  }
  if (command == "status") return json_answer(status());
  if (command == "import_settings") {
    if (!is_exported_settings(question.value)) return json_error(narrow(S_NOT_SETTINGS));
    bool skipped = false;
    const std::string problem = import_settings(question.value, skipped);
    if (!problem.empty()) return json_error(problem);
    return json_answer(skipped ? "{\"skipped\":true}" : "{\"skipped\":false}");
  }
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
  if (command == "show_log") return json_done(narrow(show_log(settings_path_)));
  if (command == "check_update") {
    look_for_update(true);
    return json_answer("true");
  }
  if (command == "install_update") {
    install_offer();
    return json_answer("true");
  }
  if (command == "restart_update" || command == "open_releases") {
    PostMessageW(window_, command == "open_releases" ? kReleasesAsked : kRestartAsked, 0, 0);
    return json_answer("true");
  }
  return json_error("Lệnh lạ: " + command + ".");
}

std::string App::status() {
  const ProcessInfo front = foreground_.front();
  const std::wstring name = front.name.empty() ? S_THIS_APP : front.name;
  const std::wstring problem = front.above_us ? fill(S_MENU_BLOCKED, name) : std::wstring();
  std::string status = "{\"trusted\":true,\"problem\":" + json_quote(narrow(problem)) +
                       ",\"has_log\":" + (has_log(settings_path_) ? "true" : "false") +
                       ",\"version\":" + json_quote(APP_VERSION);
  updates_.expire(Date::clock::now());
  if (updates_.state() != UpdateState::Off) {
    status += ",\"can_update\":true,\"update\":" + update_json(updates_);
  }
  if (const std::optional<std::string> tab = settings_.take_request()) {
    status += ",\"tab\":" + json_quote(*tab);
  }
  return status + "}";
}

std::string App::write_setting(const Change &change) {
  if (change.path == json_path({"start_at_login"})) {
    const std::wstring problem = set_autostart(change.value == "true");
    if (!problem.empty()) return narrow(problem);
  }
  const std::string problem = core_.set(change.path, change.value);
  if (problem.empty()) settings_changed();
  return problem;
}

std::string App::import_settings(const std::string &settings, bool &skipped) {
  const std::string problem = core_.import_settings(settings, skipped);
  if (!problem.empty()) return problem;
  settings_changed();
  return narrow(set_autostart(read_flag(core_, "start_at_login")));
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

void App::show_settings(const std::string &tab, StartWindow how) {
  if (const std::wstring problem = settings_.show(tab, how); !problem.empty()) {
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
