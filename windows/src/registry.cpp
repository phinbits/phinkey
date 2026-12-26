#include "registry.h"

namespace vkey {
namespace {

// Longest key name Windows allows. Value names may be longer; the ones read here are not.
constexpr DWORD kMaxName = 256;

RegistryKey open(HKEY root, const std::wstring &key) {
  HKEY opened = nullptr;
  if (RegOpenKeyExW(root, key.c_str(), 0, KEY_READ, &opened) != ERROR_SUCCESS) return nullptr;
  return RegistryKey(opened);
}

using Enumerate = LSTATUS (*)(HKEY key, DWORD index, wchar_t *name, DWORD *size);

std::vector<std::wstring> list(HKEY root, const std::wstring &path, Enumerate next) {
  std::vector<std::wstring> names;
  const RegistryKey key = open(root, path);
  if (!key) return names;
  for (DWORD index = 0;; ++index) {
    wchar_t name[kMaxName];
    DWORD size = kMaxName;
    const LSTATUS status = next(key.get(), index, name, &size);
    if (status == ERROR_MORE_DATA) continue;
    if (status != ERROR_SUCCESS) return names;
    names.emplace_back(name, size);
  }
}

}  // namespace

std::optional<std::wstring> read_registry(HKEY root, const std::wstring &key,
                                          const std::wstring &name) {
  std::wstring value(1024, L'\0');
  DWORD bytes = static_cast<DWORD>(value.size() * sizeof(wchar_t));
  const LSTATUS status = RegGetValueW(root, key.c_str(), name.c_str(), RRF_RT_REG_SZ, nullptr,
                                      value.data(), &bytes);
  if (status != ERROR_SUCCESS) return std::nullopt;
  value.resize(wcsnlen(value.c_str(), value.size()));
  return value;
}

std::optional<DWORD> read_registry_number(HKEY root, const std::wstring &key,
                                          const std::wstring &name) {
  DWORD value = 0;
  DWORD bytes = sizeof value;
  const LSTATUS status =
      RegGetValueW(root, key.c_str(), name.c_str(), RRF_RT_REG_DWORD, nullptr, &value, &bytes);
  return status == ERROR_SUCCESS ? std::optional(value) : std::nullopt;
}

std::vector<std::wstring> registry_keys(HKEY root, const std::wstring &key) {
  return list(root, key, [](HKEY opened, DWORD index, wchar_t *name, DWORD *size) {
    return RegEnumKeyExW(opened, index, name, size, nullptr, nullptr, nullptr, nullptr);
  });
}

std::vector<std::wstring> registry_names(HKEY root, const std::wstring &key) {
  return list(root, key, [](HKEY opened, DWORD index, wchar_t *name, DWORD *size) {
    return RegEnumValueW(opened, index, name, size, nullptr, nullptr, nullptr, nullptr);
  });
}

LSTATUS write_registry(HKEY key, const wchar_t *name, const std::optional<std::wstring> &value) {
  if (!value) {
    const LSTATUS status = RegDeleteValueW(key, name);
    return status == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : status;
  }
  const DWORD bytes = static_cast<DWORD>((value->size() + 1) * sizeof(wchar_t));
  return RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE *>(value->c_str()),
                        bytes);
}

}  // namespace vkey
