// Whole files, and the dialogs that pick them.
#pragma once

#include "win.h"

#include <filesystem>
#include <optional>

namespace vkey {

// Content in UTF-16, as Notepad may save it, comes back as UTF-8. Fails with a sharing violation while another program is writing the file. Returns ERROR_SUCCESS
// or what went wrong.
DWORD read_file(const std::filesystem::path &path, std::string &content);

enum class PickFor { Export, Import };

// Waits for the user. Nothing when cancelled, or when problem says why no dialog came.
std::optional<std::filesystem::path> pick_settings_file(PickFor purpose, std::wstring &problem);

}  // namespace vkey
