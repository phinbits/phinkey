#pragma once

#include "win.h"

namespace vkey {

// Held by the one running copy. Two would edit the same keys.
class SingleInstance {
 public:
  SingleInstance();
  ~SingleInstance();
  SingleInstance(const SingleInstance &) = delete;
  SingleInstance &operator=(const SingleInstance &) = delete;

  // Waits this long for another copy to quit. Returns whether we are now the only one.
  bool wait(DWORD wait_ms);

 private:
  Handle mutex_;
  bool owned_ = false;
};

}  // namespace vkey
