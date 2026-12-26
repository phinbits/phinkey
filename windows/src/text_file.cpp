#include "text_file.h"

#include "strings.h"

namespace vkey {
namespace {

constexpr LONGLONG kMaxFileBytes = 16 << 20;

FileText read_file(const std::wstring &path) {
  const HANDLE raw = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (raw == INVALID_HANDLE_VALUE) return {{}, fill(S_READ_FAILED, error_text(GetLastError()))};
  const Handle file(raw);
  LARGE_INTEGER size{};
  if (!GetFileSizeEx(raw, &size)) return {{}, fill(S_READ_FAILED, error_text(GetLastError()))};
  if (size.QuadPart > kMaxFileBytes) return {{}, S_FILE_TOO_BIG};
  std::string bytes(static_cast<size_t>(size.QuadPart), '\0');
  DWORD read = 0;
  if (!ReadFile(raw, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr)) {
    return {{}, fill(S_READ_FAILED, error_text(GetLastError()))};
  }
  bytes.resize(read);
  return {std::move(bytes), {}};
}

std::string from_utf16(std::string_view bytes, bool big_endian) {
  std::wstring text;
  for (size_t i = 0; i + 1 < bytes.size(); i += 2) {
    const auto first = static_cast<BYTE>(bytes[i]), second = static_cast<BYTE>(bytes[i + 1]);
    text += static_cast<wchar_t>(big_endian ? MAKEWORD(second, first) : MAKEWORD(first, second));
  }
  return narrow(text);
}

bool is_text(const std::string &utf8) {
  const int size = static_cast<int>(utf8.size());
  return size == 0 || (utf8.find('\0') == std::string::npos &&
                       MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), size,
                                           nullptr, 0) > 0);
}

}  // namespace

FileText read_text_file(const std::wstring &path) {
  FileText file = read_file(path);
  const std::string_view bytes = file.utf8;
  if (bytes.starts_with("\xFF\xFE") || bytes.starts_with("\xFE\xFF")) {
    file.utf8 = from_utf16(bytes.substr(2), bytes[0] == '\xFE');
  } else if (bytes.starts_with("\xEF\xBB\xBF")) {
    file.utf8.erase(0, 3);
  }
  if (file.problem.empty() && !is_text(file.utf8)) file.problem = S_NOT_TEXT;
  return file;
}

}  // namespace vkey
