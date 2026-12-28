// The submenus for the app in front and for the system.
#include "menu_parts.h"
#include "strings.h"

#include <set>

namespace vkey {
namespace {

// In the order of AppLanguage.
constexpr const wchar_t *kLanguageNames[] = {S_LANGUAGE_LAST, S_LANGUAGE_VIETNAMESE,
                                             S_LANGUAGE_ENGLISH};
// In the order of kOutputs.
constexpr const wchar_t *kOutputNames[] = {S_OUTPUT_AUTO, S_OUTPUT_BACKSPACE, S_OUTPUT_GUARD,
                                           S_OUTPUT_SELECT};
// VNKey takes up to 100.
constexpr uint32_t kDelays[] = {0, 2, 5, 10, 20, 50, 100};

struct Preset {
  const wchar_t *name;
  IconStyle vietnamese;
  IconStyle english;
};

// The same as the settings window offers on Windows: see settings/src/icons.rs.
std::vector<Preset> icon_presets() {
  return {
      {S_ICON_BLOCK, {"text", "V", "", kAutomaticColor, false}, {"text", "E", "", "", true}},
      {S_ICON_LETTER, {"text", "V", "", "", false}, {"text", "E", "", "", false}},
      {S_ICON_OUTLINE, {"text", "VN", "", "", true}, {"text", "EN", "", "", true}},
      {S_ICON_COLOR, {"text", "V", "#D32F2F", "", false}, {"text", "E", "#1976D2", "", false}},
  };
}

std::string icon_json(const IconStyle &icon) {
  return "{\"kind\":" + json_quote(icon.kind) + ",\"value\":" + json_quote(icon.value) +
         ",\"foreground\":" + json_quote(icon.foreground) +
         ",\"background\":" + json_quote(icon.background) +
         ",\"outline\":" + (icon.outline ? "true" : "false") + "}";
}

MenuItem icon_menu(Changes &changes) {
  const IconStyle vietnamese = read_icon(changes.core, true);
  const IconStyle english = read_icon(changes.core, false);
  std::vector<MenuItem> items;
  for (const Preset &preset : icon_presets()) {
    const std::string value = "{\"vietnamese\":" + icon_json(preset.vietnamese) +
                              ",\"english\":" + icon_json(preset.english) + "}";
    items.push_back(changes.choice(preset.name, {json_path({"icon"}), value},
                                   preset.vietnamese == vietnamese && preset.english == english));
  }
  return submenu(S_MENU_ICON, std::move(items));
}

MenuItem start_language_menu(Changes &changes) {
  const bool vietnamese = read_flag(changes.core, "start_vietnamese");
  const std::string path = json_path({"start_vietnamese"});
  return submenu(S_START_LANGUAGE,
                 {changes.choice(S_VIETNAMESE, {path, "true"}, vietnamese),
                  changes.choice(S_ENGLISH, {path, "false"}, !vietnamese)});
}

MenuItem method_menu(Changes &changes, const AppRule &rule) {
  const std::string path = json_path({"apps", rule.id, "method"});
  return submenu(S_METHOD,
                 {changes.choice(S_METHOD_SHARED, {path, "null"}, rule.method.empty()),
                  changes.choice(S_MENU_VNI, {path, "\"vni\""}, rule.method == "vni"),
                  changes.choice(S_MENU_TELEX, {path, "\"telex\""}, rule.method == "telex")});
}

MenuItem output_menu(Changes &changes, const AppRule &rule) {
  const std::string path = json_path({"apps", rule.id, "output"});
  const size_t current = output_index(rule.output);
  std::vector<MenuItem> items;
  for (size_t i = 0; i < std::size(kOutputNames); ++i) {
    items.push_back(
        changes.choice(kOutputNames[i], {path, json_quote(kOutputs[i])}, i == current));
  }
  return submenu(S_OUTPUT, std::move(items));
}

MenuItem delay_menu(Changes &changes, const AppRule &rule) {
  std::set<uint32_t> delays(std::begin(kDelays), std::end(kDelays));
  delays.insert(rule.delay_ms);
  const std::string path = json_path({"apps", rule.id, "delay_ms"});
  std::vector<MenuItem> items;
  for (const uint32_t ms : delays) {
    const std::wstring name = ms ? fill(S_DELAY_MS, std::to_wstring(ms)) : S_NO_DELAY;
    items.push_back(changes.choice(name, {path, std::to_string(ms)}, ms == rule.delay_ms));
  }
  return submenu(S_DELAY, std::move(items));
}

// A menu shows a single & as an underline.
std::wstring escaped(const std::wstring &text) {
  std::wstring out;
  for (const wchar_t ch : text) out.append(ch == L'&' ? 2 : 1, ch);
  return out;
}

}  // namespace

MenuItem app_menu(Changes &changes, const std::string &app) {
  const AppRule rule = read_app(changes.core, app);
  const auto language = static_cast<size_t>(language_of(rule));
  std::vector<MenuItem> items;
  for (size_t i = 0; i < std::size(kLanguageNames); ++i) {
    items.push_back({.text = kLanguageNames[i],
                     .command = static_cast<uint32_t>(kMenuLanguage + i),
                     .checked = i == language,
                     .radio = true});
  }
  items.push_back(line());
  items.push_back(method_menu(changes, rule));
  items.push_back(output_menu(changes, rule));
  items.push_back(delay_menu(changes, rule));
  items.push_back(changes.check(
      S_NO_CAPITALS,
      {json_path({"apps", app, "no_capitals"}), rule.no_capitals ? "false" : "true"},
      rule.no_capitals, read_flag(changes.core, "auto_capital")));
  return submenu(fill(S_MENU_APP, escaped(widen(app))), std::move(items));
}

MenuItem system_menu(Changes &changes, const MenuState &state) {
  std::vector<MenuItem> items = {changes.flag(S_START_AT_LOGIN, "start_at_login")};
  // While typing is blocked it is at the top of the menu instead.
  if (!state.elevated && state.blocked_by.empty()) {
    items.push_back(command(S_MENU_ELEVATE, kMenuElevate));
  }
  const bool logs = state.has_log || read_flag(changes.core, "debug_log");
  items.insert(items.end(), {line(),
                             changes.flag(S_SWITCH_SOUND, "switch_sound"),
                             changes.flag(S_PER_APP_MEMORY, "per_app_memory"),
                             start_language_menu(changes),
                             icon_menu(changes),
                             line(),
                             command(S_EXPORT, kMenuExport),
                             command(S_IMPORT, kMenuImport),
                             line(),
                             changes.flag(S_DEBUG_LOG, "debug_log"),
                             command(S_SHOW_LOG, kMenuShowLog, logs)});
  return submenu(S_MENU_SYSTEM, std::move(items));
}

}  // namespace vkey
