#include "injector.h"

#include "output_queue.h"
#include "win.h"

#include <algorithm>
#include <array>

namespace vkey {
namespace {

INPUT to_input(const KeyEvent &event) {
  INPUT input{};
  input.type = INPUT_KEYBOARD;
  input.ki.wVk = event.vk;
  input.ki.wScan = event.scan;
  input.ki.dwFlags = (event.vk == 0 ? KEYEVENTF_UNICODE : 0u) |
                     (event.extended ? KEYEVENTF_EXTENDEDKEY : 0u) |
                     (event.up ? KEYEVENTF_KEYUP : 0u);
  input.ki.dwExtraInfo = static_cast<ULONG_PTR>(kOwnInput);
  return input;
}

// Goes on after a partial send, so a modifier that was let go is always pressed again.
bool send_all(std::span<INPUT> inputs) {
  while (!inputs.empty()) {
    const UINT sent = SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
    if (sent == 0) return false;
    inputs = inputs.subspan(sent);
  }
  return true;
}

}  // namespace

bool inject(std::span<const KeyEvent> events) {
  std::array<INPUT, kMaxBatch> inputs;
  while (!events.empty()) {
    const size_t count = std::min(events.size(), inputs.size());
    std::transform(events.begin(), events.begin() + static_cast<std::ptrdiff_t>(count),
                   inputs.begin(), to_input);
    if (!send_all(std::span(inputs).first(count))) return false;
    events = events.subspan(count);
  }
  return true;
}

}  // namespace vkey
