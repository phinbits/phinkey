// What the program does, for finding faults. Never what is typed.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

namespace vkey {

// The log lies beside the settings file.
inline std::filesystem::path log_path(std::filesystem::path settings_path) {
  return settings_path.replace_filename("debug.log");
}

inline bool has_log(const std::filesystem::path &settings_path) {
  std::error_code ignored;
  return std::filesystem::exists(log_path(settings_path), ignored);
}

class DebugLog {
 public:
  // The file and the one before it each stay under this, about 1 MB together.
  static constexpr size_t kMaxFileBytes = 512 * 1024;

  explicit DebugLog(std::filesystem::path path, size_t max_bytes = kMaxFileBytes);
  // Writes what is still waiting.
  ~DebugLog();
  DebugLog(const DebugLog &) = delete;
  DebugLog &operator=(const DebugLog &) = delete;

  void enable(bool enabled) { enabled_ = enabled; }
  // Returns at once, whatever the disk is doing. Safe from any thread.
  void write(std::string line);

 private:
  struct Line {
    std::chrono::system_clock::time_point at;
    std::string text;
  };
  // More than this waiting means the disk is stuck, and new lines are dropped.
  static constexpr size_t kMaxWaiting = 1000;

  void run();
  void append(const Line &line);

  const std::filesystem::path path_;
  const size_t max_bytes_;
  std::atomic<bool> enabled_ = false;
  std::mutex mutex_;
  std::condition_variable changed_;
  std::deque<Line> waiting_;
  bool stopping_ = false;
  std::thread worker_;
};

}  // namespace vkey
