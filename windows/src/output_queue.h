// Sends key events in order: at once when it can, from a worker thread when they need pauses.
#pragma once

#include "key_event.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <span>
#include <thread>
#include <vector>

namespace vkey {

// The most events sent in one go. Longer edits go to the worker, because each event runs the hook
// again and a hook that takes too long is removed by Windows.
inline constexpr size_t kMaxBatch = 256;

class OutputQueue {
 public:
  struct Host {
    std::function<void(std::span<const KeyEvent>)> send;
    std::function<void(uint32_t ms)> pause;
    std::function<uintptr_t()> front;  // the window in front, never kAnyWindow
  };

  // For keys that go to whatever is in front when their turn comes, as real ones do.
  static constexpr uintptr_t kAnyWindow = 0;

  struct Way {
    uint32_t delay_ms = 0;
    // An edit is only right in the window it was made for, and stops when another one is in front.
    uintptr_t window = kAnyWindow;
  };

  explicit OutputQueue(Host host);
  // Sends what is left without pauses, so no key is lost and no modifier stays down.
  ~OutputQueue();
  OutputQueue(const OutputQueue &) = delete;
  OutputQueue &operator=(const OutputQueue &) = delete;

  // While true, every key must go through write() to stay behind the ones waiting.
  bool busy() const;

  // Only one thread may call this.
  void write(std::span<const KeyEvent> events, Way way);

 private:
  struct Item {
    KeyEvent event;
    Way way;
  };

  void run();
  void send_batch(std::vector<KeyEvent> &batch, uintptr_t window);
  Way take_batch(std::vector<KeyEvent> &batch);

  Host host_;
  mutable std::mutex mutex_;
  std::condition_variable changed_;
  std::deque<Item> items_;
  bool busy_ = false;
  bool stopping_ = false;
  std::thread worker_;
};

}  // namespace vkey
