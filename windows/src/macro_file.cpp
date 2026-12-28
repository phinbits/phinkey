#include "macro_file.h"

namespace vkey {
namespace {

// A typing core with nothing but the default settings.
struct Scratch {
  std::string ignored;
  Core core{"", ignored};
};

bool is_blank(std::string_view content) {
  if (content.starts_with("\xEF\xBB\xBF")) content.remove_prefix(3);
  return content.find_first_not_of(" \t\r\n") == std::string_view::npos;
}

}  // namespace

void MacroFile::resume(const std::string &content) {
  Scratch file;
  uint32_t line = 0;
  // Content that can't be read counts as an empty table, so that nothing is replaced for it.
  file.core.load_macros(content, false, line);
  seen_ = content;
  table_ = file.core.macros_text(header_);
}

MacroFile::Result MacroFile::load(Core &core, const std::string &content) {
  // Put back as it was, so the same mistake later is told of again.
  if (content == seen_) refused_.reset();
  if (content == seen_ || content == refused_) return {};
  Scratch file;
  uint32_t line = 0;
  if (!file.core.load_macros(content, false, line)) {
    refused_ = content;
    return {line ? Load::BadLine : Load::Blank, line};
  }
  const bool changed_too = core.macros_text(header_) != table_;
  core.load_macros(content, changed_too, line);
  refused_.reset();
  seen_ = content;
  table_ = file.core.macros_text(header_);
  return {core.macros_text(header_) == table_ ? Load::Loaded : Load::Merged};
}

std::optional<std::string> MacroFile::next(const Core &core,
                                           const std::optional<std::string> &content) const {
  std::string text = core.macros_text(header_);
  const bool holds_text = content && !is_blank(*content);
  if (holds_text && (content != seen_ || text == table_)) return std::nullopt;
  return text;
}

void MacroFile::wrote(const std::string &content) {
  refused_.reset();
  seen_ = table_ = content;
}

}  // namespace vkey
