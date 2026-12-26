#pragma once

#include "core.h"

namespace vkey {

// Writes the settings without holding the core's lock, so that no key waits for the disk.
class SettingsFile {
 public:
  explicit SettingsFile(std::string path) : path_(std::move(path)) {}

  // Returns what went wrong, or an empty string. A failed write is tried again on the next call.
  std::string save(Core &core);

 private:
  std::string path_;
  std::string waiting_;
};

}  // namespace vkey
