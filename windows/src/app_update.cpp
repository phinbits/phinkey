// Looking for a newer version and installing it, on threads of their own so that nothing waits.
#include "app.h"
#include "dialogs.h"
#include "edition.h"
#include "explorer.h"
#include "process_info.h"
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
  if (asked) note_asked();
  if (!updates_.begin_check(Date::clock::now(), asked)) return;
  std::thread([window = window_] {
    auto result = std::make_unique<CheckResult>(
        check_for_update(windows_update_ports(), APP_VERSION, kReleaseFile));
    if (PostMessageW(window, kUpdateChecked, 0, reinterpret_cast<LPARAM>(result.get()))) {
      (void)result.release();
    }
  }).detach();
}

void App::update_checked(LPARAM data) {
  const std::unique_ptr<CheckResult> result(reinterpret_cast<CheckResult *>(data));
  if (!result->problem.empty()) log_.write("update check failed: " + result->problem);
  updates_.checked(*result, Date::clock::now());
  const UpdateState state = updates_.state();
  if (state != UpdateState::Installing && state != UpdateState::Ready) {
    show_menu_again(updates_.asked());
  }
}

void App::note_asked() {
  asked_at_ = GetTickCount64();
  router_.forget_input();
}

void App::show_menu_again(bool asked) {
  // The hooks hear nothing of a program above us, so there we can't tell.
  const bool input = router_.input_seen() || foreground_.front().above_us;
  if (!opens_menu_again(asked, GetTickCount64() - asked_at_, input)) return;
  // Without the foreground the menu would not close on a click elsewhere.
  if (!menu_open_ && SetForegroundWindow(window_)) open_menu(menu_at_);
}

void App::install_offer() {
  if (!updates_.begin_install()) return;
  note_asked();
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
  switch (install->result) {
    case Installed::Done:
      fresh_ = install->fresh;
      handover_.begin(GetTickCount64());
      router_.forget_input();
      SetTimer(window_, kRestartTimer, kRestartPollMs, nullptr);
      return;
    case Installed::NotWritable:
      return open_releases();
    case Installed::Stranded:
      return show_problem(
          nullptr, fill(S_STRANDED, kept_program(own_path()).filename().wstring()));
    case Installed::Failed:
    case Installed::NothingNewer:
      return show_menu_again(true);
  }
}

// Nothing of the running program is touched before a pause, and we quit only in one.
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
    updates_.installed(Installed::Failed, {}, Date::clock::now());
    return;
  }
  handover_.swapped(GetTickCount64());
  hand_over();
}

bool App::is_busy() const { return menu_open_ || settings_.is_open() || shows_window(); }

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
