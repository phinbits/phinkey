#include "settings_model.h"

#include "strings.h"
#include "wide_text.h"

#include <algorithm>
#include <charconv>

namespace vkey {
namespace {

Json read(const Core &core, const std::string &path) {
  return Json::parse(core.get(path)).value_or(Json{});
}

std::string text_of(const Json &object, const char *name) {
  const Json *value = object.find(name);
  return value ? value->text : std::string();
}

bool flag_of(const Json &object, const char *name) {
  const Json *value = object.find(name);
  return value && value->flag;
}

AppRule rule_of(const std::string &id, const Json &object) {
  AppRule rule;
  rule.id = id;
  const Json *vietnamese = object.find("vietnamese");
  if (vietnamese && vietnamese->type == Json::Type::Flag) rule.vietnamese = vietnamese->flag;
  rule.pinned = flag_of(object, "pinned");
  if (const std::string output = text_of(object, "output"); !output.empty()) rule.output = output;
  if (const Json *delay = object.find("delay_ms")) {
    rule.delay_ms = static_cast<uint32_t>(delay->number);
  }
  rule.method = text_of(object, "method");
  rule.no_capitals = flag_of(object, "no_capitals");
  return rule;
}

}  // namespace

size_t output_index(const std::string &output) {
  size_t index = std::size(kOutputs);
  while (--index > 0 && output != kOutputs[index]) {
  }
  return index;
}

bool read_flag(const Core &core, const char *name) { return read(core, json_path({name})).flag; }

std::string read_text(const Core &core, const char *name) {
  return read(core, json_path({name})).text;
}

IconStyle icon_of(const Json &object) {
  return {text_of(object, "kind"), text_of(object, "value"), text_of(object, "foreground"),
          text_of(object, "background"), flag_of(object, "outline")};
}

IconStyle read_icon(const Core &core, bool vietnamese) {
  return icon_of(read(core, json_path({"icon", vietnamese ? "vietnamese" : "english"})));
}

AppRule read_app(const Core &core, const std::string &id) {
  return rule_of(id, read(core, json_path({"apps", id})));
}

MethodInUse method_in(const Core &core, const std::string &app) {
  const std::string own = app.empty() ? std::string() : read_app(core, app).method;
  if (!own.empty()) return {own, json_path({"apps", app, "method"})};
  return {read_text(core, "method"), json_path({"method"})};
}

bool uses_telex(const Core &core) {
  if (read_text(core, "method") == "telex") return true;
  const Json apps = read(core, json_path({"apps"}));
  return std::ranges::any_of(apps.members, [](const Json::Member &app) {
    return text_of(app.value, "method") == "telex";
  });
}

AppLanguage language_of(const AppRule &rule) {
  if (!rule.pinned || !rule.vietnamese) return AppLanguage::Last;
  return *rule.vietnamese ? AppLanguage::Vietnamese : AppLanguage::English;
}

std::string write_app_language(Core &core, const std::string &id, AppLanguage language) {
  if (language == AppLanguage::Last) return core.set(json_path({"apps", id, "pinned"}), "false");
  const char *vietnamese = language == AppLanguage::Vietnamese ? "true" : "false";
  const std::string problem = core.set(json_path({"apps", id, "vietnamese"}), vietnamese);
  return problem.empty() ? core.set(json_path({"apps", id, "pinned"}), "true") : problem;
}

std::wstring start_notice(uint32_t opened, const std::string &detail) {
  if (detail.empty()) return {};
  const std::wstring shown = widen(detail);
  if (opened == VK_OPENED_SKIPPED) return fill(S_SETTINGS_SKIPPED, shown);
  if (opened == VK_OPENED_KEPT) return fill(S_SETTINGS_KEPT, shown);
  return fill(S_SETTINGS_BROKEN, shown);
}

bool is_exported_settings(const std::string &text) {
  const std::optional<Json> file = Json::parse(text);
  const Json *macros = file ? file->find("macros") : nullptr;
  return macros && macros->type == Json::Type::Object;
}

std::optional<uint32_t> parse_color(const std::string &text) {
  if (text.size() != 7 || text[0] != '#') return std::nullopt;
  uint32_t color = 0;
  const char *end = text.data() + text.size();
  const auto [stop, error] = std::from_chars(text.data() + 1, end, color, 16);
  if (error != std::errc{} || stop != end) return std::nullopt;
  return color;
}

}  // namespace vkey
