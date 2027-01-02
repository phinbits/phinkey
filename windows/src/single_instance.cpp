#include "single_instance.h"

namespace vkey {
namespace {
constexpr const wchar_t *kAskedRestart = L"Local\\VKey.AskedRestart";
}  // namespace

SingleInstance::SingleInstance()
    : mutex_(CreateMutexW(nullptr, FALSE, L"Local\\VKey.SingleInstance")) {}

bool SingleInstance::wait(DWORD wait_ms) {
  // We are refused the mutex of a copy that runs as administrator, so that copy is running.
  if (!mutex_) {
    // Nothing to wait on then, so a wait without end is none.
    Sleep(wait_ms == INFINITE ? 0 : wait_ms);
    return false;
  }
  const DWORD result = WaitForSingleObject(mutex_.get(), wait_ms);
  owned_ = result == WAIT_OBJECT_0 || result == WAIT_ABANDONED;
  return owned_;
}

SingleInstance::~SingleInstance() {
  if (owned_) ReleaseMutex(mutex_.get());
}

AskedRestart::AskedRestart() : event_(CreateEventW(nullptr, TRUE, FALSE, kAskedRestart)) {}

bool AskedRestart::is_set() const {
  return event_ && WaitForSingleObject(event_.get(), 0) == WAIT_OBJECT_0;
}

void AskedRestart::set() {
  const Handle event(OpenEventW(EVENT_MODIFY_STATE, FALSE, kAskedRestart));
  if (event) SetEvent(event.get());
}

}  // namespace vkey
