#pragma once

#include "wide_text.h"

#include <windows.h>

#include <memory>
#include <string>
#include <string_view>
#include <type_traits>

namespace vkey {

template <auto Function>
struct Closer {
  template <class T>
  void operator()(T *handle) const {
    Function(handle);
  }
};

using Handle = std::unique_ptr<void, Closer<CloseHandle>>;
using Icon = std::unique_ptr<std::remove_pointer_t<HICON>, Closer<DestroyIcon>>;
using Menu = std::unique_ptr<std::remove_pointer_t<HMENU>, Closer<DestroyMenu>>;
using Brush = std::unique_ptr<std::remove_pointer_t<HBRUSH>, Closer<DeleteObject>>;
using RegistryKey = std::unique_ptr<std::remove_pointer_t<HKEY>, Closer<RegCloseKey>>;
// Windows may have removed a hook already, so a failed removal means nothing.
using Hook = std::unique_ptr<std::remove_pointer_t<HHOOK>, Closer<UnhookWindowsHookEx>>;
using EventHook = std::unique_ptr<std::remove_pointer_t<HWINEVENTHOOK>, Closer<UnhookWinEvent>>;

std::string narrow(std::wstring_view text);
std::wstring lowercase(std::wstring text);

// What GetLastError() or a returned error code means, in the user's language.
std::wstring error_text(DWORD code);

}  // namespace vkey
