// Which of the two programs is being built: PhinKey.exe, or PhinKeyGUI.exe with -DPHINKEY_GUI, which also
// holds the settings window.
#pragma once

namespace vkey {

#ifdef PHINKEY_GUI
inline constexpr bool kHasWindow = true;
#else
inline constexpr bool kHasWindow = false;
#endif

// The title of PhinKeyGUI's hidden main window, by which a second copy knows which one is running.
// PhinKey.exe's is its name.
inline constexpr wchar_t kGuiWindowTitle[] = L"VKey.WithWindow";

// Starts PhinKeyGUI.exe as the settings window instead of as the keyboard.
inline constexpr wchar_t kWindowArgument[] = L"--window";

// Starts PhinKeyGUI.exe without showing the window, as when the computer starts.
inline constexpr wchar_t kQuietArgument[] = L"--tray";

}  // namespace vkey
