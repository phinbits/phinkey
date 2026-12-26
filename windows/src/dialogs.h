// The system's own windows for messages, files and colours.
#pragma once

#include "win.h"

#include <cstdint>
#include <optional>

namespace vkey {

void show_problem(HWND owner, const std::wstring &text);
void show_message(HWND owner, const std::wstring &text);

struct FileQuestion {
  const wchar_t *title;
  const wchar_t *filter;
};
std::optional<std::wstring> pick_file(HWND owner, const FileQuestion &question);
// Asks before overwriting. The filter's extension is added to a name without one.
std::optional<std::wstring> pick_save_file(HWND owner, const FileQuestion &question,
                                           const wchar_t *suggested);
// A yes or no question whose default is no.
bool confirm(HWND owner, const std::wstring &text);

// Takes and returns 0xRRGGBB.
std::optional<uint32_t> pick_color(HWND owner, uint32_t initial);

}  // namespace vkey
