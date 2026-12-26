#include "process_info.h"

#include "command_line.h"

#include <tlhelp32.h>

#include <optional>

namespace vkey {
namespace {

Handle open_token(HANDLE process) {
  HANDLE token = nullptr;
  if (!OpenProcessToken(process, TOKEN_QUERY, &token)) return nullptr;
  return Handle(token);
}

std::optional<DWORD> integrity_level(HANDLE process) {
  const Handle token = open_token(process);
  if (!token) return std::nullopt;
  alignas(TOKEN_MANDATORY_LABEL) BYTE buffer[sizeof(TOKEN_MANDATORY_LABEL) + SECURITY_MAX_SID_SIZE];
  DWORD size = 0;
  if (!GetTokenInformation(token.get(), TokenIntegrityLevel, buffer, sizeof buffer, &size)) {
    return std::nullopt;
  }
  const PSID sid = reinterpret_cast<const TOKEN_MANDATORY_LABEL *>(buffer)->Label.Sid;
  const DWORD last = *GetSidSubAuthorityCount(sid) - 1u;
  return *GetSidSubAuthority(sid, last);
}

std::wstring image_name(HANDLE process) {
  std::wstring path(1024, L'\0');
  DWORD size = static_cast<DWORD>(path.size());
  if (!QueryFullProcessImageNameW(process, 0, path.data(), &size)) return {};
  path.resize(size);
  return lowercase(base_name(path));
}

}  // namespace

ProcessInfo describe_process(DWORD id) {
  const Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id));
  if (!process) return {{}, GetLastError() == ERROR_ACCESS_DENIED};
  static const std::optional<DWORD> ours = integrity_level(GetCurrentProcess());
  const std::optional<DWORD> theirs = integrity_level(process.get());
  // A process whose level we may not read is one with more rights than ours.
  return {image_name(process.get()), !theirs || (ours && *theirs > *ours)};
}

std::vector<std::wstring> running_programs() {
  std::vector<std::wstring> names;
  const HANDLE raw = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (raw == INVALID_HANDLE_VALUE) return names;
  const Handle snapshot(raw);
  PROCESSENTRY32W entry{};
  entry.dwSize = sizeof entry;
  for (BOOL more = Process32FirstW(raw, &entry); more; more = Process32NextW(raw, &entry)) {
    names.push_back(lowercase(entry.szExeFile));
  }
  return names;
}

std::wstring own_path() {
  std::wstring path(MAX_PATH, L'\0');
  for (;;) {
    const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (size < path.size()) {
      path.resize(size);
      return path;
    }
    path.resize(path.size() * 2);
  }
}

bool is_elevated() {
  const Handle token = open_token(GetCurrentProcess());
  TOKEN_ELEVATION elevation{};
  DWORD size = 0;
  return token &&
         GetTokenInformation(token.get(), TokenElevation, &elevation, sizeof elevation, &size) &&
         elevation.TokenIsElevated;
}

}  // namespace vkey
