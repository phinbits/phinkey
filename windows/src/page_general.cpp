#include "autostart.h"
#include "dialogs.h"
#include "icon_presets.h"
#include "pages.h"
#include "preset_button.h"
#include "resource.h"
#include "settings_dialogs.h"
#include "strings.h"

#include <utility>

namespace vkey {
namespace {

struct Flag {
  int id;
  const char *setting;
};
constexpr Flag kFlags[] = {
    {IDC_FREE_MARKING, "free_marking"},
    {IDC_AUTO_CAPITAL, "auto_capital"},
    {IDC_AUTO_SWITCH, "auto_switch"},
    {IDC_SPELL_CHECK, "spell_check"},
    {IDC_RESTORE_MISSPELT, "restore_misspelt"},
    {IDC_RESTORE_ENGLISH, "restore_english"},
    {IDC_FOREIGN_INITIALS, "foreign_initials"},
    {IDC_SWITCH_SOUND, "switch_sound"},
};

constexpr Shortcut kShortcuts[] = {
    {IDC_SWITCH_KEY, IDC_SWITCH_CLEAR, "switch_hotkey", false},
    {IDC_UNDO_KEY, IDC_UNDO_CLEAR, "undo_hotkey", true},
};

}  // namespace

int GeneralPage::template_id() const { return IDD_GENERAL; }

void GeneralPage::init() {
  attach_shortcuts(kShortcuts);
  show_settings();
}

void GeneralPage::refresh() {
  const bool was_filling = std::exchange(filling_, true);
  show_settings();
  filling_ = was_filling;
}

void GeneralPage::show_settings() {
  const Core &core = context_.core;
  check(IDC_VNI, read_text(core, "method") != "telex");
  check(IDC_TELEX, read_text(core, "method") == "telex");
  for (const Flag &flag : kFlags) check(flag.id, read_flag(core, flag.setting));
  check(IDC_START_AT_LOGIN, read_flag(core, "start_at_login"));
  show_spelling();
  show_presets();
  show_example();
}

// What to type into the field for trying the settings, in the method now in use.
void GeneralPage::show_example() {
  const wchar_t *example =
      read_text(context_.core, "method") == "telex" ? S_SAMPLE_TELEX : S_SAMPLE_VNI;
  SendMessageW(item(IDC_SAMPLE), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(example));
}

// The options that need spell checking follow it.
void GeneralPage::show_spelling() {
  const bool spells = checked(IDC_SPELL_CHECK);
  EnableWindow(item(IDC_RESTORE_MISSPELT), spells);
  EnableWindow(item(IDC_FOREIGN_INITIALS), spells);
  EnableWindow(item(IDC_RESTORE_ENGLISH), spells && checked(IDC_RESTORE_MISSPELT));
  set_visible(IDC_RESTORE_ENGLISH, telex_used(context_.core));
}

void GeneralPage::show_presets() {
  const std::span<const IconPreset> presets = icon_presets();
  for (size_t i = 0; i < presets.size(); ++i) {
    const int id = IDC_PRESET + static_cast<int>(i);
    // The frame drawn round the one in use says nothing to a screen reader.
    const bool in_use = uses_preset(context_.core, presets[i]);
    set_note(id, in_use ? fill(S_PRESET_IN_USE, presets[i].name) : presets[i].name);
    InvalidateRect(item(id), nullptr, TRUE);
  }
}

void GeneralPage::on_command(int id, int code) {
  if (code != BN_CLICKED) return;
  const int preset = id - IDC_PRESET;
  if (preset >= 0 && preset < static_cast<int>(icon_presets().size())) {
    return choose_preset(static_cast<size_t>(preset));
  }
  if (id == IDC_VNI || id == IDC_TELEX) return choose_method(id);
  if (id == IDC_START_AT_LOGIN) return set_start_at_login();
  if (id == IDC_CUSTOMISE_ICON) return customise_icon();
  for (const Flag &flag : kFlags) {
    if (flag.id != id) continue;
    save_check(id, flag.setting);
    return show_spelling();
  }
  on_shortcut(kShortcuts, id);
}

void GeneralPage::choose_method(int id) {
  finish(context_.core.set(json_path({"method"}), id == IDC_VNI ? "\"vni\"" : "\"telex\""));
  show_spelling();
  show_example();
}

void GeneralPage::set_start_at_login() {
  const std::wstring problem = set_autostart(checked(IDC_START_AT_LOGIN));
  if (problem.empty()) return save_check(IDC_START_AT_LOGIN, "start_at_login");
  check(IDC_START_AT_LOGIN, !checked(IDC_START_AT_LOGIN));
  show_problem(dialog_, problem);
}

void GeneralPage::choose_preset(size_t index) {
  finish(write_preset(context_.core, icon_presets()[index]));
  show_presets();
}

void GeneralPage::customise_icon() {
  IconDialog(context_).run_modal(dialog_);
  show_presets();
}

void GeneralPage::on_draw(const DRAWITEMSTRUCT &item) {
  const size_t index = item.CtlID - IDC_PRESET;
  if (index >= icon_presets().size()) return;
  const IconPreset &preset = icon_presets()[index];
  draw_preset(item, preset, uses_preset(context_.core, preset));
}

}  // namespace vkey
