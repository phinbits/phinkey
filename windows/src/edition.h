// Which of the two programs is being built: VNKey.exe, or VNKeyGUI.exe with -DVNKEY_GUI, which also
// holds the settings window.
#pragma once

namespace vkey {

#ifdef VNKEY_GUI
inline constexpr bool kHasWindow = true;
#else
inline constexpr bool kHasWindow = false;
#endif

// The title of VNKeyGUI's hidden main window, by which a second copy knows which one is running.
// VNKey.exe's is its name.
inline constexpr wchar_t kGuiWindowTitle[] = L"VKey.WithWindow";

// Starts VNKeyGUI.exe as the settings window instead of as the keyboard.
inline constexpr wchar_t kWindowArgument[] = L"--window";

// Starts VNKeyGUI.exe without showing the window, as when the computer starts.
inline constexpr wchar_t kQuietArgument[] = L"--tray";

}  // namespace vkey
