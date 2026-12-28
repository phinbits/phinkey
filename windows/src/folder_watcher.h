// Tells when a file has changed, by watching its folder: editors save by putting a new file in place
// of the old one. It sleeps until Windows has something to say.
#pragma once

#include "win.h"

#include <atomic>
#include <filesystem>
#include <functional>
#include <thread>

namespace vkey {

class FolderWatcher {
 public:
  struct Calls {
    std::function<void()> changed;     // after the file has been left alone for a moment
    std::function<void(DWORD)> failed;  // the watch is over
  };

  FolderWatcher() = default;
  ~FolderWatcher() { stop(); }
  FolderWatcher(const FolderWatcher &) = delete;
  FolderWatcher &operator=(const FolderWatcher &) = delete;

  // Does nothing while it is watching. Both calls come on its own thread. Returns what went wrong,
  // or ERROR_SUCCESS.
  DWORD watch(const std::filesystem::path &file, Calls calls);
  void stop();

 private:
  void run();
  DWORD follow();

  Handle folder_;
  Handle stop_;
  Handle read_;
  std::wstring name_;
  Calls calls_;
  std::atomic<bool> watching_ = false;
  std::thread thread_;
};

}  // namespace vkey
