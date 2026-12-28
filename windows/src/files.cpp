#include "files.h"

#include "strings.h"

#include <shobjidl.h>

namespace vkey {
namespace {

constexpr LONGLONG kLargestFile = 16 << 20;

// Unchanged unless it starts with the mark of UTF-16.
std::string as_utf8(std::string content) {
  const bool big = content.starts_with("\xFE\xFF");
  if (!big && !content.starts_with("\xFF\xFE")) return content;
  std::wstring wide;
  for (size_t at = 2; at + 1 < content.size(); at += 2) {
    const auto first = static_cast<unsigned char>(content[at]);
    const auto second = static_cast<unsigned char>(content[at + 1]);
    wide += static_cast<wchar_t>(big ? first << 8 | second : second << 8 | first);
  }
  return narrow(wide);
}

struct Release {
  void operator()(IUnknown *object) const { object->Release(); }
};

HRESULT set_up(IFileDialog &dialog, PickFor purpose) {
  const COMDLG_FILTERSPEC type{S_SETTINGS_FILES, L"*.json"};
  HRESULT result = dialog.SetFileTypes(1, &type);
  if (SUCCEEDED(result)) result = dialog.SetDefaultExtension(L"json");
  if (FAILED(result)) return result;
  return purpose == PickFor::Export ? dialog.SetFileName(S_SETTINGS_FILE_NAME)
                                    : dialog.SetTitle(S_IMPORT_TITLE);
}

HRESULT ask(PickFor purpose, std::filesystem::path &picked) {
  const CLSID &kind = purpose == PickFor::Export ? CLSID_FileSaveDialog : CLSID_FileOpenDialog;
  IFileDialog *made = nullptr;
  HRESULT result = CoCreateInstance(kind, nullptr, CLSCTX_INPROC_SERVER, IID_IFileDialog,
                                    reinterpret_cast<void **>(&made));
  if (FAILED(result)) return result;
  const std::unique_ptr<IFileDialog, Release> dialog(made);
  result = set_up(*dialog, purpose);
  if (SUCCEEDED(result)) result = dialog->Show(nullptr);
  if (FAILED(result)) return result;
  IShellItem *chosen = nullptr;
  result = dialog->GetResult(&chosen);
  if (FAILED(result)) return result;
  const std::unique_ptr<IShellItem, Release> item(chosen);
  wchar_t *path = nullptr;
  result = item->GetDisplayName(SIGDN_FILESYSPATH, &path);
  if (FAILED(result)) return result;
  picked = path;
  CoTaskMemFree(path);
  return result;
}

}  // namespace

DWORD read_file(const std::filesystem::path &path, std::string &content) {
  const HANDLE opened = CreateFileW(path.c_str(), GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL, nullptr);
  if (opened == INVALID_HANDLE_VALUE) return GetLastError();
  const Handle file(opened);
  LARGE_INTEGER size{};
  if (!GetFileSizeEx(file.get(), &size)) return GetLastError();
  if (size.QuadPart > kLargestFile) return ERROR_FILE_TOO_LARGE;
  content.resize(static_cast<size_t>(size.QuadPart));
  DWORD read = 0;
  if (!ReadFile(file.get(), content.data(), static_cast<DWORD>(content.size()), &read, nullptr)) {
    return GetLastError();
  }
  content.resize(read);
  content = as_utf8(std::move(content));
  return ERROR_SUCCESS;
}

std::optional<std::filesystem::path> pick_settings_file(PickFor purpose, std::wstring &problem) {
  std::filesystem::path picked;
  const HRESULT result = ask(purpose, picked);
  if (SUCCEEDED(result)) return picked;
  if (result != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
    problem = error_text(static_cast<DWORD>(result));
  }
  return std::nullopt;
}

}  // namespace vkey
