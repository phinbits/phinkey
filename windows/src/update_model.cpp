#include "update_model.h"

#include "core.h"

#include <array>
#include <chrono>
#include <fstream>

namespace vkey {
namespace {
constexpr auto kDay = std::chrono::hours(24);
constexpr uint64_t kPauseMs = 2000;
constexpr uint64_t kLongestWaitMs = 60000;
// How long "there is nothing newer" or "it couldn't be told" stays true enough to show.
constexpr auto kFreshAnswer = std::chrono::minutes(1);

// Three numbers with dots between, as in 1.2.3.
std::optional<std::array<uint64_t, 3>> version_numbers(const std::string &text) {
  std::array<uint64_t, 3> numbers{};
  size_t part = 0;
  size_t digits = 0;
  for (const char ch : text) {
    if (ch == '.') {
      if (digits == 0 || ++part == numbers.size()) return std::nullopt;
      digits = 0;
    } else if (ch >= '0' && ch <= '9' && ++digits <= 9) {
      numbers[part] = numbers[part] * 10 + (ch - '0');
    } else {
      return std::nullopt;
    }
  }
  if (part != numbers.size() - 1 || digits == 0) return std::nullopt;
  return numbers;
}

// In the order of UpdateState.
constexpr const char *kStateNames[] = {"off",        "idle",      "checking",
                                       "latest",     "check_failed", "available",
                                       "installing", "ready",     "install_failed",
                                       "cannot_replace"};
}  // namespace

Updates::Updates(bool possible, std::filesystem::path stamp, const std::string &running)
    : state_(possible ? UpdateState::Idle : UpdateState::Off), stamp_(std::move(stamp)) {
  if (!possible) return;
  std::ifstream file(stamp_);
  std::string found;
  file >> found;
  const auto newer = version_numbers(found);
  const auto ours = version_numbers(running);
  if (!newer || !ours || *newer <= *ours) return;
  // The rest is read again before it is installed.
  offer_.version = found;
  state_ = UpdateState::Available;
}

void Handover::begin(uint64_t now) {
  since_ = last_input_ = now;
  swapping_ = swapped_ = asked_ = false;
}

// The limit starts over, and the last input stays: the swap itself takes a while to type through.
void Handover::swapped(uint64_t now) {
  since_ = now;
  swapping_ = false;
  swapped_ = true;
}

Handover::Step Handover::tick(uint64_t now, bool input, bool busy) {
  if (input || busy) last_input_ = now;
  if (swapping_) return Step::Wait;
  if (!asked_) {
    if (busy) {
      since_ = now;
      return Step::Wait;
    }
    if (now - last_input_ < kPauseMs && now - since_ < kLongestWaitMs) return Step::Wait;
  }
  if (swapped_) return Step::Quit;
  swapping_ = true;
  return Step::Swap;
}

bool Updates::has_offer() const {
  return state_ == UpdateState::Available || state_ == UpdateState::InstallFailed ||
         state_ == UpdateState::CannotReplace;
}

std::optional<Date> Updates::last_try() const {
  if (last_try_) return last_try_;
  std::error_code error;
  const Date written = std::filesystem::last_write_time(stamp_, error);
  if (error) return std::nullopt;
  return written;
}

void Updates::write_stamp() const {
  const std::optional<Date> tried = last_try();
  // When it can't be written we know it only until we quit.
  std::ofstream(stamp_, std::ios::trunc) << offer_.version;
  std::error_code ignored;
  if (tried) std::filesystem::last_write_time(stamp_, *tried, ignored);
}

bool Updates::is_due(Date now, bool automatic) const {
  if (!automatic || state_ == UpdateState::Off || is_installing()) return false;
  if (looking_) return false;
  const std::optional<Date> last = last_try();
  // A date ahead of the clock says nothing.
  return !last || now - *last > kDay || *last > now;
}

bool Updates::begin_check(Date now, bool asked) {
  if (state_ == UpdateState::Off || is_installing()) return false;
  asked_ = asked || (looking_ && asked_);
  // A version already known stays on offer while we look again.
  if (!has_offer()) state_ = UpdateState::Checking;
  if (looking_) return false;
  looking_ = true;
  last_try_ = now;
  write_stamp();
  return true;
}

void Updates::checked(const CheckResult &result, Date now) {
  looking_ = false;
  if (is_installing()) return;
  answered_ = now;
  if (result.found == Found::Newer) {
    // Why this version couldn't be installed stays true.
    const bool failed_before =
        (state_ == UpdateState::InstallFailed || state_ == UpdateState::CannotReplace) &&
        result.offer.version == offer_.version;
    offer_ = result.offer;
    if (!failed_before) state_ = UpdateState::Available;
  } else if (result.found == Found::Latest) {
    offer_ = {};
    state_ = asked_ ? UpdateState::Latest : UpdateState::Idle;
  } else if (!has_offer()) {
    state_ = asked_ ? UpdateState::CheckFailed : UpdateState::Idle;
  }
  write_stamp();
}

bool Updates::begin_install() {
  if (!has_offer()) return false;
  state_ = UpdateState::Installing;
  return true;
}

void Updates::installed(Installed result, const Offer &offer, Date now) {
  if (!offer.version.empty()) offer_ = offer;
  answered_ = now;
  // After Done we wait to quit.
  if (result == Installed::Done) state_ = UpdateState::Ready;
  if (result == Installed::Failed || result == Installed::Stranded) {
    state_ = UpdateState::InstallFailed;
  }
  if (result == Installed::NotWritable) state_ = UpdateState::CannotReplace;
  if (result == Installed::NothingNewer) {
    offer_ = {};
    state_ = UpdateState::Latest;
  }
  write_stamp();
}

void Updates::expire(Date now) {
  const bool answer = state_ == UpdateState::Latest || state_ == UpdateState::CheckFailed;
  if (answer && now - answered_ > kFreshAnswer) state_ = UpdateState::Idle;
}

std::string update_json(const Updates &updates) {
  std::string json = std::string("{\"state\":\"") +
                     kStateNames[static_cast<size_t>(updates.state())] + "\"";
  const std::string &version = updates.offer().version;
  if (!version.empty()) json += ",\"version\":" + json_quote(version);
  return json + "}";
}

}  // namespace vkey
