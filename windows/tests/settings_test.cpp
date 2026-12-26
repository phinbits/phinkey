#include "check.h"
#include "command_line.h"
#include "debug_log.h"
#include "icon_presets.h"
#include "json.h"
#include "macro_search.h"
#include "settings_file.h"
#include "settings_model.h"
#include "shortcut_recorder.h"
#include "temp_settings.h"

#include <fstream>

using namespace vkey;

namespace {

void json() {
  const auto parsed = Json::parse(R"( {"a": {"b\"\\\n\u0001": -15}, "c": [1]} )");
  CHECK(!parsed);  // arrays never appear in the settings
  const auto good = Json::parse(R"({"a":{"b\"\\\n\u0001":-15},"c":true,"d":null,"e":"→"})");
  CHECK(good && good->find("a")->find("b\"\\\n\x01")->number == -15);
  CHECK(good && good->find("c")->flag && good->find("e")->text == "→" && !good->find("z"));
  for (const char *bad : {"", "{", "{\"a\"}", "\"a", "\"\\", "\"\\u12", "tru", "{} x", "{\"a\":1,}"}) {
    CHECK(!Json::parse(bad));
  }
}

void rules_and_macros_survive_odd_names() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  CHECK(problem.empty());
  const std::string name = "a \"b\"\\.exe";
  CHECK(write_app_language(core, name, AppLanguage::English).empty());
  CHECK(core.set(json_path({"apps", name, "output"}), "\"select\"").empty());
  const std::vector<AppRule> apps = read_apps(core);
  CHECK(apps.size() == 1 && apps[0].id == name && language_of(apps[0]) == AppLanguage::English);
  CHECK(output_index(apps[0].output) == 3 && output_index("auto") == 0);
  CHECK(write_app_language(core, name, AppLanguage::Last).empty());
  CHECK(language_of(read_app(core, name)) == AppLanguage::Last);
  CHECK(core.set(json_path({"macros", ":->"}), json_quote("→\n\"")).empty());
  const std::vector<Macro> macros = read_macros(core);
  CHECK(macros.size() == 1 && macros[0].key == ":->" && macros[0].text == "→\n\"");
  CHECK(core.set(json_path({"icon", "english", "value"}), "\"EN\"").empty());
  CHECK(read_icon(core, false).value == "EN" && !read_icon(core, true).value.empty());
  CHECK(!core.set(json_path({"switch_hotkey"}), "\"esc\"").empty());
}

void saving() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  SettingsFile file(settings.path);
  CHECK(file.save(core).empty() && !std::filesystem::exists(settings.path));
  CHECK(core.set(json_path({"macros", "k"}), "\"v\"").empty());
  const std::filesystem::path folder = std::filesystem::path(settings.path).parent_path();
  std::ofstream(folder.string()) << "a file where the folder should be";
  CHECK(!file.save(core).empty());
  std::filesystem::rename(folder, folder.string() + ".moved");
  CHECK(file.save(core).empty());  // the change isn't lost by the failed write
  CHECK(Core(settings.path, problem).get("") == core.get("") && problem.empty());
}

void small_parsers() {
  CHECK(parse_color("#1A2b3C") == 0x1A2B3Cu);
  for (const char *bad : {"", "#12345", "1234567", "#12345g", "#-12345"}) CHECK(!parse_color(bad));
  CHECK(command_executable(L"\"C:\\Program Files\\V\\vivaldi.exe\" -- \"%1\"") == L"vivaldi.exe");
  CHECK(command_executable(L"C:\\A b\\v1.2\\x.EXE %1") == L"x.EXE");
  CHECK(command_executable(L"nothing").empty() && command_executable(L"").empty());
}

void settings_move_to_another_computer() {
  TempSettings from, to;
  std::string problem;
  Core first(from.path, problem), second(to.path, problem);
  CHECK(first.set(json_path({"macros", "k"}), "\"v\"").empty());
  CHECK(first.set(json_path({"apps", "a.exe", "method"}), "\"telex\"").empty());
  CHECK(first.set(json_path({"apps", "a.exe", "no_capitals"}), "true").empty());
  CHECK(is_exported_settings(first.get("")) && second.set("", first.get("")).empty());
  CHECK(second.get("") == first.get(""));
  CHECK(read_app(second, "a.exe").method == "telex" && read_app(second, "a.exe").no_capitals);
  CHECK(second.set(json_path({"apps", "a.exe", "method"}), "null").empty());
  CHECK(read_app(second, "a.exe").method.empty());
  for (const char *bad : {"", "[]", "{}", "{\"macros\":1}", "null", "{\"macros\":{}"}) {
    CHECK(!is_exported_settings(bad));
  }
}

