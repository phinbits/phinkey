#include "settings_port.h"

#include "core.h"

#include <optional>
#include <string_view>

namespace vkey {
namespace {

constexpr ULONG_PTR kRequest = 0x564B5301;
constexpr ULONG_PTR kReply = 0x564B5302;
constexpr UINT kReplyTimeoutMs = 2000;

std::optional<Question> read_question(const COPYDATASTRUCT &copy) {
  if (copy.dwData != kRequest || !copy.lpData) return {};
  const std::string_view text(static_cast<const char *>(copy.lpData), copy.cbData);
  const size_t first = text.find('\n');
  if (first == text.npos) return {};
  const size_t second = text.find('\n', first + 1);
  if (second == text.npos) return {};
  return Question{std::string(text.substr(0, first)),
                  std::string(text.substr(first + 1, second - first - 1)),
                  std::string(text.substr(second + 1))};
}

}  // namespace

std::string json_answer(const std::string &value) {
  return "{\"value\":" + (value.empty() ? "null" : value) + "}";
}

std::string json_error(const std::string &problem) {
  return "{\"error\":" + json_quote(problem) + "}";
}

LRESULT answer_question(HWND asker, const COPYDATASTRUCT &copy, const Answer &answer) {
  const std::optional<Question> question = read_question(copy);
  if (!question) return FALSE;
  std::string text = answer(*question);
  COPYDATASTRUCT reply{kReply, static_cast<DWORD>(text.size()), text.data()};
  SendMessageTimeoutW(asker, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&reply), SMTO_ABORTIFHUNG,
                      kReplyTimeoutMs, nullptr);
  return TRUE;
}

}  // namespace vkey
