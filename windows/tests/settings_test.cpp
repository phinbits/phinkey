#include "check.h"
#include "command_line.h"
#include "debug_log.h"
#include "icon_colors.h"
#include "json.h"
#include "settings_file.h"
#include "settings_model.h"
#include "start_window.h"
#include "wide_text.h"
#include "strings.h"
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
  const AppRule app = read_app(core, name);
  CHECK(app.id == name && language_of(app) == AppLanguage::English);
  CHECK(output_index(app.output) == 3 && output_index("auto") == 0);
  CHECK(write_app_language(core, name, AppLanguage::Last).empty());
  CHECK(language_of(read_app(core, name)) == AppLanguage::Last);
  CHECK(core.set(json_path({"macros", ":->"}), json_quote("→\n\"")).empty());
  const auto macros = Json::parse(core.get(json_path({"macros"})));
  CHECK(macros && macros->find(":->") && macros->find(":->")->text == "→\n\"");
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
  bool skipped = false;
  CHECK(is_exported_settings(first.get("")) &&
        second.import_settings(first.get(""), skipped).empty());
  CHECK(second.get("") == first.get(""));
  CHECK(read_app(second, "a.exe").method == "telex" && read_app(second, "a.exe").no_capitals);
  CHECK(second.set(json_path({"apps", "a.exe", "method"}), "null").empty());
  CHECK(read_app(second, "a.exe").method.empty());
  for (const char *bad : {"", "[]", "{}", "{\"macros\":1}", "null", "{\"macros\":{}"}) {
    CHECK(!is_exported_settings(bad));
  }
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

void the_start_says_what_happened_to_the_settings_file() {
  CHECK(start_notice(VK_OPENED_WHOLE, "").empty());
  CHECK(start_notice(VK_OPENED_SKIPPED, "settings.json.broken1") ==
        fill(S_SETTINGS_SKIPPED, L"settings.json.broken1"));
  CHECK(start_notice(VK_OPENED_KEPT, "why") == fill(S_SETTINGS_KEPT, L"why"));
  CHECK(start_notice(VK_OPENED_BROKEN, "why") == fill(S_SETTINGS_BROKEN, L"why"));
  TempSettings settings;
  std::filesystem::create_directories(std::filesystem::path(settings.path).parent_path());
  std::ofstream(settings.path) << R"({"a_new_setting":1})";
  std::string problem;
  Core core(settings.path, problem);
  CHECK(core.opened() == VK_OPENED_SKIPPED && problem.ends_with(".broken1"));
}

void settings_of_a_newer_version_are_imported_and_said_so() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  bool skipped = true;
  CHECK(core.import_settings(R"({"macros":{"vn":"Việt Nam"}})", skipped).empty() && !skipped);
  CHECK(core.import_settings(R"({"macros":{},"a_new_setting":1})", skipped).empty() && skipped);
  CHECK(!core.import_settings("[]", skipped).empty() && !skipped);
}

void the_window_opens_by_itself_only_when_there_is_something_to_show() {
  const auto at = [](Start start) { return start_window(start); };
  CHECK(at({L"", true, false, false}) == StartWindow::Welcome);
  CHECK(at({L"", true, false, true}) == StartWindow::Welcome);
  CHECK(at({L"", true, true, true}) == StartWindow::Settings);
  CHECK(at({L"", true, true, false}) == StartWindow::None);
  CHECK(at({L"--tray", true, false, false}) == StartWindow::None);
  CHECK(at({L"--replace", true, true, true}) == StartWindow::None);
  CHECK(at({L"", false, false, false}) == StartWindow::None);  // PhinKeyLite.exe has none
  CHECK(at({L"--replace", true, true, false, true}) == StartWindow::Updated);
  CHECK(at({L"--replace", false, true, false, true}) == StartWindow::None);
}

void an_icon_is_drawn_in_colours_that_can_be_read() {
  const auto picture = [](const char *foreground, const char *background) {
    return IconStyle{"image", "", foreground, background, false};
  };
  const auto letter = [](const char *foreground, const char *background) {
    return IconStyle{"text", "V", foreground, background, false};
  };
  CHECK(cuts_out(letter("", kAutomaticColor)) && cuts_out(picture(kAutomaticColor, kAutomaticColor)));
  CHECK(cuts_out(picture("#00FF00", kAutomaticColor)) && !cuts_out(picture("", kAutomaticColor)));
  CHECK(!cuts_out(letter("", "#D32F2F")) && !cuts_out(letter("", "")));
  CHECK(box_color(picture("", kAutomaticColor)) == 0xFFFFFFu);
  CHECK(!box_color(letter("", kAutomaticColor)) && !box_color(letter("", kRedKey)));
  CHECK(box_color(letter("", "#D32F2F")) == 0xD32F2Fu);
  // What is chosen, then the key's own, then what can be read on the box or the taskbar.
  CHECK(ink_color(letter("#123456", kRedKey), false) == 0x123456u);
  CHECK(ink_color(letter("", kRedKey), false) == 0xCB2B28u);
  CHECK(ink_color(letter("", kBlueKey), true) == 0x1F5FBFu);
  CHECK(ink_color(letter("", ""), true) == 0x1A1A1Au && ink_color(letter("", ""), false) == 0xFFFFFFu);
  CHECK(ink_color(letter("", "#000000"), true) == 0xFFFFFFu);
  CHECK(ink_color(picture(kAutomaticColor, "#FFFFFF"), false) == 0x1A1A1Au);
}

}  // namespace

void settings_tests() {
  an_icon_is_drawn_in_colours_that_can_be_read();
  the_window_opens_by_itself_only_when_there_is_something_to_show();
  settings_of_a_newer_version_are_imported_and_said_so();
  the_start_says_what_happened_to_the_settings_file();
  settings_move_to_another_computer();
  the_debug_log_stays_small();
  json();
  rules_and_macros_survive_odd_names();
  saving();
  small_parsers();
}
