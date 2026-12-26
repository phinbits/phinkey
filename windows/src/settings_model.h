// The parts of the settings the menu and the settings window show, read and written by name.
#pragma once

#include "core.h"

#include <optional>
#include <set>
#include <string>
#include <vector>

namespace vkey {

// A background that takes the colour of the taskbar's own icons.
inline constexpr const char *kAutomaticColor = "auto";

struct IconStyle {
  std::string kind;  // text, symbol or image
  std::string value;
  std::string foreground;
  std::string background;
  bool outline = false;
};

struct AppRule {
  std::string id;
  std::optional<bool> vietnamese;
  bool pinned = false;
  std::string output = "auto";
  uint32_t delay_ms = 0;
  std::string method;  // empty for the method of the settings
  bool no_capitals = false;
};

struct Macro {
  std::string key;
  std::string text;
};

enum class AppLanguage { Last, Vietnamese, English };

// The write methods, in the order lists show them.
inline constexpr const char *kOutputs[] = {"auto", "backspace", "guard", "select"};
size_t output_index(const std::string &output);

bool read_flag(const Core &core, const char *name);
std::string read_text(const Core &core, const char *name);
IconStyle read_icon(const Core &core, bool vietnamese);
AppRule read_app(const Core &core, const std::string &id);
std::vector<AppRule> read_apps(const Core &core);
std::vector<Macro> read_macros(const Core &core);

AppLanguage language_of(const AppRule &rule);
// Whether the user set something for this app, rather than VKey only remembering its language.
bool is_customised(const AppRule &rule);
// The apps to list: all of them, or the customised ones and those named in kept.
std::vector<AppRule> listed_apps(const std::vector<AppRule> &apps, const std::set<std::string> &kept,
                                 bool all);
// Whether Telex is the method of the settings or of any app.
bool telex_used(const Core &core);

// These return what went wrong, or an empty string.
std::string write_flag(Core &core, const char *name, bool value);
std::string write_app_language(Core &core, const std::string &id, AppLanguage language);

// Whether a file may replace every setting. The core gives all it doesn't find its default, so a
// file of another kind would reset everything.
bool is_exported_settings(const std::string &text);

// #RRGGBB as 0xRRGGBB.
std::optional<uint32_t> parse_color(const std::string &text);

}  // namespace vkey
