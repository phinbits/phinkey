// The shortcut fields, which more than one tab has.
#include "hotkey_field.h"
#include "page.h"
#include "resource.h"
#include "settings_model.h"
#include "strings.h"

namespace vkey {

void Page::attach_shortcuts(std::span<const Shortcut> shortcuts) {
  for (const Shortcut &shortcut : shortcuts) {
    const char *setting = shortcut.setting;
    attach_hotkey_field(item(shortcut.field),
                        {read_text(context_.core, setting), shortcut.takes_escape,
                         context_.recording, [this, setting](const std::string &keys) {
                           return save_shortcut(setting, keys);
                         }});
  }
}

void Page::show_shortcuts(std::span<const Shortcut> shortcuts) {
  for (const Shortcut &shortcut : shortcuts) {
    show_shortcut(item(shortcut.field), read_text(context_.core, shortcut.setting));
  }
}

void Page::on_shortcut(std::span<const Shortcut> shortcuts, int id) {
  for (const Shortcut &shortcut : shortcuts) {
    if (id == shortcut.field) toggle_recording(item(id));
    if (id == shortcut.clear) {
      show_shortcut(item(shortcut.field), save_shortcut(shortcut.setting, ""));
    }
  }
}

std::string Page::save_shortcut(const char *setting, const std::string &shortcut) {
  const std::string problem = context_.core.set(json_path({setting}), json_quote(shortcut));
  set_note(IDC_NOTE, problem.empty() ? L"" : fill(S_NOT_SAVED, widen(problem)));
  if (problem.empty()) context_.changed();
  return read_text(context_.core, setting);
}

}  // namespace vkey
