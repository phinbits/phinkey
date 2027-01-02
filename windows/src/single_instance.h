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

// How a copy that quits for an update tells the one waiting in its place that the user asked for the
// restart. Not an argument of that one: the user may ask after it was started.
class AskedRestart {
 public:
  // The new copy makes it before it waits, so that it is there to be set, and drops it once read.
  AskedRestart();
  bool is_set() const;
  // The old copy, right before it quits.
  static void set();

 private:
  Handle event_;
};

}  // namespace vkey
