// Looking for a newer version and installing it, on threads of their own so that nothing waits.
#include "app.h"
#include "dialogs.h"
#include "edition.h"
#include "explorer.h"
#include "process_info.h"
#include "settings_model.h"
#include "single_instance.h"
#include "strings.h"
#include "update_windows.h"

#include <thread>

namespace vkey {
namespace {

constexpr UINT kRestartPollMs = 500;
// A new program that is still running after this has started: it waits for us to quit.
constexpr DWORD kStartedMs = 2000;

// The release's name for this program, whatever the user named the file.
constexpr const char *kReleaseFile = kHasWindow ? "PhinKey.exe" : "PhinKeyLite.exe";

// --replace makes it wait until we have quit. It runs as administrator when we do.
bool start_program(const std::filesystem::path &program, Handle &successor) {
  std::wstring command = L"\"" + program.wstring() + L"\" --replace";
  STARTUPINFOW start{};
  start.cb = sizeof start;
  PROCESS_INFORMATION process{};
  if (!CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                      &start, &process)) {
    return false;
  }
  const Handle thread(process.hThread);
  Handle started(process.hProcess);
  if (WaitForSingleObject(started.get(), kStartedMs) != WAIT_TIMEOUT) return false;
  successor = std::move(started);
  return true;
}

}  // namespace

// Shared with the thread that swaps, which may outlive the App.
struct Swap {
  SwapGate gate;
  // The new program, running and waiting for us to quit. Written under the gate's lock.
  Handle successor;
};

std::shared_ptr<Swap> make_swap() { return std::make_shared<Swap>(); }

void App::look_for_update(bool asked) {
  if (!updates_.begin_check(Date::clock::now(), asked)) return;
  std::thread([window = window_] {
    auto result = std::make_unique<CheckResult>(
        check_for_update(windows_update_ports(), APP_VERSION, kReleaseFile));
    if (PostMessageW(window, kUpdateChecked, 0, reinterpret_cast<LPARAM>(result.get()))) {
      (void)result.release();
    }
  }).detach();
}

void App::look_if_due() {
  if (updates_.is_due(Date::clock::now(), read_flag(core_, "check_updates"))) look_for_update(false);
}

void App::update_checked(LPARAM data) {
  const std::unique_ptr<CheckResult> result(reinterpret_cast<CheckResult *>(data));
  if (!result->problem.empty()) log_.write("update check failed: " + result->problem);
  updates_.checked(*result, Date::clock::now());
  refresh_tray();
  const UpdateState state = updates_.state();
  // An install that began meanwhile says its own.
  const bool answers = state != UpdateState::Installing && state != UpdateState::Ready;
  if (!kHasWindow && updates_.asked() && answers) teller_.tell();
}

void App::install_offer() {
  if (!updates_.begin_install()) return;
  save();
  std::thread([window = window_, swap = swap_, program = own_path()] {
    auto install = std::make_unique<Install>(prepare_update(
        windows_update_ports(), swap->gate, {APP_VERSION, kReleaseFile, program}));
    if (PostMessageW(window, kUpdatePrepared, 0, reinterpret_cast<LPARAM>(install.get()))) {
      (void)install.release();
    }
  }).detach();
}

void App::update_prepared(LPARAM data) {
  const std::unique_ptr<Install> install(reinterpret_cast<Install *>(data));
  if (!install->problem.empty()) log_.write("update failed: " + install->problem);
  updates_.installed(install->result, install->offer, Date::clock::now());
  refresh_tray();
  if (install->result == Installed::Stranded) {
    return show_problem(nullptr, fill(S_STRANDED, kept_program(own_path()).filename().wstring()));
  }
  if (install->result == Installed::Done) {
    fresh_ = install->fresh;
    handover_.begin(GetTickCount64());
    router_.forget_input();
    // PhinKeyLite.exe asks below, and a no there means that nothing is swapped by itself.
    if (kHasWindow) SetTimer(window_, kRestartTimer, kRestartPollMs, nullptr);
  }
  if (!kHasWindow) teller_.tell();
}

