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
// Ready: downloaded, and waiting to take our place.
enum class UpdateState {
  Off,
  Idle,
  Checking,
  Latest,
  CheckFailed,
  Available,
  Installing,
  Ready,
  InstallFailed
};

// The time on the clock, as files are dated.
using Date = std::filesystem::file_time_type;

// Whether the menu opens again by itself to show the answer to what was chosen in it. Not when that
// takes long, or a key or a mouse button was pressed meanwhile: it would take the keyboard from
// someone who has gone on.
bool opens_menu_again(bool asked, uint64_t elapsed_ms, bool input);

// When a downloaded update is put in place, and when we then quit for it: each only at a pause in
// typing, as a restart in the middle of a word would leave its letters as typed, but neither waits
// for ever. Times in milliseconds since the computer started.
class Handover {
 public:
  enum class Step { Wait, Swap, Quit };

  void begin(uint64_t now);    // the update is downloaded
  void swapped(uint64_t now);  // the new program is in place and waits for us
  // input is whether a key or a mouse button went down since the last call, busy whether a window
  // or the menu of ours is open. Nothing happens under one, and the minute counts only without.
  Step tick(uint64_t now, bool input, bool busy);

 private:
  uint64_t since_ = 0;
  uint64_t last_input_ = 0;
  bool swapped_ = false;
};

class Updates {
 public:
  // The date of the stamp file is the time of the last try, so that a restart doesn't look again,
  // and it holds the newer version that was found, so that a restart still offers it.
  Updates(bool possible, std::filesystem::path stamp, const std::string &running = {});

  UpdateState state() const { return state_; }
  const Offer &offer() const { return offer_; }
  // Whether the user asked for the look that is running or ran last.
  bool asked() const { return asked_; }

  // The menu opened. Returns whether to look now, without having been asked.
  bool is_due(Date now, bool automatic) const;
  // These return whether to start the work, and count it as started. A look that is running answers
  // for one asked during it.
  bool begin_check(Date now, bool asked);
  bool begin_install();
  void checked(const CheckResult &result, Date now);
  // offer is what the install found on offer, if it found anything.
  void installed(Installed result, const Offer &offer, Date now);
  // Drops an answer that is too old to still say.
  void expire(Date now);
  // The menu has shown what there was to say about a look.
  void shown();

 private:
  bool has_offer() const;
  bool is_installing() const {
    return state_ == UpdateState::Installing || state_ == UpdateState::Ready;
  }
  std::optional<Date> last_try() const;
  void write_stamp() const;

  UpdateState state_;
  std::filesystem::path stamp_;
  Offer offer_;
  std::optional<Date> last_try_;
  Date answered_{};
  bool looking_ = false;
  bool asked_ = false;
};

}  // namespace vkey
