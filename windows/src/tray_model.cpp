#include "tray_model.h"

#include "menu_parts.h"
#include "strings.h"
#include "wide_text.h"

namespace vkey {
namespace {

void add_problem(std::vector<MenuItem> &items, const MenuState &state) {
  items.push_back({.text = fill(S_MENU_BLOCKED, menu_escaped(state.blocked_by)), .enabled = false});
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

void add_update(std::vector<MenuItem> &items, const MenuState &state) {
  const std::wstring version = widen(state.new_version);
  switch (state.update) {
    case UpdateState::Off:
      return;
    case UpdateState::Idle:
    case UpdateState::Latest:
    case UpdateState::CheckFailed:
      items.push_back(command(S_CHECK_UPDATE, kMenuCheckUpdate));
      return;
    case UpdateState::Checking:
      items.push_back({.text = S_CHECKING_UPDATE, .enabled = false});
      return;
    case UpdateState::Available:
    case UpdateState::CannotReplace:
      items.push_back({.text = fill(S_UPDATE_TO, version), .command = kMenuShowUpdate});
      return;
    case UpdateState::Installing:
      items.push_back({.text = fill(S_UPDATING, version), .enabled = false});
      return;
    case UpdateState::Ready:
      items.push_back({.text = fill(S_UPDATE_RESTART, version), .command = kMenuRestartUpdate});
      return;
    case UpdateState::Restarting:
      items.push_back({.text = S_UPDATE_RESTARTING, .enabled = false});
      return;
    case UpdateState::InstallFailed:
      items.push_back(command(S_UPDATE_FAILED, kMenuShowUpdate));
  }
}

}  // namespace

TrayMenu tray_menu(const Core &core, const MenuState &state) {
  TrayMenu menu;
  Changes changes(core, menu.changes);
  std::vector<MenuItem> &items = menu.items;
  const MethodInUse method = method_in(core, state.app);
  // As in the settings window.
  const bool telex = uses_telex(core);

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
  add_update(items, state);
  items.push_back({.text = fill(S_MENU_VERSION, widen(state.version)), .enabled = false});
  items.push_back(command(S_MENU_QUIT, kMenuQuit));
  return menu;
}

std::optional<UpdateBox> update_box(const MenuState &state) {
  const std::wstring version = widen(state.new_version);
  switch (state.update) {
    case UpdateState::Latest:
      return UpdateBox{fill(S_BOX_LATEST, widen(state.version))};
    case UpdateState::CheckFailed:
      return UpdateBox{S_BOX_CHECK_FAILED};
    case UpdateState::Available:
      return UpdateBox{fill(S_BOX_AVAILABLE, version, widen(state.version)), UpdateAction::Install};
    case UpdateState::Ready:
      return UpdateBox{fill(S_BOX_READY, version), UpdateAction::Restart};
    case UpdateState::InstallFailed:
      return UpdateBox{S_BOX_FAILED, UpdateAction::Install};
    case UpdateState::CannotReplace:
      return UpdateBox{S_BOX_CANNOT_REPLACE, UpdateAction::OpenReleases};
    case UpdateState::Off:
    case UpdateState::Idle:
    case UpdateState::Checking:
    case UpdateState::Installing:
    case UpdateState::Restarting:
      break;
  }
  return std::nullopt;
}

}  // namespace vkey
