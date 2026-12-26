#pragma once

#include "win.h"

#include <functional>
#include <thread>

namespace vkey {

// A thread with a message loop, which Windows needs to deliver hooks and window events.
class MessageThread {
 public:
  struct Body {
    std::function<std::wstring()> begin;  // returns what went wrong, or an empty string
    std::function<void(const MSG &)> handle;
    std::function<void()> end;
  };

  ~MessageThread() { stop(); }

  // Waits for begin, and returns its answer.
  std::wstring start(Body body);
  void post(UINT message) { PostThreadMessageW(id_, message, 0, 0); }
  void stop();

 private:
  std::thread thread_;
  DWORD id_ = 0;
};

}  // namespace vkey
