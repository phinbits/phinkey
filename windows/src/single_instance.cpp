#include "single_instance.h"

namespace vkey {

SingleInstance::SingleInstance(DWORD wait_ms)
    : mutex_(CreateMutexW(nullptr, FALSE, L"Local\\VKey.SingleInstance")) {
  // We are refused the mutex of a copy that runs as administrator, so that copy is running.
  if (!mutex_) return;
  const DWORD result = WaitForSingleObject(mutex_.get(), wait_ms);
  owned_ = result == WAIT_OBJECT_0 || result == WAIT_ABANDONED;
}

SingleInstance::~SingleInstance() {
  if (owned_) ReleaseMutex(mutex_.get());
}

}  // namespace vkey
