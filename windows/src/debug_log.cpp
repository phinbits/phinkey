#include "debug_log.h"

#include <ctime>
#include <fstream>

namespace vkey {

DebugLog::DebugLog(std::filesystem::path path, size_t max_bytes)
    : path_(std::move(path)), max_bytes_(max_bytes), worker_([this] { run(); }) {}

DebugLog::~DebugLog() {
  {
    std::lock_guard lock(mutex_);
    stopping_ = true;
  }
  changed_.notify_one();
  worker_.join();
}

void DebugLog::write(std::string line) {
  if (!enabled_) return;
  {
    std::lock_guard lock(mutex_);
    if (waiting_.size() >= kMaxWaiting) return;
    waiting_.push_back({std::chrono::system_clock::now(), std::move(line)});
  }
  changed_.notify_one();
}

void DebugLog::run() {
  std::unique_lock lock(mutex_);
  for (;;) {
    changed_.wait(lock, [this] { return stopping_ || !waiting_.empty(); });
    if (waiting_.empty()) return;
    const Line line = std::move(waiting_.front());
    waiting_.pop_front();
    lock.unlock();
    append(line);
    lock.lock();
  }
}

// A log that can't be written is left alone: there is nowhere else to say so.
void DebugLog::append(const Line &line) {
  const std::time_t seconds = std::chrono::system_clock::to_time_t(line.at);
  char time[32] = {};
  // Only this thread calls localtime.
  std::strftime(time, sizeof time, "%Y-%m-%d %H:%M:%S ", std::localtime(&seconds));
  const std::string text = time + line.text + '\n';
  std::error_code error;
  const auto size = std::filesystem::file_size(path_, error);
  if (!error && size + text.size() > max_bytes_) {
    std::filesystem::path old = path_;
    old += ".old";
    std::filesystem::rename(path_, old, error);
  }
  std::ofstream(path_, std::ios::app | std::ios::binary) << text;
}

}  // namespace vkey
