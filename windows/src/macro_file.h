// Keeps a macro file edited by hand and the table in step. The settings stay the real copy.
#pragma once

#include "core.h"

#include <optional>
#include <string>

namespace vkey {

class MacroFile {
 public:
  enum class Load { Unchanged, Loaded, Blank, BadLine };
  struct Result {
    Load load = Load::Unchanged;
    uint32_t line = 0;  // of a BadLine
  };

  explicit MacroFile(std::string header) : header_(std::move(header)) {}

  // Puts what the file holds into the table, unless the table has it or has refused it already.
  Result load(Core &core, const std::string &content);
  // Lets the next load refuse the same content again.
  void retry() { refused_.reset(); }
  // The file is older than the settings, so it may be written over unless it has a bad line.
  void stale(const std::string &content);
  // What to write to the file, which holds content or isn't there. Nothing when the table hasn't
  // changed since, or the file holds an edit that isn't in the table.
  std::optional<std::string> next(const Core &core, const std::optional<std::string> &content) const;
  void wrote(const std::string &content);

 private:
  std::string header_;
  std::optional<std::string> seen_;  // the file's content that the table took or gave
  std::string table_;                // the table's own text at that time
  std::optional<std::string> refused_;
};

}  // namespace vkey
