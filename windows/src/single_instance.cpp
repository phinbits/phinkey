#include "single_instance.h"

namespace vkey {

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

}  // namespace vkey
