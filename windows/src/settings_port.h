// Lets the settings window, which runs as a process of its own, read and change the settings.
// It asks with WM_COPYDATA: a command, a path and a value, one line each. The answer comes the same
// way, before the question returns. See settings/src/agent_windows.rs.
#pragma once

#include "win.h"

#include <functional>
#include <string>

namespace vkey {

struct Question {
  std::string command;
  std::string path;   // JSON
  std::string value;  // JSON
};

// What the program does with a question. The result is JSON: an object with a value or an error.
using Answer = std::function<std::string(const Question &)>;

std::string json_answer(const std::string &value);
std::string json_error(const std::string &problem);

// Returns nothing when the message is no question, as other programs send this kind too.
LRESULT answer_question(HWND asker, const COPYDATASTRUCT &copy, const Answer &answer);

}  // namespace vkey
