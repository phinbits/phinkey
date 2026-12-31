#include "macro_file.h"

#include "strings.h"
#include "wide_text.h"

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
  MacroError error;
  // Content that can't be read counts as an empty table, so that nothing is replaced for it.
  file.core.load_macros(content, false, error);
  seen_ = content;
  table_ = file.core.macros_text(header_);
}

MacroFile::Result MacroFile::load(Core &core, const std::string &content) {
  // Put back as it was, so the same mistake later is told of again.
  if (content == seen_) refused_.reset();
  if (content == seen_ || content == refused_) return {};
  Scratch file;
  MacroError error;
  if (!file.core.load_macros(content, false, error)) {
    refused_ = content;
    return {error.line ? Load::BadLine : Load::Blank, error};
  }
  const bool changed_too = core.macros_text(header_) != table_;
  core.load_macros(content, changed_too, error);
  refused_.reset();
  seen_ = content;
  table_ = file.core.macros_text(header_);
  return {core.macros_text(header_) == table_ ? Load::Loaded : Load::Merged, {}};
}

std::optional<std::string> MacroFile::next(const Core &core,
                                           const std::optional<std::string> &content) const {
  std::string text = core.macros_text(header_);
  if (!content || is_blank(*content)) return text;
  if (content != seen_ || text == table_) return std::nullopt;
  return core.macros_text(header_, *content);
}

void MacroFile::wrote(const std::string &content) {
  refused_.reset();
  // The text of its table: it may hold more, such as the user's comments.
  resume(content);
}

std::wstring refusal(const MacroError &error) {
  const std::wstring line = std::to_wstring(error.line);
  switch (error.problem) {
    case VK_MACROS_NOT_UTF8:
      return fill(S_MACRO_NOT_UTF8, line);
    case VK_MACROS_NO_EQUALS:
      return fill(S_MACRO_NO_EQUALS, line);
    case VK_MACROS_NO_NAME:
      return fill(S_MACRO_NO_NAME, line);
    case VK_MACROS_NO_TEXT:
      return fill(S_MACRO_NO_TEXT, line);
    case VK_MACROS_SPACE:
      return fill(S_MACRO_SPACE, line);
    default:
      return fill(S_MACRO_TWICE, widen(error.name),
                  fill(S_MACRO_BOTH_LINES, std::to_wstring(error.first_line), line));
  }
}

}  // namespace vkey