void recording_shortcuts() {
  using State = ShortcutRecorder::Step::State;
  ShortcutRecorder lone;
  CHECK(lone.press(0xA2, 0).state == State::Going && lone.release(0xA2).shortcut == "ctrl");
  ShortcutRecorder pair;
  pair.press(0xA0, 0);
  pair.press(0xA4, 0);
  CHECK(pair.release(0xA0).state == State::Going && pair.release(0xA4).shortcut == "alt+shift");
  ShortcutRecorder combined;
  combined.press(0xA2, 0);
  CHECK(combined.press(0x70, 0).state == State::Going);  // F1 types nothing
  CHECK(combined.release(0xA2).state == State::Going);
  combined.press(0x5B, 0);
  CHECK(combined.press('Z', 'z').shortcut == "cmd+z");
  CHECK(ShortcutRecorder().press(' ', ' ').shortcut == "space");
  CHECK(ShortcutRecorder().press(0x1B, 0x1B).state == State::Cancelled);
  CHECK(ShortcutRecorder(true).press(0x1B, 0x1B).shortcut == "esc");
}

void only_apps_the_user_set_up_are_listed() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  CHECK(!telex_used(core));
  // Remembered only: a language, and a pin that was taken off again.
  CHECK(core.set(json_path({"apps", "seen.exe", "vietnamese"}), "false").empty());
  CHECK(write_app_language(core, "unpinned.exe", AppLanguage::English).empty());
  CHECK(write_app_language(core, "unpinned.exe", AppLanguage::Last).empty());
  CHECK(listed_apps(read_apps(core), {}, false).empty());
  CHECK(listed_apps(read_apps(core), {}, true).size() == 2);
  CHECK(listed_apps(read_apps(core), {"seen.exe"}, false).size() == 1);
  CHECK(write_app_language(core, "pinned.exe", AppLanguage::English).empty());
  CHECK(core.set(json_path({"apps", "method.exe", "method"}), "\"telex\"").empty());
  CHECK(core.set(json_path({"apps", "capitals.exe", "no_capitals"}), "true").empty());
  CHECK(core.set(json_path({"apps", "output.exe", "output"}), "\"select\"").empty());
  CHECK(core.set(json_path({"apps", "delay.exe", "delay_ms"}), "5").empty());
  CHECK(listed_apps(read_apps(core), {}, false).size() == 5);
  CHECK(telex_used(core));  // by one app, though the settings say VNI
}

void macros_are_searched_without_marks() {
  const Macro macro{"vn", "Đất nước\nViệt Nam"};
  for (const char *found : {"", "VN", "dat nuoc", "ĐẤT", "nuoc viet", "vie\u0323t"}) {
    CHECK(matches_search(macro, found));
  }
  CHECK(!matches_search(macro, "vietnam"));
}

void macro_names_never_replace_another() {
  const std::vector<Macro> macros{{"vn", "Việt Nam"}, {"ko", "không"}};
  for (const char *bad : {"", "a b", "a\t", "a\n", "a\u00a0b", "a\u3000"}) {
    CHECK(check_macro_name(bad, "", macros) == NameProblem::Invalid);
  }
  CHECK(check_macro_name("vn", "", macros) == NameProblem::Taken);
  CHECK(check_macro_name("vn", "ko", macros) == NameProblem::Taken);
  CHECK(check_macro_name("vn", "vn", macros) == NameProblem::None);
  CHECK(check_macro_name("VN", "", macros) == NameProblem::None);  // the core tells them apart
}

void ready_made_icons_are_recognised() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  CHECK(uses_preset(core, icon_presets()[0]));  // the icons VKey starts with
  for (const IconPreset &preset : icon_presets()) {
    CHECK(write_preset(core, preset).empty() && uses_preset(core, preset));
  }
  CHECK(core.set(json_path({"icon", "english", "value"}), "\"EN\"").empty());
  for (const IconPreset &preset : icon_presets()) CHECK(!uses_preset(core, preset));
}

void the_debug_log_stays_small() {
  TempSettings settings;
  const std::filesystem::path path = settings.path;
  std::filesystem::create_directories(path.parent_path());
  { DebugLog(path).write("off"); }
  CHECK(!std::filesystem::exists(path));
  {
    DebugLog log(path, 100);
    log.enable(true);
    for (int i = 0; i < 20; ++i) log.write("line " + std::to_string(i));
  }
  std::string last, line;
  for (std::ifstream file(path); std::getline(file, line);) last = line;
  CHECK(last.ends_with("line 19"));
  CHECK(std::filesystem::file_size(path) <= 100);
  CHECK(std::filesystem::file_size(path.string() + ".old") <= 100);
}

}  // namespace

void settings_tests() {
  settings_move_to_another_computer();
  recording_shortcuts();
  the_debug_log_stays_small();
  json();
  rules_and_macros_survive_odd_names();
  saving();
  small_parsers();
  only_apps_the_user_set_up_are_listed();
  macros_are_searched_without_marks();
  macro_names_never_replace_another();
  ready_made_icons_are_recognised();
}
