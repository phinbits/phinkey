// The submenus for typing, spelling, macros and shortcuts.
#include "menu_parts.h"
#include "strings.h"

#include <algorithm>
#include <set>
#include <span>

namespace vkey {
namespace {

// The shortcuts offered. An empty one is none.
constexpr const char *kSwitchHotkeys[] = {"ctrl+shift", "alt+z", "ctrl+space"};
constexpr const char *kSecondHotkeys[] = {"", "ctrl+shift", "alt+z", "ctrl+space"};
constexpr const char *kUndoHotkeys[] = {"", "esc", "ctrl"};

struct HotkeyMenu {
  const wchar_t *title;
  const char *setting;
  std::span<const char *const> offered;
  std::vector<std::string> taken;  // shortcuts the core refuses here
};

std::wstring key_name(const std::string &part) {
  if (part == "ctrl") return L"Ctrl";
  if (part == "alt") return L"Alt";
  if (part == "shift") return L"Shift";
  if (part == "cmd") return L"Win";
  if (part == "space") return S_KEY_SPACE;
  if (part == "esc") return L"Esc";
  if (part == "plus") return L"+";
  std::wstring name = widen(part);
  if (name.size() == 1 && name[0] >= L'a' && name[0] <= L'z') name[0] -= L'a' - L'A';
  return name;
}

std::wstring hotkey_label(const std::string &hotkey) {
  if (hotkey.empty()) return S_NO_HOTKEY;
  std::wstring label;
  for (size_t start = 0, end = 0; end != std::string::npos; start = end + 1) {
    end = hotkey.find('+', start);
    if (!label.empty()) label += L" + ";
    label += key_name(hotkey.substr(start, end - start));
  }
  return label;
}

// The core doesn't mind the order of the keys either.
bool same_keys(const std::string &one, const std::string &other) {
  const auto parts = [](const std::string &hotkey) {
    std::set<std::string> out;
    for (size_t start = 0, end = 0; end != std::string::npos; start = end + 1) {
      end = hotkey.find('+', start);
      out.insert(hotkey.substr(start, end - start));
    }
    return out;
  };
  return parts(one) == parts(other);
}

MenuItem hotkey_menu(Changes &changes, const HotkeyMenu &menu) {
  const std::string current = read_text(changes.core, menu.setting);
  std::vector<std::string> values(menu.offered.begin(), menu.offered.end());
  // One recorded in the settings window.
  const auto is_current = [&](const std::string &value) { return same_keys(value, current); };
  if (std::ranges::none_of(values, is_current)) values.push_back(current);
  std::vector<MenuItem> items;
  for (const std::string &value : values) {
    items.push_back(changes.choice(hotkey_label(value),
                                   {json_path({menu.setting}), json_quote(value)},
                                   is_current(value)));
    items.back().enabled =
        value.empty() || std::ranges::none_of(menu.taken, [&](const std::string &taken) {
          return same_keys(value, taken);
        });
  }
  return submenu(menu.title, std::move(items));
}

}  // namespace

MenuItem typing_menu(Changes &changes, bool telex) {
  std::vector<MenuItem> items = {
      changes.flag(S_FREE_MARKING, "free_marking"),
      changes.flag(S_MODERN_TONE, "modern_tone"),
      changes.flag(S_AUTO_CAPITAL, "auto_capital"),
      changes.flag(S_AUTO_SWITCH, "auto_switch"),
  };
  if (telex) {
    items.insert(items.end(), {line(), changes.flag(S_TELEX_W, "telex_w"),
                               changes.flag(S_TELEX_BRACKETS, "telex_brackets")});
  }
  return submenu(S_MENU_TYPING, std::move(items));
}

MenuItem spelling_menu(Changes &changes, bool telex) {
  const bool spelling = read_flag(changes.core, "spell_check");
  const bool restores = spelling && read_flag(changes.core, "restore_misspelt");
  std::vector<MenuItem> items = {
      changes.flag(S_SPELL_CHECK, "spell_check"),
      changes.flag(S_RESTORE_MISSPELT, "restore_misspelt", spelling),
  };
  if (telex) items.push_back(changes.flag(S_RESTORE_ENGLISH, "restore_english", restores));
  items.push_back(changes.flag(S_FOREIGN_INITIALS, "foreign_initials", spelling));
  return submenu(S_MENU_SPELLING, std::move(items));
}

MenuItem macro_menu(Changes &changes) {
  const bool enabled = read_flag(changes.core, "macros_enabled");
  return submenu(S_MENU_MACROS,
                 {changes.flag(S_MACROS_ENABLED, "macros_enabled"),
                  changes.flag(S_MACROS_IN_ENGLISH, "macros_in_english", enabled), line(),
                  command(S_MENU_MACRO_TABLE, kMenuMacroTable)});
}

MenuItem shortcut_menu(Changes &changes) {
  const std::string first = read_text(changes.core, "switch_hotkey");
  const std::string second = read_text(changes.core, "switch_hotkey_2");
  const std::string undo = read_text(changes.core, "undo_hotkey");
  return submenu(
      S_MENU_SHORTCUTS,
      {hotkey_menu(changes, {S_SWITCH_HOTKEY, "switch_hotkey", kSwitchHotkeys, {undo}}),
       hotkey_menu(changes, {S_SWITCH_HOTKEY_2, "switch_hotkey_2", kSecondHotkeys, {undo}}),
       hotkey_menu(changes, {S_UNDO_HOTKEY, "undo_hotkey", kUndoHotkeys, {first, second}})});
}

}  // namespace vkey
