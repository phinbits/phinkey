#include "settings_model.h"

#include "json.h"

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

IconStyle read_icon(const Core &core, bool vietnamese) {
  const Json icon = read(core, json_path({"icon", vietnamese ? "vietnamese" : "english"}));
  return {text_of(icon, "kind"), text_of(icon, "value"), text_of(icon, "foreground"),
          text_of(icon, "background"), flag_of(icon, "outline")};
}

AppRule read_app(const Core &core, const std::string &id) {
  return rule_of(id, read(core, json_path({"apps", id})));
}

std::vector<AppRule> read_apps(const Core &core) {
  std::vector<AppRule> apps;
  for (const Json::Member &member : read(core, json_path({"apps"})).members) {
    apps.push_back(rule_of(member.key, member.value));
  }
  return apps;
}

std::vector<Macro> read_macros(const Core &core) {
  std::vector<Macro> macros;
  for (const Json::Member &member : read(core, json_path({"macros"})).members) {
    macros.push_back({member.key, member.value.text});
  }
  return macros;
}

AppLanguage language_of(const AppRule &rule) {
  if (!rule.pinned || !rule.vietnamese) return AppLanguage::Last;
  return *rule.vietnamese ? AppLanguage::Vietnamese : AppLanguage::English;
}

bool is_customised(const AppRule &rule) {
  return language_of(rule) != AppLanguage::Last || !rule.method.empty() || rule.no_capitals ||
         rule.output != "auto" || rule.delay_ms != 0;
}

std::vector<AppRule> listed_apps(const std::vector<AppRule> &apps, const std::set<std::string> &kept,
                                 bool all) {
  std::vector<AppRule> listed;
  std::ranges::copy_if(apps, std::back_inserter(listed), [&](const AppRule &app) {
    return all || is_customised(app) || kept.contains(app.id);
  });
  return listed;
}

bool telex_used(const Core &core) {
  return read_text(core, "method") == "telex" ||
         std::ranges::any_of(read_apps(core),
                             [](const AppRule &app) { return app.method == "telex"; });
}

std::string write_flag(Core &core, const char *name, bool value) {
  return core.set(json_path({name}), value ? "true" : "false");
}

std::string write_app_language(Core &core, const std::string &id, AppLanguage language) {
  if (language == AppLanguage::Last) return core.set(json_path({"apps", id, "pinned"}), "false");
  const char *vietnamese = language == AppLanguage::Vietnamese ? "true" : "false";
  const std::string problem = core.set(json_path({"apps", id, "vietnamese"}), vietnamese);
  return problem.empty() ? core.set(json_path({"apps", id, "pinned"}), "true") : problem;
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
