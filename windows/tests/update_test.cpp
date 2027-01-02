#include "check.h"
#include "strings.h"
#include "temp_settings.h"
#include "tray_model.h"
#include "update_flow.h"
#include "update_teller.h"
#include "wide_text.h"

#include <chrono>
#include <fstream>
#include <future>
#include <map>
#include <utility>

using namespace vkey;

namespace {

namespace fs = std::filesystem;

const std::string kBase = kReleases;
const std::string kList = kBase + "/latest/download/update.txt";
const std::string kFile = "PhinKey.exe";
const std::string kNewProgram = "new program";
// A stand-in: the flow only compares it.
const std::string kHash(64, 'a');

std::string list_of(const std::string &app, const std::string &version) {
  return "phinbits-update 1\napp " + app + "\nversion " + version + "\nfile " + kFile + " " +
         std::to_string(kNewProgram.size()) + " " + kHash + "\n";
}

// GitHub, with a signature that is good when it says so.
struct Release {
  std::map<std::string, std::string> files;
  std::string hash = kHash;
  int downloads = 0;
  // Which moves and saves fail, counted from 1.
  std::function<bool(int)> save_fails = [](int) { return false; };
  int saves = 0;
  std::function<bool(int)> fails = [](int) { return false; };
  int moves = 0;
  int pauses = 0;

  explicit Release(const std::string &version = "0.3.0", const std::string &app = "phinkey") {
    files[kList] = list_of(app, version);
    files[kList + ".sig"] = "good";
    files[kBase + "/download/v" + version + "/" + kFile] = kNewProgram;
  }

  UpdatePorts ports() {
    return {[this](const std::vector<std::string> &urls, uint64_t limit,
                   std::string &why) -> std::optional<std::vector<std::string>> {
              std::vector<std::string> got;
              for (const std::string &url : urls) {
                downloads += url.find("/download/v") != std::string::npos;
                const auto found = files.find(url);
                if (found == files.end() || found->second.size() > limit) {
                  why = "not there";
                  return {};
                }
                got.push_back(found->second);
              }
              return got;
            },
            [](const std::string &, const std::string &signature) { return signature == "good"; },
            // A stand-in: the offered hash for the released program, another for anything else.
            [this](const std::string &bytes) { return bytes == kNewProgram ? hash : "other"; },
            [this](const fs::path &path, const std::string &bytes) {
              if (save_fails(++saves)) return false;
              std::ofstream file(path, std::ios::binary | std::ios::trunc);
              file << bytes;
              file.close();
              return !file.fail();
            },
            [this](const fs::path &from, const fs::path &to) {
              if (fails(++moves)) return false;
              std::error_code error;
              fs::rename(from, to, error);
              return !error;
            },
            [this] { ++pauses; }};
  }
};

std::string content(const fs::path &path) {
  std::ifstream file(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(file), {});
}

// A program on disk, under a name of the user's own.
struct Installation {
  TempSettings temp;
  fs::path folder = fs::path(temp.path).parent_path() / "program";
  fs::path program = folder / "My keyboard.exe";

  Installation() {
    fs::create_directories(folder);
    std::ofstream(program) << "old program";
  }
  ~Installation() {
    std::error_code ignored;
    fs::permissions(folder, fs::perms::owner_all, ignored);
    fs::remove_all(folder, ignored);
  }

  SwapGate gate;

  Install prepare(Release &release) {
    return prepare_update(release.ports(), gate, {"0.2.0", kFile, program});
  }

  std::string apply(Release &release, const fs::path &fresh,
                    const std::function<bool(const fs::path &)> &start) {
    return apply_update(release.ports(), gate, {program, fresh, kHash}, start);
  }

  // As the program does, without the wait in between.
  Installed update(Release &release, bool starts = true) {
    const Install install = prepare(release);
    if (install.result != Installed::Done) return install.result;
    const auto start = [&](const fs::path &) { return starts; };
    return apply(release, install.fresh, start).empty() ? Installed::Done : Installed::Failed;
  }

  fs::path kept() const { return folder / "My keyboard.phinkey-old.exe"; }

