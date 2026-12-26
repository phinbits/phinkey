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
  kMenuSettings,
  kMenuElevate,
  kMenuQuit,
  kMenuLanguage = 100,  // plus an AppLanguage
  kMenuOutput = 200,    // plus an index into kOutputs
};

struct MenuState {
  bool vietnamese = false;
  bool telex = false;
  bool elevated = false;
  AppRule app;  // no rule is offered when its id is empty
};

// Shows the menu and waits. Returns the MenuCommand chosen.
UINT show_tray_menu(HWND owner, POINT at, const MenuState &state);

}  // namespace vkey
