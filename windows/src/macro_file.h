// Keeps a macro file edited by hand and the table in step. The settings stay the real copy.
#pragma once

#include "core.h"

#include <optional>
#include <string>

namespace vkey {

class MacroFile {
 public:
  // Merged: the table had changed too, so it keeps its own macros beside the file's.
  enum class Load { Unchanged, Loaded, Merged, Blank, BadLine };
  struct Result {
    Load load = Load::Unchanged;
    MacroError error;  // of a BadLine
  };

  explicit MacroFile(std::string header) : header_(std::move(header)) {}

  // The file's content that the table last took or gave, as kept from an earlier run.
  void resume(const std::string &content);
  // Puts what the file holds into the table, unless the table has it or has refused it already.
  Result load(Core &core, const std::string &content);
  // Lets the next load refuse the same content again.
  void retry() { refused_.reset(); }
  // What to write to the file, which holds content or isn't there: the user's comments and order
  // stay. Nothing when the table hasn't changed since, or the file holds an edit that isn't in the
  // table.
  std::optional<std::string> next(const Core &core, const std::optional<std::string> &content) const;
  void wrote(const std::string &content);

 private:
  std::string header_;
  std::optional<std::string> seen_;  // the file's content that the table took or gave
  std::string table_;                // the text of a table with just that content
  std::optional<std::string> refused_;
};

// What to tell the user about a BadLine.
std::wstring refusal(const MacroError &error);

}  // namespace vkey
