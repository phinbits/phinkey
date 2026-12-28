// What the submenus are made of.
#pragma once

#include "settings_model.h"
#include "tray_model.h"
#include "wide_text.h"

#include <utility>

namespace vkey {

inline MenuItem line() { return {}; }

inline MenuItem command(const wchar_t *text, uint32_t id, bool enabled = true) {
  return {.text = text, .command = id, .enabled = enabled};
}

inline MenuItem submenu(std::wstring text, std::vector<MenuItem> items) {
  return {.text = std::move(text), .items = std::move(items)};
}

// Makes the items that write a setting, and keeps what each of them writes.
class Changes {
 public:
  Changes(const Core &core, std::vector<Change> &changes) : core(core), changes_(changes) {}

  // One of a set.
  MenuItem choice(std::wstring text, Change change, bool checked) {
    MenuItem item = check(std::move(text), std::move(change), checked);
    item.radio = true;
    return item;
  }
  MenuItem check(std::wstring text, Change change, bool checked) {
    const auto id = static_cast<uint32_t>(kMenuChange + changes_.size());
    changes_.push_back(std::move(change));
    return {.text = std::move(text), .command = id, .checked = checked};
  }
  // A setting that is on or off.
  MenuItem flag(const wchar_t *text, const char *name, bool enabled = true) {
    const bool on = read_flag(core, name);
    MenuItem item = check(text, {json_path({name}), on ? "false" : "true"}, on);
    item.enabled = enabled;
    return item;
  }

  const Core &core;

 private:
  std::vector<Change> &changes_;
};

MenuItem typing_menu(Changes &changes, bool telex);
MenuItem spelling_menu(Changes &changes, bool telex);
MenuItem macro_menu(Changes &changes);
MenuItem shortcut_menu(Changes &changes);
MenuItem app_menu(Changes &changes, const std::string &app);
MenuItem system_menu(Changes &changes, const MenuState &state);

}  // namespace vkey
