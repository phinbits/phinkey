// What the menu knows about newer versions.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace vkey {

struct Offer {
  std::string version;
  uint64_t size = 0;
  std::string sha256;
};

enum class Found { Nothing, Latest, Newer };  // Nothing: it couldn't be told

struct CheckResult {
  Found found = Found::Nothing;
  Offer offer{};
  std::string problem{};  // why it couldn't be told, for the log
};

// Stranded: an earlier way back failed and still does, so the program is under another name.
enum class Installed { Done, NotWritable, Failed, NothingNewer, Stranded };

// Off in a program that can't be updated: the menu then says nothing about it.
// Ready: downloaded, and waiting to take our place. Restarting: doing so because the user
// asked. CannotReplace: we can't write where we are.
enum class UpdateState {
  Off,
  Idle,
  Checking,
  Latest,
  CheckFailed,
  Available,
  Installing,
  Ready,
  Restarting,
  InstallFailed,
  CannotReplace
};

// The time on the clock, as files are dated.
using Date = std::filesystem::file_time_type;

// When a downloaded update is put in place, and when we then quit for it: each only at a pause in
// typing, as a restart in the middle of a word would leave its letters as typed, but neither waits
// for ever. Once the user asks for the restart nothing is waited for. Times in milliseconds since the
// computer started.
class Handover {
 public:
  enum class Step { Wait, Swap, Quit };

  void begin(uint64_t now);    // the update is downloaded
  void swapped(uint64_t now);  // the new program is in place and waits for us
  void ask() { asked_ = true; }
  bool asked() const { return asked_; }
  // input is whether a key or a mouse button went down since the last call, busy whether a window
  // or the menu of ours is open. Nothing happens under one, and the minute counts only without.
  Step tick(uint64_t now, bool input, bool busy);

 private:
  uint64_t since_ = 0;
  uint64_t last_input_ = 0;
  bool swapping_ = false;  // told to swap, and not yet swapped
  bool swapped_ = false;
  bool asked_ = false;
};

class Updates {
 public:
  // The date of the stamp file is the time of the last look that got an answer, so that a restart
  // doesn't look again, and it holds the newer version that was found, so that a restart still offers it.
  Updates(bool possible, std::filesystem::path stamp, const std::string &running = {});

  UpdateState state() const { return state_; }
  const Offer &offer() const { return offer_; }
  // Whether the user asked for the look that is running or ran last.
  bool asked() const { return asked_; }
  // From the start of the download until we quit for it.
  bool is_installing() const {
    return state_ == UpdateState::Installing || state_ == UpdateState::Ready ||
           state_ == UpdateState::Restarting;
  }

  // Returns whether to look now, without having been asked: a day after the last answer, and after
  // a look without one no sooner than about an hour later.
  bool is_due(Date now, bool automatic) const;
  // These return whether to start the work, and count it as started. A look that is running answers
  // for one asked during it.
  bool begin_check(Date now, bool asked);
  bool begin_install();
  bool begin_restart();
  void checked(const CheckResult &result, Date now);
  // offer is what the install found on offer, if it found anything.
  void installed(Installed result, const Offer &offer, Date now);
  // Drops an answer that is too old to still say.
  void expire(Date now);

 private:
  bool has_offer() const;
  std::optional<Date> last_answer() const;
  void write_stamp() const;

  UpdateState state_;
  std::filesystem::path stamp_;
  Offer offer_;
  std::optional<Date> last_try_;
  std::optional<Date> last_answer_;  // also in the stamp, if that can be written
  Date answered_{};                  // when what is shown became known
  bool looking_ = false;
  bool asked_ = false;
};

// What the settings window is told, as {"state":"ready","version":"0.2.0"}: the version only when
// a newer one is known.
std::string update_json(const Updates &updates);

}  // namespace vkey
