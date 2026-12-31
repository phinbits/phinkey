// Which of the two programs is being built: PhinKey.exe with -DPHINKEY_GUI, which holds the settings
// window, or PhinKeyLite.exe without it.
#pragma once

namespace vkey {

#ifdef PHINKEY_GUI
inline constexpr bool kHasWindow = true;
#else
inline constexpr bool kHasWindow = false;
#endif

// The title of PhinKey.exe's hidden main window, by which a second copy knows which one is running.
// PhinKeyLite.exe's is the app's name.
inline constexpr wchar_t kGuiWindowTitle[] = L"VKey.WithWindow";

// Starts PhinKey.exe as the settings window instead of as the keyboard.
inline constexpr wchar_t kWindowArgument[] = L"--window";

// Starts PhinKey.exe without showing the window, as when the computer starts.
inline constexpr wchar_t kQuietArgument[] = L"--tray";

}  // namespace vkey
