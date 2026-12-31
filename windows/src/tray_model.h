// What the tray menu offers, apart from how Windows draws it.
#pragma once

#include "core.h"
#include "update_model.h"

#include <cstdint>
#include <string>
#include <vector>

namespace vkey {

enum MenuCommand : uint32_t {
  kMenuNone,
  kMenuVietnamese,
  kMenuEnglish,
  kMenuMacroTable,
  kMenuSettings,
  kMenuElevate,
  kMenuExport,
  kMenuImport,
  kMenuShowLog,
  kMenuQuit,
  kMenuCheckUpdate,
  kMenuInstallUpdate,
  kMenuReleases,
  kMenuLanguage = 100,  // plus an AppLanguage
  kMenuChange = 200,    // plus an index into TrayMenu::changes
};

struct MenuItem {
  std::wstring text{};  // a line between items when empty
  uint32_t command = kMenuNone;
  bool checked = false;
  bool radio = false;  // one of a set, marked with a dot
  bool enabled = true;
  std::vector<MenuItem> items{};  // a submenu when there are any
};

// A setting an item writes, as the core takes it.
struct Change {
  std::string path;
  std::string value;
};

struct TrayMenu {
  std::vector<MenuItem> items;
  std::vector<Change> changes;
};

struct MenuState {
  std::string app{};          // no rule is offered when empty
  std::wstring blocked_by{};  // the app in front that we can't type in, or empty
  bool vietnamese = false;
  bool elevated = false;
  bool has_window = false;  // this edition has the settings window
  bool has_log = false;
  UpdateState update = UpdateState::Off;
  std::string new_version{};  // when one is known
};

TrayMenu tray_menu(const Core &core, const MenuState &state);

}  // namespace vkey
