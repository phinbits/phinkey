// One tab of the settings window, or one of the dialogs it opens.
#pragma once

#include "core.h"
#include "win.h"

#include <commctrl.h>

#include <functional>
#include <span>

namespace vkey {

// A button that records a shortcut, and the button that removes it.
struct Shortcut {
  int field;
  int clear;
  const char *setting;
  bool takes_escape;
};

struct PageContext {
  Core &core;
  std::function<void()> changed;  // call after changing a setting
  std::wstring settings_path;
  std::function<void(bool)> recording;  // a shortcut field needs the keys untouched
};

class Page {
 public:
  explicit Page(PageContext &context) : context_(context) {}
  virtual ~Page();
  Page(const Page &) = delete;
  Page &operator=(const Page &) = delete;

  HWND open(HWND parent);
  // Call after changing the height of the page: what no longer fits can be scrolled to.
  void fit();
  // Shows the page as a modal dialog and returns what it ended with.
  INT_PTR run_modal(HWND owner);
  // Enter was pressed on the tab.
  virtual void confirm() {}
  // The window came to the front again, and other parts of the app may have changed settings.
  virtual void refresh() {}

 protected:
  virtual int template_id() const = 0;
  virtual void init() = 0;
  virtual void on_command(int id, int code) = 0;
  virtual void on_notify(const NMHDR &) {}
  virtual void on_draw(const DRAWITEMSTRUCT &) {}

  HWND item(int id) const { return GetDlgItem(dialog_, id); }
  std::string text(int id) const;
  void set_text(int id, const std::string &text);
  void set_note(int id, const std::wstring &text) { SetDlgItemTextW(dialog_, id, text.c_str()); }
  bool checked(int id) const { return IsDlgButtonChecked(dialog_, id) == BST_CHECKED; }
  void check(int id, bool on);
  void add_choices(int id, std::span<const wchar_t *const> names);
  size_t chosen(int id) const;
  void choose(int id, size_t index);

  // Stores the value of a check box.
  void save_check(int id, const char *setting);
  // Announces a change, or shows why it failed.
  void finish(const std::string &problem);
  void set_visible(int id, bool visible) { ShowWindow(item(id), visible ? SW_SHOW : SW_HIDE); }

  // A refused shortcut shows why in IDC_NOTE, and the one before stays.
  void attach_shortcuts(std::span<const Shortcut> shortcuts);
  void show_shortcuts(std::span<const Shortcut> shortcuts);
  void on_shortcut(std::span<const Shortcut> shortcuts, int id);

  PageContext &context_;
  HWND dialog_ = nullptr;
  // Set while the page fills its own controls, whose change events then mean nothing.
  bool filling_ = true;

 private:
  static INT_PTR CALLBACK on_message(HWND dialog, UINT message, WPARAM wide, LPARAM data);
  INT_PTR handle(UINT message, WPARAM wide, LPARAM data);
  void scroll_to(int position);
  void on_scroll_bar(int action);
  std::string save_shortcut(const char *setting, const std::string &shortcut);

  int full_height_ = 0;
};

}  // namespace vkey
