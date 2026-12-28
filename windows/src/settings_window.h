#pragma once

#include "icon_renderer.h"
#include "page.h"

#include <memory>
#include <optional>

namespace vkey {

// In the order they are shown.
enum class SettingsTab { General, Apps, Macros, Advanced };

// Exists only while it is open, and holds only the tab being looked at.
class SettingsWindow {
 public:
  explicit SettingsWindow(PageContext context) : context_(std::move(context)) {}
  ~SettingsWindow() { close(); }
  SettingsWindow(const SettingsWindow &) = delete;
  SettingsWindow &operator=(const SettingsWindow &) = delete;

  // Opens the window, or brings it to the front.
  void show(std::optional<SettingsTab> tab = {});
  void refresh();
  bool is_open() const { return window_ != nullptr; }
  // Lets the window use a message as a keyboard command, such as Tab.
  bool takes(MSG &message) { return window_ && IsDialogMessageW(window_, &message); }

 private:
  static INT_PTR CALLBACK on_message(HWND window, UINT message, WPARAM wide, LPARAM data);
  INT_PTR handle(UINT message, WPARAM wide, LPARAM data);

  void init(HWND window);
  void set_icons();
  void select(SettingsTab tab);
  void open_page();
  void fit(HWND page);
  void rescale();
  void close();

  PageContext context_;
  HWND window_ = nullptr;
  std::unique_ptr<Page> page_;
  Icon small_icon_;
  Icon large_icon_;
  bool rescale_later_ = false;
};

}  // namespace vkey
