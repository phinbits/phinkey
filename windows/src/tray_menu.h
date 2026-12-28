#pragma once

#include "settings_model.h"
#include "win.h"

namespace vkey {

enum MenuCommand : UINT {
  kMenuNone,
  kMenuVietnamese,
  kMenuEnglish,
  kMenuVni,
  kMenuTelex,
  kMenuSpellCheck,
  kMenuRestoreMisspelt,
  kMenuMacros,
  kMenuMacroTable,
  kMenuSettings,
  kMenuSettingsTrial,
  kMenuElevate,
  kMenuQuit,
  kMenuLanguage = 100,  // plus an AppLanguage
  kMenuOutput = 200,    // plus an index into kOutputs
};

struct MenuState {
  bool vietnamese = false;
  bool telex = false;
  bool elevated = false;
  bool spell_check = false;
  bool restore_misspelt = false;
  bool macros = false;
  bool settings_trial = false;  // whether that program is there
  std::wstring blocked_by;  // the app in front that we can't type in, or empty
  AppRule app;  // no rule is offered when its id is empty
};

// Shows the menu and waits. Returns the MenuCommand chosen.
UINT show_tray_menu(HWND owner, POINT at, const MenuState &state);

}  // namespace vkey
