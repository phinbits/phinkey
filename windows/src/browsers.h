#pragma once

#include <map>
#include <string>

namespace vkey {

// Knows a browser by what it registered with Windows, not by its name. Web apps run the browser's
// own executable, so they are covered too.
class Browsers {
 public:
  // Reads the registry the first time it sees a name.
  bool contains(const std::wstring &executable);

 private:
  std::map<std::wstring, bool> known_;
};

}  // namespace vkey
