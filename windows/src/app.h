// The program: owns every part, and its hidden window ties them together.
#pragma once

#include "core.h"
#include "debug_log.h"
#include "foreground.h"
#include "hook_thread.h"
#include "icon_cache.h"
#include "json.h"
#include "key_router.h"
#include "output_queue.h"
#include "settings_file.h"
#include "settings_port.h"
#include "settings_window.h"
#include "tray_icon.h"
#include "windows_keyboard.h"

namespace vkey {

// Sent by a second copy of the program before it quits.
inline constexpr UINT kShowSettingsMessage = WM_APP + 2;
// Tries again to show a tray icon the taskbar didn't take.
inline constexpr UINT_PTR kTrayTimer = 2;
// Ends a recording whose window never said that it was over.
inline constexpr UINT_PTR kRecordingTimer = 3;

class App {
 public:
  explicit App(const std::wstring &settings_path);
  App(const App &) = delete;
  App &operator=(const App &) = delete;

  int run();

 private:
  static LRESULT CALLBACK on_message(HWND window, UINT message, WPARAM wide, LPARAM data);
  LRESULT handle(UINT message, WPARAM wide, LPARAM data);

  void create_window();
  void start();
  void close();
  void on_taskbar_created();
  void send(std::span<const KeyEvent> events);

  void on_tray(WPARAM wide, LPARAM data);
  void on_timer(WPARAM timer);
  void on_session_change();
  void open_menu(POINT at);
  void choose(UINT command, const std::string &app);
  void flip(const char *setting);
  void set_language(bool vietnamese);
  void set_app_rule(UINT command, const std::string &app);
  void restart_elevated();

  std::string answer(const Question &question);
  std::string status();
  std::string change(const Question &question);
  std::string import_settings(const std::string &settings);
  std::string draw_for_window(const Json &request);
  void show_settings(const std::string &tab = {});
  void record_for_window(bool recording);

  void settings_changed();
  void state_changed();
  void language_switched();
  void refresh_tray();
  void save();
  void report(const std::string &problem);

  const std::wstring settings_path_;
  std::string problem_;
  Core core_;
  SettingsFile file_;
  DebugLog log_;  // before everything that writes to it
  HWND window_ = nullptr;
  UINT taskbar_created_ = 0;
  GdiPlus gdi_plus_;
  IconCache icons_;
  std::wstring reported_icon_problem_;
  std::string reported_save_problem_;
  bool menu_open_ = false;

  // Destroyed from the bottom up: the hooks stop first, then the keys still waiting are sent.
  OutputQueue queue_;
  Foreground foreground_;
  WindowsKeyboard keyboard_;
  KeyRouter router_;
  HookThread hooks_;
  std::unique_ptr<TrayIcon> tray_;
  SettingsWindow settings_;
};

}  // namespace vkey
