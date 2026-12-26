#include "app_choices.h"
#include "resource.h"
#include "settings_dialogs.h"
#include "strings.h"

#include <commctrl.h>

#include <utility>

namespace vkey {
namespace {

constexpr int kMaxDelayMs = 100;  // the core refuses more
constexpr const char *kMethods[] = {"", "vni", "telex"};
constexpr const wchar_t *kMethodNames[] = {S_METHOD_DEFAULT, S_MENU_VNI, S_MENU_TELEX};

size_t method_index(const std::string &method) {
  if (method == "vni") return 1;
  return method == "telex" ? 2 : 0;
}

}  // namespace

int AppDialog::template_id() const { return IDD_APP; }

void AppDialog::init() {
  SetWindowTextW(dialog_, widen(app_).c_str());
  add_choices(IDC_APP_METHOD, kMethodNames);
  add_choices(IDC_OUTPUT, kOutputNames);
  SendMessageW(item(IDC_DELAY_SPIN), UDM_SETRANGE32, 0, kMaxDelayMs);
  show_rule();
}

void AppDialog::show_rule() {
  const bool was_filling = std::exchange(filling_, true);
  const AppRule app = read_app(context_.core, app_);
  const bool capitals = read_flag(context_.core, "auto_capital");
  EnableWindow(item(IDC_NO_CAPITALS), capitals);
  set_visible(IDC_NO_CAPITALS_NOTE, !capitals);
  choose(IDC_APP_METHOD, method_index(app.method));
  check(IDC_NO_CAPITALS, app.no_capitals);
  choose(IDC_OUTPUT, output_index(app.output));
  set_text(IDC_DELAY, std::to_string(app.delay_ms));
  filling_ = was_filling;
}

void AppDialog::on_command(int id, int code) {
  if (id == IDOK || id == IDCANCEL) {
    EndDialog(dialog_, id);
    return;
  }
  const bool picked = code == CBN_SELCHANGE && (id == IDC_APP_METHOD || id == IDC_OUTPUT);
  const bool typed = code == EN_CHANGE && id == IDC_DELAY;
  const bool clicked = code == BN_CLICKED && id == IDC_NO_CAPITALS;
  if (picked || typed || clicked) change_rule(id);
}

void AppDialog::change_rule(int id) {
  Core &core = context_.core;
  std::string problem;
  if (id == IDC_OUTPUT) {
    problem = core.set(json_path({"apps", app_, "output"}), json_quote(kOutputs[chosen(id)]));
  } else if (id == IDC_APP_METHOD) {
    // Null removes the key, which leaves the app on the method of the settings.
    const size_t method = chosen(id);
    problem = core.set(json_path({"apps", app_, "method"}),
                       method ? json_quote(kMethods[method]) : "null");
  } else if (id == IDC_NO_CAPITALS) {
    problem =
        core.set(json_path({"apps", app_, "no_capitals"}), checked(id) ? "true" : "false");
  } else {
    // An empty field is one being typed into, and counts as no pause.
    problem = core.set(json_path({"apps", app_, "delay_ms"}),
                       std::to_string(GetDlgItemInt(dialog_, id, nullptr, FALSE)));
  }
  finish(problem);
  // Filled again only after a failure, so that the field being typed into keeps its caret.
  if (!problem.empty()) show_rule();
}

}  // namespace vkey
