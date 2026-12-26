#include "settings_file.h"

namespace vkey {

std::string SettingsFile::save(Core &core) {
  // The core gives each change out once, so it is kept here until it is on the disk.
  if (std::string text = core.take_unsaved(); !text.empty()) waiting_ = std::move(text);
  if (waiting_.empty()) return {};
  const std::string problem = take(vk_write(path_.c_str(), waiting_.c_str()));
  if (problem.empty()) waiting_.clear();
  return problem;
}

}  // namespace vkey
