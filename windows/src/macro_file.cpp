#include "macro_file.h"

namespace vkey {

MacroFile::Result MacroFile::load(Core &core, const std::string &content) {
  // Put back as it was, so the same mistake later is told of again.
  if (content == seen_) refused_.reset();
  if (content == seen_ || content == refused_) return {};
  uint32_t line = 0;
  if (!core.load_macros(content, line)) {
    refused_ = content;
    return {line ? Load::BadLine : Load::Blank, line};
  }
  refused_.reset();
  seen_ = content;
  table_ = core.macros_text(header_);
  return {Load::Loaded};
}

void MacroFile::stale(const std::string &content) {
  std::string ignored;
  Core scratch("", ignored);
  uint32_t line = 0;
  // An edit refused for a bad line never reached the settings, so it is not theirs to replace.
  if (!scratch.load_macros(content, line) && line) return;
  seen_ = content;
  table_.clear();
}

std::optional<std::string> MacroFile::next(const Core &core,
                                           const std::optional<std::string> &content) const {
  std::string text = core.macros_text(header_);
  // A file of no bytes holds no edit to lose.
  if (content && !content->empty() && (content != seen_ || text == table_)) return std::nullopt;
  return text;
}

void MacroFile::wrote(const std::string &content) {
  refused_.reset();
  seen_ = table_ = content;
}

}  // namespace vkey
