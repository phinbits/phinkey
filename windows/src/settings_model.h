// The parts of the settings the icon and its menu show, read and written by name.
#pragma once

#include "core.h"
#include "json.h"

#include <optional>
#include <string>

namespace vkey {

// A background that takes the colour of the taskbar's own icons.
inline constexpr const char *kAutomaticColor = "auto";
// Backgrounds that make the icon a keyboard key.
inline constexpr const char *kRedKey = "key-red";
inline constexpr const char *kBlueKey = "key-blue";

struct IconStyle {
  std::string kind;  // text, symbol or image
  std::string value;
  std::string foreground;
  std::string background;
  bool outline = false;

  bool operator==(const IconStyle &) const = default;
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

enum class AppLanguage { Last, Vietnamese, English };

// The typing method in use, and the setting it comes from: an app can have its own.
struct MethodInUse {
  std::string name;
  std::string path;
};

// The write methods, in the order lists show them.
inline constexpr const char *kOutputs[] = {"auto", "backspace", "guard", "select"};
size_t output_index(const std::string &output);

bool read_flag(const Core &core, const char *name);
std::string read_text(const Core &core, const char *name);
IconStyle icon_of(const Json &object);
IconStyle read_icon(const Core &core, bool vietnamese);
AppRule read_app(const Core &core, const std::string &id);

AppLanguage language_of(const AppRule &rule);
MethodInUse method_in(const Core &core, const std::string &app);
// Whether anything types in Telex: the settings, or an app with a method of its own.
bool uses_telex(const Core &core);

// These return what went wrong, or an empty string.
std::string write_app_language(Core &core, const std::string &id, AppLanguage language);

// Whether a file may replace every setting. The core gives all it doesn't find its default, so a
// file of another kind would reset everything.
// What to tell the user at start about the settings file, or nothing. detail is what the core said.
std::wstring start_notice(uint32_t opened, const std::string &detail);

bool is_exported_settings(const std::string &text);

// #RRGGBB as 0xRRGGBB.
std::optional<uint32_t> parse_color(const std::string &text);

}  // namespace vkey
