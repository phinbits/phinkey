#pragma once

#include "win.h"

#include <optional>
#include <utility>
#include <vector>

namespace vkey {

// Missing keys and values are normal here, so reading returns nothing instead of an error.
std::optional<std::wstring> read_registry(HKEY root, const std::wstring &key,
                                          const std::wstring &name);
std::optional<DWORD> read_registry_number(HKEY root, const std::wstring &key,
                                          const std::wstring &name);
std::vector<std::wstring> registry_keys(HKEY root, const std::wstring &key);
std::vector<std::wstring> registry_names(HKEY root, const std::wstring &key);

// Writes a value, or removes it when there is none. Returns an error code, ERROR_SUCCESS if done.
LSTATUS write_registry(HKEY key, const wchar_t *name, const std::optional<std::wstring> &value);

}  // namespace vkey
