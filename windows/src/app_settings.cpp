// Answers the settings window that is a program of its own.
#include "app.h"
#include "autostart.h"
#include "strings.h"

namespace vkey {
namespace {
constexpr UINT kLongestRecordingMs = 10000;
}

std::string App::answer(const Question &question) {
  if (question.command == "get") return json_answer(core_.get("[]"));
  if (question.command == "set") return change(question);
  if (question.command == "recording") {
    record_for_window(question.value == "true");
    return json_answer("true");
  }
  if (question.command == "status") {
    const ProcessInfo front = foreground_.front();
    const std::wstring name = front.name.empty() ? S_THIS_APP : front.name;
    const std::wstring problem = front.above_us ? fill(S_MENU_BLOCKED, name) : std::wstring();
    return json_answer("{\"trusted\":true,\"problem\":" + json_quote(narrow(problem)) + "}");
  }
  return json_error("Lệnh lạ: " + question.command + ".");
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
  settings_.refresh();
  return json_answer("true");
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
