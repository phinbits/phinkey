#include "message_thread.h"

#include <future>

namespace vkey {

std::wstring MessageThread::start(Body body) {
  std::promise<std::wstring> ready;
  std::future<std::wstring> answer = ready.get_future();
  thread_ = std::thread([this, body = std::move(body), ready = std::move(ready)]() mutable {
    MSG message;
    // Makes Windows create the queue, so that post() works from now on.
    PeekMessageW(&message, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
    id_ = GetCurrentThreadId();
    const std::wstring problem = body.begin();
    ready.set_value(problem);
    while (problem.empty() && GetMessageW(&message, nullptr, 0, 0) > 0) body.handle(message);
    body.end();
  });
  return answer.get();
}

void MessageThread::stop() {
  if (!thread_.joinable()) return;
  post(WM_QUIT);
  thread_.join();
}

}  // namespace vkey
