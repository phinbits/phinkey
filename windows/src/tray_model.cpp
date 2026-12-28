#include "tray_model.h"

#include "menu_parts.h"
#include "strings.h"
#include "wide_text.h"

namespace vkey {
namespace {

void add_problem(std::vector<MenuItem> &items, const MenuState &state) {
  items.push_back({.text = fill(S_MENU_BLOCKED, state.blocked_by), .enabled = false});
  if (!state.elevated) items.push_back(command(S_MENU_ELEVATE, kMenuElevate));
  items.push_back(line());
}

void add_language(std::vector<MenuItem> &items, bool vietnamese) {
  items.push_back({.text = S_VIETNAMESE, .command = kMenuVietnamese, .checked = vietnamese,
                   .radio = true});
  items.push_back({.text = S_ENGLISH, .command = kMenuEnglish, .checked = !vietnamese,
                   .radio = true});
}

void add_method(std::vector<MenuItem> &items, Changes &changes, const MethodInUse &method) {
  const bool telex = method.name == "telex";
  items.push_back(changes.choice(S_MENU_VNI, {method.path, "\"vni\""}, !telex));
  items.push_back(changes.choice(S_MENU_TELEX, {method.path, "\"telex\""}, telex));
}

}  // namespace

TrayMenu tray_menu(const Core &core, const MenuState &state) {
  TrayMenu menu;
  Changes changes(core, menu.changes);
  std::vector<MenuItem> &items = menu.items;
  const MethodInUse method = method_in(core, state.app);
  // As in the settings window, Telex options stay while anything types in Telex.
  const bool telex = method.name == "telex" || read_text(core, "method") == "telex";

  if (!state.blocked_by.empty()) add_problem(items, state);
  add_language(items, state.vietnamese);
  items.push_back(line());
  add_method(items, changes, method);
  items.push_back(line());
  items.push_back(typing_menu(changes, telex));
  items.push_back(spelling_menu(changes, telex));
  items.push_back(macro_menu(changes));
  items.push_back(shortcut_menu(changes));
  items.push_back(line());
  if (!state.app.empty()) items.push_back(app_menu(changes, state.app));
  items.push_back(system_menu(changes, state));
  items.push_back(line());
  if (state.has_window) items.push_back(command(S_MENU_SETTINGS, kMenuSettings));
  items.push_back(command(S_MENU_QUIT, kMenuQuit));
  return menu;
}

}  // namespace vkey
