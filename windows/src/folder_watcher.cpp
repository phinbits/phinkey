#include "folder_watcher.h"

namespace vkey {
namespace {

// A save may take several writes.
constexpr ULONGLONG kQuietMs = 300;
constexpr DWORD kChanges =
    FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE;

struct Buffer {
  alignas(DWORD) std::byte bytes[4096];
};

bool names(const Buffer &buffer, const std::wstring &wanted) {
  const std::byte *at = buffer.bytes;
  while (true) {
    const auto *entry = reinterpret_cast<const FILE_NOTIFY_INFORMATION *>(at);
    const std::wstring_view name(entry->FileName, entry->FileNameLength / sizeof(wchar_t));
    if (CompareStringOrdinal(name.data(), static_cast<int>(name.size()), wanted.c_str(), -1,
                             TRUE) == CSTR_EQUAL) {
      return true;
    }
    if (!entry->NextEntryOffset) return false;
    at += entry->NextEntryOffset;
  }
}

}  // namespace

DWORD FolderWatcher::watch(const std::filesystem::path &file, Calls calls) {
  if (watching_) return ERROR_SUCCESS;
  stop();
  const HANDLE folder = CreateFileW(
      file.parent_path().c_str(), FILE_LIST_DIRECTORY,
      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
      FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
  if (folder == INVALID_HANDLE_VALUE) return GetLastError();
  folder_.reset(folder);
  stop_.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
  read_.reset(CreateEventW(nullptr, TRUE, FALSE, nullptr));
  if (!stop_ || !read_) return GetLastError();
  name_ = file.filename().wstring();
  calls_ = std::move(calls);
  watching_ = true;
  thread_ = std::thread([this] { run(); });
  return ERROR_SUCCESS;
}

void FolderWatcher::stop() {
  if (!thread_.joinable()) return;
  SetEvent(stop_.get());
  thread_.join();
}

void FolderWatcher::run() {
  const DWORD error = follow();
  watching_ = false;
  if (error != ERROR_SUCCESS) calls_.failed(error);
}

// Returns when told to stop, or with the error that ended the watch.
DWORD FolderWatcher::follow() {
  Buffer buffer;
  OVERLAPPED pending{};
  pending.hEvent = read_.get();
  const HANDLE events[] = {stop_.get(), read_.get()};
  bool reading = false;
  ULONGLONG due = 0;  // when to tell of the last change, or 0 for none
  while (true) {
    if (!reading && !ReadDirectoryChangesW(folder_.get(), buffer.bytes, sizeof buffer.bytes, FALSE,
                                           kChanges, nullptr, &pending, nullptr)) {
      return GetLastError();
    }
    reading = true;
    const ULONGLONG now = GetTickCount64();
    const DWORD wait = !due ? INFINITE : due > now ? static_cast<DWORD>(due - now) : 0;
    const DWORD woke = WaitForMultipleObjects(2, events, FALSE, wait);
    if (woke == WAIT_TIMEOUT) {
      due = 0;
      calls_.changed();
      continue;
    }
    DWORD size = 0;
    if (woke != WAIT_OBJECT_0 + 1) {
      const DWORD error = woke == WAIT_OBJECT_0 ? ERROR_SUCCESS : GetLastError();
      CancelIo(folder_.get());
      // The buffer is ours again only once the read is over.
      GetOverlappedResult(folder_.get(), &pending, &size, TRUE);
      return error;
    }
    if (!GetOverlappedResult(folder_.get(), &pending, &size, FALSE)) return GetLastError();
    reading = false;
    // Nothing in the buffer means there was more than it holds.
    if (!size || names(buffer, name_)) due = GetTickCount64() + kQuietMs;
  }
}

}  // namespace vkey
