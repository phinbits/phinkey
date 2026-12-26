#pragma once

#include "win.h"

namespace vkey {

// Held by the one running copy. Two would edit the same keys.
class SingleInstance {
 public:
  // Waits this long for another copy to quit.
  explicit SingleInstance(DWORD wait_ms);
  ~SingleInstance();
  SingleInstance(const SingleInstance &) = delete;
  SingleInstance &operator=(const SingleInstance &) = delete;

  bool alone() const { return owned_; }

 private:
  Handle mutex_;
  bool owned_ = false;
};

}  // namespace vkey
