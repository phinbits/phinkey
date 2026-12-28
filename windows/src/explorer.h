// Opens things through Explorer, which runs as the user even when we run as administrator.
#pragma once

#include <filesystem>
#include <string>

namespace vkey {

// With the program the user chose for this kind of file. Returns what went wrong, or an empty
// string.
std::wstring open_file(const std::filesystem::path &file);
// Returns what went wrong, or an empty string.
std::wstring show_log(const std::filesystem::path &settings_path);

}  // namespace vkey