void App::restart_update() {
  if (updates_.state() != UpdateState::Ready) return;
  KillTimer(window_, kRestartTimer);
  handover_.ask();
  hand_over();
}

// Unless the user asked, nothing of the running program is touched before a pause, and we quit only
// in one.
void App::hand_over() {
  const bool input = router_.input_seen();
  router_.forget_input();
  switch (handover_.tick(GetTickCount64(), input, is_busy())) {
    case Handover::Step::Wait:
      SetTimer(window_, kRestartTimer, kRestartPollMs, nullptr);
      return;
    case Handover::Step::Swap:
      return swap_program();
    case Handover::Step::Quit:
      if (handover_.asked()) AskedRestart::set();
      restarting_ = true;
      DestroyWindow(window_);
  }
}

void App::swap_program() {
  const Replacement replacement{own_path(), fresh_, updates_.offer().sha256};
  std::thread([window = window_, swap = swap_, replacement] {
    auto problem = std::make_unique<std::string>(
        apply_update(windows_update_ports(), swap->gate, replacement,
                     [&](const std::filesystem::path &path) {
                       return start_program(path, swap->successor);
                     }));
    if (PostMessageW(window, kUpdateSwapped, 0, reinterpret_cast<LPARAM>(problem.get()))) {
      (void)problem.release();
    }
  }).detach();
}

// Typing went on while the new program was watched, so we look for a pause once more.
void App::update_swapped(LPARAM data) {
  const std::unique_ptr<std::string> problem(reinterpret_cast<std::string *>(data));
  if (!problem->empty()) {
    log_.write("update failed: " + *problem);
    // A click during the swap may have set it again.
    KillTimer(window_, kRestartTimer);
    updates_.installed(Installed::Failed, {}, Date::clock::now());
    if (!kHasWindow) {
      teller_.tell();
    } else if (handover_.asked()) {
      // The menu that was chosen from is gone: the window says what happened.
      show_settings("system");
    }
    return;
  }
  handover_.swapped(GetTickCount64());
  hand_over();
}

bool App::is_busy() const { return menu_open_ || settings_.is_open() || shows_window(); }

MenuState App::update_menu_state() const {
  MenuState state;
  state.update = updates_.state();
  state.new_version = updates_.offer().version;
  state.version = APP_VERSION;
  return state;
}

UpdateTeller::Ports App::teller_ports() {
  return {[this] { return update_box_now(); }, [this] { return menu_open_ || !tray_; },
          [this](const UpdateBox &box) { return ask(box); },
          [this](UpdateAction action) { act_on_update(action); }};
}

std::optional<UpdateBox> App::update_box_now() const {
  // A restart that was asked for is under way: nothing is left to ask.
  if (updates_.state() == UpdateState::Ready && handover_.asked()) return std::nullopt;
  return update_box(update_menu_state());
}

// OK and Cancel, as their buttons have no letter that typing could press. Cancel is the default, as
// a box that comes after a download may meet someone typing.
bool App::ask(const UpdateBox &box) {
  const UINT kind = box.yes == UpdateAction::None
                        ? MB_OK | MB_ICONINFORMATION
                        : MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2;
  return MessageBoxW(nullptr, box.text.c_str(), S_APP, kind | MB_SETFOREGROUND) == IDOK;
}

void App::act_on_update(UpdateAction action) {
  // Quit may have been chosen while the box waited.
  if (!tray_) return;
  switch (action) {
    case UpdateAction::None:
      return;
    case UpdateAction::Install:
      return install_offer();
    case UpdateAction::Restart:
      return restart_update();
    case UpdateAction::OpenReleases:
      return open_releases();
  }
}

// Waits out a swap under way and lets no other start. A new program that is already waiting for us
// must not take our place when the user quit for some other reason than the update.
void App::end_swaps() {
  swap_->gate.close(windows_update_ports());
  if (!restarting_ && swap_->successor) TerminateProcess(swap_->successor.get(), 0);
}

void App::open_releases() {
  const std::wstring problem = open_file(widen(kReleases) + L"/latest");
  if (!problem.empty()) show_problem(nullptr, problem);
}

}  // namespace vkey
