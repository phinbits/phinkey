// The program: owns every part, and its hidden window ties them together.
#pragma once

#include "core.h"
#include "debug_log.h"
#include "foreground.h"
#include "hook_thread.h"
#include "icon_cache.h"
#include "json.h"
#include "key_router.h"
#include "folder_watcher.h"
#include "macro_file.h"
#include "output_queue.h"
#include "settings_file.h"
#include "settings_port.h"
#include "settings_window.h"
#include "start_window.h"
#include "strings.h"
#include "tray_icon.h"
#include "tray_model.h"
#include "update_flow.h"
#include "update_teller.h"
#include "windows_keyboard.h"

namespace vkey {

struct Swap;  // app_update.cpp
std::shared_ptr<Swap> make_swap();

// Sent by a second copy of the program before it quits.
inline constexpr UINT kShowSettingsMessage = WM_APP + 2;
// Tries again to show a tray icon the taskbar didn't take.
inline constexpr UINT_PTR kTrayTimer = 2;
// Ends a recording whose window never said that it was over.
inline constexpr UINT_PTR kRecordingTimer = 3;
// Reads the macro file again when another program had it open.
inline constexpr UINT_PTR kMacroTimer = 4;
// Waits for a pause in typing before an installed update restarts.
inline constexpr UINT_PTR kRestartTimer = 5;
// Looks for a newer version, if that is wanted and the last try is old.
inline constexpr UINT_PTR kUpdateTimer = 6;
// Posted when the macro file has changed. app.cpp uses the numbers below this one.
inline constexpr UINT kMacroFileChanged = WM_APP + 7;
// Posted when that can no longer be told, with the error.
inline constexpr UINT kMacroWatchEnded = WM_APP + 8;
// Posted by the threads that look for and install updates.
inline constexpr UINT kUpdateChecked = WM_APP + 9;
inline constexpr UINT kUpdatePrepared = WM_APP + 10;
inline constexpr UINT kUpdateSwapped = WM_APP + 11;
// Posted for what the settings window asked, so that its answer is sent first.
inline constexpr UINT kRestartAsked = WM_APP + 12;
inline constexpr UINT kReleasesAsked = WM_APP + 13;

class App {
 public:
  explicit App(const std::wstring &settings_path);
  App(const App &) = delete;
  App &operator=(const App &) = delete;

  int run(StartWindow window);

 private:
  static LRESULT CALLBACK on_message(HWND window, UINT message, WPARAM wide, LPARAM data);
  LRESULT handle(UINT message, WPARAM wide, LPARAM data);

  void create_window();
  void start();
  void start_settings_file();
  void close();
  void on_taskbar_created();
  void send(std::span<const KeyEvent> events);

  void on_tray(WPARAM wide, LPARAM data);
  void on_timer(WPARAM timer);
  void on_session_change();
  void open_menu(POINT at);
  void choose(UINT command, const TrayMenu &menu, const std::string &app);
  void apply(const Change &change);
  void set_language(bool vietnamese);
  void set_app_language(UINT command, const std::string &app);
  void restart_elevated();
  void look_for_update(bool asked);
  void look_if_due();
  void update_checked(LPARAM data);
  void install_offer();
  void update_prepared(LPARAM data);
  // Into the downloaded version at once. Does nothing before there is one.
  void restart_update();
  void hand_over();
  void swap_program();
  void update_swapped(LPARAM data);
  // Whether a window or the menu of ours is open, which a restart would close under the user's hands.
  bool is_busy() const;
  void end_swaps();
  // Once typing works: the old program is of no more use.
  void remove_old_program();
  void open_releases();
  // What a menu or a box says about updates.
  MenuState update_menu_state() const;
  // The boxes of PhinKeyLite.exe about the update: see UpdateTeller.
  UpdateTeller::Ports teller_ports();
  std::optional<UpdateBox> update_box_now() const;
  bool ask(const UpdateBox &box);
  void act_on_update(UpdateAction action);

  std::string answer(const Question &question);
  std::string status();
  // These return what went wrong, or an empty string.
  std::string write_setting(const Change &change);
  std::string import_settings(const std::string &settings, bool &skipped);
  std::string draw_for_window(const Json &request);
  void show_settings(const std::string &tab = {}, StartWindow how = StartWindow::Settings);
  void record_for_window(bool recording);

  void open_macro_file();
  void resume_macro_file();
  void watch_macro_file();
  void macro_watch_ended(DWORD error);
  void remember_macro_file(const std::string &content);
  void load_macro_file();
  void take_macros(const std::string &content);
  // Returns false when it showed why the file could not be written.
  bool write_macro_file(const std::optional<std::string> &existing);
  void export_settings();
  void replace_settings();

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
  Updates updates_;
  bool menu_open_ = false;
  UpdateTeller teller_;
  Handover handover_;
  std::filesystem::path fresh_;
  std::shared_ptr<Swap> swap_;
  bool restarting_ = false;  // quitting to make way for the new version

  // Destroyed from the bottom up: the hooks stop first, then the keys still waiting are sent.
  OutputQueue queue_;
  Foreground foreground_;
  WindowsKeyboard keyboard_;
  KeyRouter router_;
  HookThread hooks_;
  std::unique_ptr<TrayIcon> tray_;
  SettingsWindow settings_;
  MacroFile macro_file_{narrow(S_MACRO_FILE_HEADER)};
  FolderWatcher macro_watcher_;
};

}  // namespace vkey