  size_t files() const {
    return std::distance(fs::directory_iterator(folder), fs::directory_iterator{});
  }
};

Found found_in(Release release, const std::string &running = "0.2.0") {
  return check_for_update(release.ports(), running, kFile).found;
}

void only_a_signed_list_of_a_newer_version_is_an_offer() {
  Release good;
  const CheckResult result = check_for_update(good.ports(), "0.2.0", kFile);
  CHECK(result.found == Found::Newer && result.offer.version == "0.3.0");
  CHECK(result.offer.size == kNewProgram.size() && result.offer.sha256 == kHash);
  CHECK(found_in(Release{}, "0.3.0") == Found::Latest);
  CHECK(found_in(Release{}, "0.4.0") == Found::Latest);
  CHECK(found_in(Release{"0.3.0", "sysbeat"}) == Found::Nothing);
  Release forged;
  forged.files[kList + ".sig"] = "bad";
  CHECK(found_in(forged) == Found::Nothing);
  Release unsigned_list;
  unsigned_list.files.erase(kList + ".sig");
  CHECK(found_in(unsigned_list) == Found::Nothing);
  Release broken;
  broken.files[kList] = "<html>";
  CHECK(found_in(broken) == Found::Nothing);
  Release large;
  large.files[kList] += std::string(64 << 10, 'x');
  CHECK(found_in(large) == Found::Nothing);
}

void an_update_takes_the_programs_place_and_name() {
  Installation at;
  Release release;
  CHECK(at.update(release) == Installed::Done);
  CHECK(content(at.program) == kNewProgram);
  // Kept under a name that starts.
  CHECK(content(at.kept()) == "old program" && at.files() == 2);
  CHECK(remove_replaced(at.program));
  CHECK(at.files() == 1);
}

void anything_wrong_leaves_the_old_program() {
  const std::string url = kBase + "/download/v0.3.0/" + kFile;
  Installation at;
  Release wrong_hash;
  wrong_hash.hash = std::string(64, 'b');
  Release too_large;
  too_large.files[url] += "more";
  Release cut_short;
  cut_short.files[url].pop_back();
  Release gone;
  gone.files.erase(url);
  for (Release *release : {&wrong_hash, &too_large, &cut_short, &gone}) {
    CHECK(at.update(*release) == Installed::Failed);
    CHECK(content(at.program) == "old program" && at.files() == 1);
  }
  // The new program doesn't start: the old one comes back.
  Release release;
  CHECK(at.update(release, false) == Installed::Failed);
  CHECK(content(at.program) == "old program" && at.files() == 1);
}

void a_held_file_is_tried_again_and_the_old_program_comes_back() {
  Installation at;
  // Held for a moment: each of the two renames fails a few times.
  Release held;
  held.fails = [](int move) { return move <= 3 || (move >= 5 && move <= 7); };
  CHECK(at.update(held) == Installed::Done);
  CHECK(content(at.program) == kNewProgram && held.pauses == 6);
  CHECK(remove_replaced(at.program));

  // The second rename keeps failing.
  Installation second;
  Release stuck;
  stuck.fails = [](int move) { return move >= 2 && move <= 21; };
  CHECK(second.update(stuck) == Installed::Failed);
  CHECK(content(second.program) == "old program" && second.files() == 1);

  // The new program doesn't start and is held on the way back.
  Installation third;
  Release back;
  back.fails = [](int move) { return move == 3 || move == 4; };
  CHECK(third.update(back, false) == Installed::Failed);
  CHECK(content(third.program) == "old program" && third.files() == 1);
}

void a_held_download_is_written_again() {
  Installation at;
  Release release;
  // The first save makes the empty file.
  release.save_fails = [](int save) { return save == 2 || save == 3; };
  CHECK(at.update(release) == Installed::Done);
  CHECK(content(at.program) == kNewProgram && release.pauses == 2);
  // The first one too: one failure doesn't make the place unwritable.
  Installation other;
  Release first;
  first.save_fails = [](int save) { return save == 1; };
  CHECK(other.update(first) == Installed::Done && first.pauses == 1);
}

void a_failed_way_back_keeps_the_old_program() {
  Installation at;
  Release stuck;
  stuck.fails = [](int move) { return move >= 4; };
  CHECK(at.update(stuck, false) == Installed::Failed);
  CHECK(content(at.kept()) == "old program");
  // While it still can't be put back nothing is downloaded.
  Release still;
  still.fails = [](int) { return true; };
  CHECK(at.update(still) == Installed::Stranded && still.downloads == 0);
  CHECK(content(at.kept()) == "old program");
  // Once it can, the next try puts it back first and then updates.
  Release again;
  CHECK(at.update(again) == Installed::Done);
  CHECK(content(at.program) == kNewProgram && content(at.kept()) == "old program");
}

void quitting_tries_the_way_back_and_removes_the_download() {
  Installation at;
  Release stuck;
  stuck.fails = [](int move) { return move >= 4; };
  CHECK(at.update(stuck, false) == Installed::Failed);
  Release works;
  at.gate.close(works.ports());
  CHECK(content(at.program) == "old program" && !fs::exists(at.kept()));

  Installation other;
  Release release;
  const Install install = other.prepare(release);
  CHECK(fs::exists(install.fresh));
  other.gate.close(release.ports());
  CHECK(other.files() == 1);
  // Nothing new appears once we are quitting.
  CHECK(other.prepare(release).result != Installed::Done && other.files() == 1);
}

void a_failed_look_or_install_says_why() {
  Installation at;
  Release unreachable;
  unreachable.files.clear();
  CHECK(check_for_update(unreachable.ports(), "0.2.0", kFile).problem == "not there");
  CHECK(at.prepare(unreachable).problem == "not there");
  Release forged;
  forged.files[kList + ".sig"] = "bad";
  CHECK(at.prepare(forged).problem == "the signature is wrong");
  Release gone;
  gone.files.erase(kBase + "/download/v0.3.0/" + kFile);
  CHECK(at.prepare(gone).problem == "download: not there");
  Release good;
  const Install install = at.prepare(good);
  CHECK(install.problem.empty());
  CHECK(at.apply(good, install.fresh, [](const fs::path &) { return false; }) ==
        "the new program did not start");
}

void a_found_version_is_offered_after_a_restart() {
  TempSettings temp;
  const fs::path stamp = fs::path(temp.path).parent_path() / "update-checked";
  fs::create_directories(stamp.parent_path());
  const Date now = Date::clock::now();
  Updates updates(true, stamp, "0.2.0");
  CHECK(updates.begin_check(now, false));
  updates.checked({Found::Newer, {"0.3.0", 1, kHash}}, now);
  Updates restarted(true, stamp, "0.2.0");
  CHECK(restarted.state() == UpdateState::Available && restarted.offer().version == "0.3.0");
  CHECK(!restarted.is_due(now, true));
  // Looking again keeps it, and so does a look that fails.
  CHECK(restarted.begin_check(now, false));
  restarted.checked({Found::Nothing}, now);
  CHECK(Updates(true, stamp, "0.2.0").state() == UpdateState::Available);
  // Not once it is running, or there is none any more.
  CHECK(Updates(true, stamp, "0.3.0").state() == UpdateState::Idle);
  CHECK(restarted.begin_check(now, false));
  restarted.checked({Found::Latest}, now);
  CHECK(Updates(true, stamp, "0.2.0").state() == UpdateState::Idle);
  std::ofstream(stamp) << "9.9";
  CHECK(Updates(true, stamp, "0.2.0").state() == UpdateState::Idle);
  fs::remove(stamp);
}

void an_old_answer_is_not_shown() {
  const Date now = Date::clock::now();
  Updates updates(true, "nowhere/update-checked");
  for (const Found found : {Found::Latest, Found::Nothing}) {
    CHECK(updates.begin_check(now, true));
    updates.checked({found}, now);
    updates.expire(now + std::chrono::seconds(60));
    CHECK(updates.state() != UpdateState::Idle);
    updates.expire(now + std::chrono::seconds(61));
    CHECK(updates.state() == UpdateState::Idle);
  }
}

void nothing_is_swapped_or_quit_under_an_open_window() {
  using Step = Handover::Step;
  Handover handover;
  handover.begin(0);
  CHECK(handover.tick(600000, false, true) == Step::Wait);
  // A pause after it closed, and the minute starts from there.
  CHECK(handover.tick(601999, false, false) == Step::Wait);
  CHECK(handover.tick(602000, false, false) == Step::Swap);
  handover.begin(0);
  CHECK(handover.tick(50000, true, true) == Step::Wait);
  CHECK(handover.tick(109999, true, false) == Step::Wait);
  CHECK(handover.tick(110000, true, false) == Step::Swap);
}

void quitting_waits_for_the_swap() {
  Installation at;
  Release release;
  const Install install = at.prepare(release);
  std::future<void> quit;
  CHECK(at.apply(release, install.fresh, [&](const fs::path &) {
    quit = std::async(std::launch::async, [&] { at.gate.close(release.ports()); });
    CHECK(quit.wait_for(std::chrono::milliseconds(50)) == std::future_status::timeout);
    return true;
  }).empty());
  CHECK(quit.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
}

void a_download_changed_during_the_wait_is_not_put_in_place() {
  Installation at;
  Release release;
  const Install install = at.prepare(release);
  std::ofstream(install.fresh, std::ios::binary | std::ios::trunc) << "other program";
  bool started = false;
  CHECK(!at.apply(release, install.fresh, [&](const fs::path &) { return started = true; }).empty());
  CHECK(!started && release.moves == 0);
  CHECK(content(at.program) == "old program" && at.files() == 1);
}

void no_swap_starts_once_we_are_quitting() {
  Installation at;
  Release release;
  const Install install = at.prepare(release);
  at.gate.close(release.ports());
  CHECK(!at.apply(release, install.fresh, [](const fs::path &) { return true; }).empty());
  CHECK(release.moves == 0 && content(at.program) == "old program" && at.files() == 1);
}

void the_program_is_not_touched_until_the_update_is_applied() {
  Installation at;
  Release release;
  const Install install = at.prepare(release);
  CHECK(install.result == Installed::Done && content(install.fresh) == kNewProgram);
  CHECK(release.moves == 0 && content(at.program) == "old program" && at.files() == 2);
}

void an_install_takes_what_is_newest_now() {
  Installation at;
  Release newer("0.3.1");
  const Install install = at.prepare(newer);
  CHECK(install.result == Installed::Done && install.offer.version == "0.3.1");
  Installation other;
  Release withdrawn("0.2.0");
  CHECK(other.update(withdrawn) == Installed::NothingNewer && withdrawn.downloads == 0);
  Release unreachable;
  unreachable.files.clear();
  CHECK(other.update(unreachable) == Installed::Failed && other.files() == 1);
}

void only_old_leftovers_are_removed() {
  Installation at;
  std::ofstream(at.folder / "My keyboard.exe.phinkey-new-7") << "half";
  std::ofstream(at.folder / "Other.exe.phinkey-new-7") << "half";
  remove_leftovers(at.program, Date::clock::now());
  CHECK(at.files() == 3);
  remove_leftovers(at.program, Date::clock::now() + std::chrono::hours(25));
  CHECK(at.files() == 2);
}

void a_folder_we_cant_write_to_is_left_alone() {
  Installation at;
  Release release;
  fs::permissions(at.folder, fs::perms::owner_read | fs::perms::owner_exec);
  CHECK(at.update(release) == Installed::NotWritable);
  CHECK(release.downloads == 0 && content(at.program) == "old program");
}

void the_menu_looks_at_most_once_a_day_and_only_when_wanted() {
  constexpr auto kDay = std::chrono::hours(24);
  constexpr auto kSecond = std::chrono::seconds(1);
  TempSettings temp;
  const fs::path stamp = fs::path(temp.path).parent_path() / "update-checked";
  fs::create_directories(stamp.parent_path());
  const Date now = Date::clock::now();
  fs::remove(stamp);
  Updates updates(true, stamp);
  CHECK(!updates.is_due(now, false) && updates.is_due(now, true));
  CHECK(updates.begin_check(now, false));
  CHECK(updates.state() == UpdateState::Checking && !fs::exists(stamp));
  updates.checked({Found::Latest}, now);
  CHECK(updates.state() == UpdateState::Idle);
  CHECK(!updates.is_due(now + kDay, true) && updates.is_due(now + kDay + kSecond, true));
  // The time outlives the program.
  Updates again(true, stamp);
  CHECK(!again.is_due(now + kSecond, true) && again.is_due(now + kDay + kSecond, true));
  Updates without(false, stamp);
  CHECK(!without.is_due(now, true) && !without.begin_check(now, true));
  CHECK(without.state() == UpdateState::Off);
  // Where it can't be written, we know it until we quit.
  Updates unwritten(true, stamp / "nowhere");
  CHECK(unwritten.begin_check(now, false));
  unwritten.checked({Found::Latest}, now);
  CHECK(!unwritten.is_due(now + kSecond, true));
  fs::remove(stamp);
}

void a_look_without_an_answer_does_not_use_up_the_day() {
  constexpr auto kDay = std::chrono::hours(24);
  constexpr auto kMinute = std::chrono::minutes(1);
  TempSettings temp;
  const fs::path stamp = fs::path(temp.path).parent_path() / "update-checked";
  fs::create_directories(stamp.parent_path());
  fs::remove(stamp);
  const Date now = Date::clock::now();
  Updates updates(true, stamp, "0.2.0");
  CHECK(updates.begin_check(now, false));
  updates.checked({Found::Nothing}, now);
  CHECK(!fs::exists(stamp));
  // The next tick of the hourly timer may come a moment early.
  CHECK(!updates.is_due(now + 49 * kMinute, true) && updates.is_due(now + 59 * kMinute, true));
  CHECK(Updates(true, stamp, "0.2.0").is_due(now, true));

  CHECK(updates.begin_check(now, false));
  updates.checked({Found::Newer, {"0.3.0", 1, kHash}}, now);
  const Date answered = fs::last_write_time(stamp);
  const Date later = now + kDay + kMinute;
  CHECK(updates.begin_check(later, false));
  updates.checked({Found::Nothing}, later);
  // Neither the date of the last answer nor the version it gave is lost.
  CHECK(fs::last_write_time(stamp) == answered);
  CHECK(!updates.is_due(later + kMinute, true) && updates.is_due(later + 60 * kMinute, true));
  Updates restarted(true, stamp, "0.2.0");
  CHECK(restarted.offer().version == "0.3.0" && restarted.is_due(later, true));
  // Nor does an install that fails count as an answer.
  CHECK(restarted.begin_install());
  restarted.installed(Installed::Failed, {}, later);
  CHECK(fs::last_write_time(stamp) == answered);
  fs::remove(stamp);
}

// The edition without the window, as far as its boxes go.
struct Boxes {
  std::optional<UpdateBox> now;
  bool menu_open = false;
  bool answer = false;
  std::vector<std::wstring> shown;
  std::vector<UpdateAction> done;
  std::function<void()> while_open = [] {};
  UpdateTeller teller{{[this] { return now; }, [this] { return menu_open; },
                       [this](const UpdateBox &box) {
                         shown.push_back(box.text);
                         std::exchange(while_open, [] {})();
                         return answer;
                       },
                       [this](UpdateAction action) { done.push_back(action); }}};
};

void a_box_waits_for_the_menu_to_close() {
  Boxes boxes;
  boxes.now = UpdateBox{L"available", UpdateAction::Install};
  boxes.menu_open = true;
  boxes.teller.tell();
  boxes.teller.tell();
  CHECK(boxes.shown.empty());
  boxes.menu_open = false;
  boxes.answer = true;
  boxes.teller.resume();
  boxes.teller.resume();
  CHECK(boxes.shown.size() == 1 && boxes.done == std::vector{UpdateAction::Install});
  // What was chosen in the menu left nothing to tell.
  boxes.menu_open = true;
  boxes.teller.tell();
  boxes.menu_open = false;
  boxes.now.reset();
  boxes.teller.resume();
  CHECK(boxes.shown.size() == 1);
}

void a_box_due_under_another_is_told_afterwards_if_it_says_something_else() {
  Boxes boxes;
  boxes.answer = true;
  boxes.now = UpdateBox{L"available", UpdateAction::Install};
  boxes.while_open = [&] { boxes.teller.tell(); };
  boxes.teller.tell();
  CHECK(boxes.shown.size() == 1 && boxes.done.size() == 1);

  boxes.answer = false;
  boxes.while_open = [&] {
    boxes.now = UpdateBox{L"latest"};
    boxes.teller.tell();
    CHECK(boxes.shown.size() == 2);
  };
  boxes.teller.tell();
  CHECK(boxes.shown == (std::vector<std::wstring>{L"available", L"available", L"latest"}));
  CHECK(boxes.done.size() == 1);
}

void a_yes_to_what_no_longer_holds_does_nothing() {
  Boxes boxes;
  boxes.answer = true;
  boxes.now = UpdateBox{L"failed", UpdateAction::Install};
  boxes.while_open = [&] {
    boxes.now = UpdateBox{L"cannot replace", UpdateAction::OpenReleases};
    boxes.answer = true;
  };
  boxes.teller.tell();
  // Told as it is now, and only a yes to that acts.
  CHECK(boxes.shown == (std::vector<std::wstring>{L"failed", L"cannot replace"}));
  CHECK(boxes.done == std::vector{UpdateAction::OpenReleases});
  // A no to a box that changed by itself is the end of it.
  boxes.answer = false;
  boxes.while_open = [&] { boxes.now.reset(); };
  boxes.teller.tell();
  CHECK(boxes.shown.size() == 3 && boxes.done.size() == 1);
}

void asking_during_an_automatic_look_gets_its_answer() {
  Updates updates(true, "nowhere/update-checked");
  const Date now = Date::clock::now();
  CHECK(updates.begin_check(now, false));
  CHECK(!updates.begin_check(now, true));
  CHECK(updates.state() == UpdateState::Checking && updates.asked());
  updates.checked({Found::Latest}, now);
  CHECK(updates.state() == UpdateState::Latest && updates.asked());
}

void the_menu_follows_a_look_and_an_install() {
  const Date now = Date::clock::now();
  const Offer offer{"0.3.0", 1, kHash};
  Updates updates(true, "nowhere/update-checked");
  CHECK(updates.begin_check(now, true));
  updates.checked({Found::Latest}, now);
  CHECK(updates.state() == UpdateState::Latest);
  updates.expire(now + std::chrono::seconds(61));
  CHECK(updates.state() == UpdateState::Idle && !updates.begin_install());
  CHECK(updates.begin_check(now, true));
  updates.checked({Found::Nothing}, now);
  CHECK(updates.state() == UpdateState::CheckFailed);
  CHECK(updates.begin_check(now, true));
  updates.checked({Found::Newer, offer}, now);
  CHECK(updates.state() == UpdateState::Available);
  // A known version stays on offer through a look that fails.
  CHECK(updates.begin_check(now, false));
  CHECK(updates.state() == UpdateState::Available);
  updates.checked({Found::Nothing}, now);
  CHECK(updates.state() == UpdateState::Available);
  // A look that ends during an install changes nothing.
  CHECK(updates.begin_check(now, false) && updates.begin_install());
  updates.checked({Found::Latest}, now);
  CHECK(updates.state() == UpdateState::Installing && !updates.begin_install());
  CHECK(!updates.begin_check(now, true) && !updates.is_due(now, true));
  updates.installed(Installed::Failed, {"0.3.1", 1, kHash}, now);
  CHECK(updates.state() == UpdateState::InstallFailed && updates.offer().version == "0.3.1");
  CHECK(updates.begin_install());
  updates.installed(Installed::NotWritable, {}, now);
  CHECK(updates.state() == UpdateState::CannotReplace && updates.offer().version == "0.3.1");
  // Looking again doesn't make the place writable, and an answer about the same version doesn't
  // go old.
  CHECK(updates.begin_check(now, true));
  updates.checked({Found::Newer, {"0.3.1", 1, kHash}}, now);
  updates.expire(now + std::chrono::hours(1));
  CHECK(updates.state() == UpdateState::CannotReplace);
  CHECK(updates.begin_install());
  updates.installed(Installed::NothingNewer, {}, now);
  CHECK(updates.state() == UpdateState::Latest && updates.offer().version.empty());
}

void a_restart_that_was_asked_for_waits_for_nothing() {
  using Step = Handover::Step;
  Handover handover;
  handover.begin(0);
  CHECK(handover.tick(100, true, true) == Step::Wait && !handover.asked());
  handover.ask();
  // Under an open window and while typing, and one swap only.
  CHECK(handover.tick(200, true, true) == Step::Swap);
  CHECK(handover.tick(300, false, false) == Step::Wait);
  handover.swapped(400);
  CHECK(handover.tick(400, true, true) == Step::Quit);
  // Asked only after the swap.
  handover.begin(0);
  CHECK(!handover.asked() && handover.tick(2000, false, false) == Step::Swap);
  handover.swapped(3000);
  CHECK(handover.tick(3000, true, true) == Step::Wait);
  handover.ask();
  CHECK(handover.tick(3001, true, true) == Step::Quit);
}

void the_settings_window_is_told_the_state_and_the_newer_version() {
  const Date now = Date::clock::now();
  Updates updates(true, "nowhere/update-checked");
  CHECK(update_json(updates) == R"({"state":"idle"})");
  CHECK(updates.begin_check(now, true));
  CHECK(update_json(updates) == R"({"state":"checking"})");
  updates.checked({Found::Nothing}, now);
  CHECK(update_json(updates) == R"({"state":"check_failed"})");
  CHECK(updates.begin_check(now, true));
  updates.checked({Found::Latest}, now);
  CHECK(update_json(updates) == R"({"state":"latest"})");
  CHECK(updates.begin_check(now, true));
  updates.checked({Found::Newer, {"0.3.0", 1, kHash}}, now);
  CHECK(update_json(updates) == R"({"state":"available","version":"0.3.0"})");
  CHECK(updates.begin_install());
  CHECK(update_json(updates) == R"({"state":"installing","version":"0.3.0"})");
  updates.installed(Installed::Done, {}, now);
  CHECK(update_json(updates) == R"({"state":"ready","version":"0.3.0"})");
  CHECK(updates.begin_restart() && !updates.begin_restart());
  CHECK(update_json(updates) == R"({"state":"restarting","version":"0.3.0"})");
  CHECK(!updates.begin_check(now, true) && !updates.begin_install());
  updates.installed(Installed::Failed, {}, now);
  CHECK(update_json(updates) == R"({"state":"install_failed","version":"0.3.0"})");
  updates.installed(Installed::NotWritable, {}, now);
  CHECK(update_json(updates) == R"({"state":"cannot_replace","version":"0.3.0"})");
}

void a_box_says_where_the_update_is_and_offers_what_can_be_done() {
  const auto box = [](UpdateState state) {
    return update_box({.update = state, .new_version = "0.3.0", .version = "0.2.0"});
  };
  for (const UpdateState silent : {UpdateState::Off, UpdateState::Idle, UpdateState::Checking,
                                   UpdateState::Installing, UpdateState::Restarting}) {
    CHECK(!box(silent));
  }
  CHECK(box(UpdateState::Latest)->text == L"Bạn đang dùng bản mới nhất (0.2.0).");
  CHECK(box(UpdateState::Latest)->yes == UpdateAction::None);
  CHECK(box(UpdateState::CheckFailed)->yes == UpdateAction::None);
  CHECK(box(UpdateState::Available)->text == L"Có bản 0.3.0. Bạn đang dùng bản 0.2.0. Cập nhật ngay?");
  CHECK(box(UpdateState::Available)->yes == UpdateAction::Install);
  CHECK(box(UpdateState::Ready)->text == L"Bản 0.3.0 đã sẵn sàng. Khởi động lại ngay?");
  CHECK(box(UpdateState::Ready)->yes == UpdateAction::Restart);
  CHECK(box(UpdateState::InstallFailed)->yes == UpdateAction::Install);
  CHECK(box(UpdateState::CannotReplace)->yes == UpdateAction::OpenReleases);
}

void the_swap_and_the_restart_each_wait_for_a_pause() {
  using Step = Handover::Step;
  Handover handover;
  handover.begin(1000);
  CHECK(handover.tick(2999, false, false) == Step::Wait && handover.tick(3000, false, false) == Step::Swap);
  // Typed while the new program was watched.
  handover.swapped(5000);
  CHECK(handover.tick(5000, true, false) == Step::Wait && handover.tick(6999, false, false) == Step::Wait);
  CHECK(handover.tick(7000, false, false) == Step::Quit);
  // Nothing typed meanwhile: no second wait.
  handover.begin(1000);
  CHECK(handover.tick(3000, false, false) == Step::Swap);
  handover.swapped(5000);
  CHECK(handover.tick(5000, false, false) == Step::Quit);
  // Typing that never stops is waited out for a minute, each time.
  handover.begin(1000);
  CHECK(handover.tick(60999, true, false) == Step::Wait && handover.tick(61000, true, false) == Step::Swap);
  handover.swapped(63000);
  CHECK(handover.tick(122999, true, false) == Step::Wait && handover.tick(123000, true, false) == Step::Quit);
}

const MenuItem *find(const std::vector<MenuItem> &items, std::wstring_view text) {
  for (const MenuItem &item : items) {
    if (item.text == text) return &item;
    if (const MenuItem *inside = find(item.items, text)) return inside;
  }
  return nullptr;
}

void the_menu_says_where_the_update_is() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  const auto menu = [&](UpdateState state) {
    return tray_menu(core, {.update = state, .new_version = "0.3.0"}).items;
  };
  CHECK(!find(menu(UpdateState::Off), S_CHECK_UPDATE));
  CHECK(!find(menu(UpdateState::Off), S_CHECK_UPDATES));
  CHECK(!find(menu(UpdateState::Idle), S_CHECK_UPDATES)->checked);
  CHECK(find(menu(UpdateState::Idle), S_CHECK_UPDATE)->command == kMenuCheckUpdate);
  CHECK(!find(menu(UpdateState::Checking), S_CHECKING_UPDATE)->enabled);
  CHECK(find(menu(UpdateState::Latest), S_CHECK_UPDATE)->command == kMenuCheckUpdate);
  CHECK(find(menu(UpdateState::CheckFailed), S_CHECK_UPDATE)->command == kMenuCheckUpdate);
  for (const UpdateState offered : {UpdateState::Available, UpdateState::CannotReplace}) {
    CHECK(find(menu(offered), L"Cập nhật lên 0.3.0...")->command == kMenuShowUpdate);
  }
  CHECK(!find(menu(UpdateState::Installing), L"Đang tải bản 0.3.0...")->enabled);
  CHECK(find(menu(UpdateState::Ready), L"Khởi động lại để cập nhật 0.3.0")->command ==
        kMenuRestartUpdate);
  CHECK(!find(menu(UpdateState::Restarting), S_UPDATE_RESTARTING)->enabled);
  CHECK(find(menu(UpdateState::InstallFailed), S_UPDATE_FAILED)->command == kMenuShowUpdate);
}

}  // namespace

