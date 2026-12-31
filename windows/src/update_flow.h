// Looking for a newer version and putting it in place, apart from how Windows downloads and checks.
#pragma once

#include "update_model.h"

#include <functional>
#include <mutex>
#include <vector>

namespace vkey {

inline constexpr const char *kReleases = "https://github.com/phinbits/phinkey/releases";

struct UpdatePorts {
  // All of them over one connection. Nothing, and why, when one of them fails or holds more than
  // limit bytes.
  std::function<std::optional<std::vector<std::string>>(const std::vector<std::string> &urls,
                                                        uint64_t limit, std::string &why)>
      get;
  std::function<bool(const std::string &list, const std::string &signature)> is_signed;
  // Lower-case hex, empty when it fails.
  std::function<std::string(const std::string &bytes)> sha256;
  // Writes a whole file and returns only once it is on the disk.
  std::function<bool(const std::filesystem::path &, const std::string &bytes)> save;
  std::function<bool(const std::filesystem::path &from, const std::filesystem::path &to)> move;
  // Waits a moment before a file is tried again.
  std::function<void()> pause;
};

struct Install {
  Installed result = Installed::Failed;
  Offer offer{};                  // what was on offer when it looked
  std::filesystem::path fresh{};  // the new program waiting to be put in place, after Done
  std::string problem{};          // why it failed, for the log
};

// What one run of the program knows about swapping itself.
struct SwapGate {
  // Returns once no program is between two names, and lets no swap or download start after that.
  // Tries the way back once more if one failed, and removes our download. Call it before quitting.
  void close(const UpdatePorts &ports);

  std::mutex lock;
  bool closed = false;
  // The program whose way back failed. Its kept old program is all there is, so another try must
  // not clear it away.
  std::filesystem::path stranded;
  // The download on disk, if one is.
  std::filesystem::path download;
};

// file is the release's name for this program.
CheckResult check_for_update(const UpdatePorts &ports, const std::string &running,
                             const std::string &file);

// The program to update: its version, the release's name for it and where it is.
struct Wanted {
  std::string running;
  std::string file;
  std::filesystem::path program;
};

// Looks again and downloads what is on offer beside the program, which it doesn't touch.
Install prepare_update(const UpdatePorts &ports, SwapGate &gate, const Wanted &wanted);

struct Replacement {
  std::filesystem::path program;
  std::filesystem::path fresh;  // the download
  std::string sha256;           // what the download must still be
};

// Puts the prepared file where the program is, under the program's own name, and starts it, if the
// file is unchanged. Returns why not, or nothing when it is done. When it fails the old program is
// where it was, unless it is now gate.stranded. start returns whether the new program is running.
std::string apply_update(const UpdatePorts &ports, SwapGate &gate, const Replacement &replacement,
                         const std::function<bool(const std::filesystem::path &)> &start);

// Where the old program is kept while the new one has its name.
std::filesystem::path kept_program(const std::filesystem::path &program);

// Removes what the last update kept of the old program. Returns false while it is still in use.
bool remove_replaced(const std::filesystem::path &program);

// Removes downloads that a cut-off update left, once they are a day old: another user's update of
// the same program may be running now.
void remove_leftovers(const std::filesystem::path &program, Date now);

}  // namespace vkey
