#pragma once

#include "win.h"

namespace vkey {

struct FileText {
  std::string utf8;
  std::wstring problem;  // what to tell the user, empty when the text was read
};

// Reads a UTF-8 or UTF-16 file, without its byte order mark.
FileText read_text_file(const std::wstring &path);

}  // namespace vkey
