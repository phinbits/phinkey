#include "update_flow.h"

#include "vkey.h"

#include <chrono>
#include <fstream>
#include <iterator>
#include <random>

namespace vkey {
namespace {

namespace fs = std::filesystem;

constexpr uint64_t kLargestList = 64 << 10;
// With the pause of a tenth of a second, a file a virus scanner holds gets two seconds.
constexpr int kTries = 20;
constexpr const char *kDownload = ".phinkey-new";

fs::path beside(const fs::path &program, const std::string &ending) {
  fs::path out = program;
  out += ending;
  return out;
}

bool retried(const UpdatePorts &ports, const std::function<bool()> &step) {
  for (int tries = 0; tries < kTries; ++tries) {
    if (step()) return true;
    ports.pause();
  }
  return false;
}

bool retried_move(const UpdatePorts &ports, const fs::path &from, const fs::path &to) {
  return retried(ports, [&] { return ports.move(from, to); });
}

// Moves the old program back after a way back that failed. Call it under the gate's lock. Returns
// false when it still can't.
bool put_back(const UpdatePorts &ports, SwapGate &gate) {
  if (gate.stranded.empty()) return true;
  if (!retried_move(ports, kept_program(gate.stranded), gate.stranded)) return false;
  gate.stranded.clear();
  return true;
}

// The download waited for a pause in typing, and may have changed meanwhile. A virus scanner may
// hold it just now.
bool is_unchanged(const UpdatePorts &ports, const fs::path &fresh, const std::string &sha256) {
  std::string bytes;
  const bool read = retried(ports, [&] {
    std::ifstream file(fresh, std::ios::binary);
    bytes.assign(std::istreambuf_iterator<char>(file), {});
    return file.good() || file.eof();
  });
  return read && ports.sha256(bytes) == sha256;
}

// A running program can be renamed, though not overwritten.
std::string swap_in(const UpdatePorts &ports, SwapGate &gate, const Replacement &replacement,
                    const std::function<bool(const fs::path &)> &start) {
  const std::lock_guard lock(gate.lock);
  const fs::path &program = replacement.program;
  if (gate.closed) return "quitting";
  if (program == gate.stranded) return "the old program is not back";
  const fs::path old = kept_program(program);
  const bool cleared = retried(ports, [&] {
    std::error_code error;
    fs::remove(old, error);
    return !error;
  });
  if (!cleared) return "the program kept from last time can't be removed";
  // Right before the renames, so that next to nothing fits between.
  if (!is_unchanged(ports, replacement.fresh, replacement.sha256)) return "the download changed";
  if (!retried_move(ports, program, old)) return "the program can't be renamed";
  std::string problem = "the new program can't be put in place";
  if (retried_move(ports, replacement.fresh, program)) {
    if (start(program)) return {};
    problem = "the new program did not start";
    // Aside and not deleted: a new program that is held can often still be renamed.
    retried_move(ports, program, replacement.fresh);
  }
  if (!retried_move(ports, old, program)) {
    gate.stranded = program;
    problem += ", and the old one can't be put back";
  }
  return problem;
}

// Saves our download, unless we are quitting: then nothing new may appear.
bool save_download(const UpdatePorts &ports, SwapGate &gate, const fs::path &fresh,
                   const std::string &bytes) {
  const std::lock_guard lock(gate.lock);
  if (gate.closed) return false;
  gate.download = fresh;
  return ports.save(fresh, bytes);
}

std::optional<std::string> download(const UpdatePorts &ports, const Offer &offer,
                                    const std::string &file, std::string &why) {
  const std::string url = std::string(kReleases) + "/download/v" + offer.version + "/" + file;
  std::optional<std::vector<std::string>> got = ports.get({url}, offer.size, why);
  if (!got) return {};
  std::string &bytes = got->front();
  if (bytes.size() != offer.size || ports.sha256(bytes) != offer.sha256) {
    why = "wrong size or checksum";
    return {};
  }
  return std::move(bytes);
}

CheckResult failed_check(std::string why) {
  CheckResult result;
  result.problem = std::move(why);
  return result;
}

}  // namespace

fs::path kept_program(const fs::path &program) {
  // A name that starts by a double click, should we be cut off before the new program is in place.
  fs::path name = program.stem();
  name += ".phinkey-old";
  name += program.extension();
  return program.parent_path() / name;
}

CheckResult check_for_update(const UpdatePorts &ports, const std::string &running,
                             const std::string &file) {
  const std::string latest = std::string(kReleases) + "/latest/download/update.txt";
  std::string why;
  const auto got = ports.get({latest, latest + ".sig"}, kLargestList, why);
  if (!got || got->size() != 2) return failed_check(why);
  const std::string &list = got->front();
  if (!ports.is_signed(list, got->back())) return failed_check("the signature is wrong");
  const vk_update read = vk_read_update(reinterpret_cast<const uint8_t *>(list.data()),
                                        list.size(), running.c_str(), file.c_str());
  if (read.status == VK_UPDATE_BAD) return failed_check("update.txt can't be read");
  if (read.status == VK_UPDATE_NONE) return {Found::Latest};
  return {Found::Newer, {read.version, read.size, read.sha256}};
}

Install prepare_update(const UpdatePorts &ports, SwapGate &gate, const Wanted &wanted) {
  {
    const std::lock_guard lock(gate.lock);
    // Nothing is downloaded while the program is under another name: it could never be put in place.
    if (!put_back(ports, gate)) return {.result = Installed::Stranded, .problem = "still not back"};
  }
  remove_leftovers(wanted.program, Date::clock::now());
  // A random name keeps two installs apart. Whoever can write here can still change the file between
  // its check and its start. Running as administrator, that gains them more than replacing the
  // program would, which asks for permission anew. We accept it: such a program could as well put a
  // DLL beside ours, which every elevated start loads.
  const fs::path fresh = beside(wanted.program, std::string(kDownload) + "-" +
                                                    std::to_string(std::random_device{}()));
  // Before the download: in a folder we can't write to there is nothing to do with it.
  // Tried again, as CannotReplace stays.
  if (!retried(ports, [&] { return save_download(ports, gate, fresh, {}); })) {
    return {.result = Installed::NotWritable, .problem = "the program's folder can't be written"};
  }
  CheckResult found = check_for_update(ports, wanted.running, wanted.file);
  Install install{found.found == Found::Latest ? Installed::NothingNewer : Installed::Failed,
                  found.offer};
  install.problem = found.problem;
  if (found.found == Found::Newer) {
    std::string why;
    const std::optional<std::string> bytes = download(ports, found.offer, wanted.file, why);
    // A virus scanner may hold the file just made.
    if (bytes && retried(ports, [&] { return save_download(ports, gate, fresh, *bytes); })) {
      install.result = Installed::Done;
      install.fresh = fresh;
      return install;
    }
    install.problem = "download: " + (bytes ? std::string("can't be saved") : why);
  }
  std::error_code ignored;
  fs::remove(fresh, ignored);
  return install;
}

std::string apply_update(const UpdatePorts &ports, SwapGate &gate, const Replacement &replacement,
                         const std::function<bool(const fs::path &)> &start) {
  std::string problem = swap_in(ports, gate, replacement, start);
  std::error_code ignored;
  fs::remove(replacement.fresh, ignored);
  return problem;
}

void SwapGate::close(const UpdatePorts &ports) {
  const std::lock_guard guard(lock);
  closed = true;
  put_back(ports, *this);
  std::error_code ignored;
  if (!download.empty()) fs::remove(download, ignored);
}

bool remove_replaced(const fs::path &program) {
  std::error_code error;
  fs::remove(kept_program(program), error);
  return !error;
}

void remove_leftovers(const fs::path &program, Date now) {
  const fs::path::string_type start = beside(program.filename(), kDownload).native();
  std::error_code error;
  for (fs::directory_iterator at(program.parent_path(), error), end; !error && at != end;
       at.increment(error)) {
    if (!at->path().filename().native().starts_with(start)) continue;
    std::error_code ignored;
    const Date written = fs::last_write_time(at->path(), ignored);
    if (!ignored && now - written > std::chrono::hours(24)) fs::remove(at->path(), ignored);
  }
}

}  // namespace vkey