void update_tests() {
  only_a_signed_list_of_a_newer_version_is_an_offer();
  an_update_takes_the_programs_place_and_name();
  anything_wrong_leaves_the_old_program();
  a_held_file_is_tried_again_and_the_old_program_comes_back();
  a_held_download_is_written_again();
  a_failed_way_back_keeps_the_old_program();
  quitting_tries_the_way_back_and_removes_the_download();
  a_failed_look_or_install_says_why();
  a_found_version_is_offered_after_a_restart();
  an_old_answer_is_not_shown();
  nothing_is_swapped_or_quit_under_an_open_window();
  quitting_waits_for_the_swap();
  a_download_changed_during_the_wait_is_not_put_in_place();
  no_swap_starts_once_we_are_quitting();
  the_program_is_not_touched_until_the_update_is_applied();
  an_install_takes_what_is_newest_now();
  only_old_leftovers_are_removed();
  asking_during_an_automatic_look_gets_its_answer();
  a_look_without_an_answer_does_not_use_up_the_day();
  a_box_waits_for_the_menu_to_close();
  a_box_due_under_another_is_told_afterwards_if_it_says_something_else();
  a_yes_to_what_no_longer_holds_does_nothing();
  the_swap_and_the_restart_each_wait_for_a_pause();
  a_folder_we_cant_write_to_is_left_alone();
  the_menu_looks_at_most_once_a_day_and_only_when_wanted();
  the_menu_follows_a_look_and_an_install();
  the_menu_says_where_the_update_is();
  a_restart_that_was_asked_for_waits_for_nothing();
  the_settings_window_is_told_the_state_and_the_newer_version();
  a_box_says_where_the_update_is_and_offers_what_can_be_done();
}
