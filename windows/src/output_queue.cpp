#include "output_queue.h"

#include "modifiers.h"

namespace vkey {
namespace {

bool is_release_of(const KeyEvent &next, const KeyEvent &event) {
  return !event.up && next.up && next.vk == event.vk && next.scan == event.scan;
}

}  // namespace

OutputQueue::OutputQueue(Host host) : host_(std::move(host)), worker_([this] { run(); }) {}

OutputQueue::~OutputQueue() {
  {
    std::lock_guard lock(mutex_);
    stopping_ = true;
  }
  changed_.notify_one();
  worker_.join();
}

bool OutputQueue::busy() const {
  std::lock_guard lock(mutex_);
  return busy_;
}

void OutputQueue::write(std::span<const KeyEvent> events, Way way) {
  if (events.empty()) return;
  {
    std::lock_guard lock(mutex_);
    if (busy_ || way.delay_ms > 0 || events.size() > kMaxBatch) {
      for (size_t i = 0; i < events.size(); ++i) {
        const bool held = i + 1 < events.size() && is_release_of(events[i + 1], events[i]);
        items_.push_back({events[i], {held ? 0 : way.delay_ms, way.window}});
      }
      busy_ = true;
      changed_.notify_one();
      return;
    }
  }
  // Unlocked, because sending runs the hook, which asks busy().
  host_.send(events);
}

void OutputQueue::run() {
  std::vector<KeyEvent> batch;
  std::unique_lock lock(mutex_);
  for (;;) {
    changed_.wait(lock, [this] { return stopping_ || !items_.empty(); });
    if (items_.empty()) return;
    const Way way = take_batch(batch);
    const bool hurry = stopping_;
    lock.unlock();
    send_batch(batch, way.window);
    if (way.delay_ms > 0 && !hurry) host_.pause(way.delay_ms);
    lock.lock();
    if (items_.empty()) busy_ = false;
  }
}

// Takes events for one window, up to the next pause.
OutputQueue::Way OutputQueue::take_batch(std::vector<KeyEvent> &batch) {
  batch.clear();
  Way way{0, items_.front().way.window};
  while (!items_.empty() && items_.front().way.window == way.window && way.delay_ms == 0 &&
         batch.size() < kMaxBatch) {
    batch.push_back(items_.front().event);
    way.delay_ms = items_.front().way.delay_ms;
    items_.pop_front();
  }
  return way;
}

// When the window has changed, releases and modifiers are still sent, or a key would stay down.
void OutputQueue::send_batch(std::vector<KeyEvent> &batch, uintptr_t window) {
  if (window != kAnyWindow && window != host_.front()) {
    std::erase_if(batch, [](const KeyEvent &key) { return !key.up && !modifier_bit(key.vk); });
  }
  if (!batch.empty()) host_.send(batch);
}

}  // namespace vkey
