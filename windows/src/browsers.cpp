#include "browsers.h"

#include "command_line.h"
#include "registry.h"

#include <algorithm>

namespace vkey {
namespace {

constexpr const wchar_t *kOpenCommand = L"\\shell\\open\\command";

bool opens_with(HKEY root, const std::wstring &key, const std::wstring &executable) {
  const std::optional<std::wstring> command = read_registry(root, key + kOpenCommand, L"");
  return command && lowercase(command_executable(*command)) == executable;
}

bool in_start_menu_browsers(HKEY root, const std::wstring &executable) {
  const std::wstring clients = L"Software\\Clients\\StartMenuInternet";
  return std::ranges::any_of(registry_keys(root, clients), [&](const std::wstring &client) {
    return opens_with(root, clients + L'\\' + client, executable);
  });
}

bool in_registered_applications(HKEY root, const std::wstring &executable) {
  const std::wstring applications = L"Software\\RegisteredApplications";
  return std::ranges::any_of(registry_names(root, applications), [&](const std::wstring &name) {
    const std::optional<std::wstring> capabilities = read_registry(root, applications, name);
    if (!capabilities) return false;
    const std::optional<std::wstring> handler =
        read_registry(root, *capabilities + L"\\URLAssociations", L"http");
    return handler && opens_with(HKEY_CLASSES_ROOT, *handler, executable);
  });
}

}  // namespace

bool Browsers::contains(const std::wstring &executable) {
  if (executable.empty()) return false;
  const auto [entry, is_new] = known_.try_emplace(executable, false);
  if (is_new) {
    entry->second = std::ranges::any_of(
        std::initializer_list<HKEY>{HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}, [&](HKEY root) {
          return in_start_menu_browsers(root, executable) ||
                 in_registered_applications(root, executable);
        });
  }
  return entry->second;
}

}  // namespace vkey
