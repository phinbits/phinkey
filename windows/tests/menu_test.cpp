#include "check.h"
#include "macro_file.h"
#include "settings_model.h"
#include "strings.h"
#include "temp_settings.h"
#include "tray_model.h"
#include "wide_text.h"

#include <algorithm>

using namespace vkey;

namespace {

const MenuItem *find(const std::vector<MenuItem> &items, std::wstring_view text) {
  for (const MenuItem &item : items) {
    if (item.text == text) return &item;
    if (const MenuItem *inside = find(item.items, text)) return inside;
  }
  return nullptr;
}

// Chooses an item as the program does, and returns the core's answer.
std::string choose(Core &core, const TrayMenu &menu, const MenuItem &item) {
  const Change &change = menu.changes.at(item.command - kMenuChange);
  return core.set(change.path, change.value);
}

bool all_accepted(Core &core, const TrayMenu &menu, const std::vector<MenuItem> &items) {
  for (const MenuItem &item : items) {
    if (!all_accepted(core, menu, item.items)) return false;
    if (item.command < kMenuChange || !item.enabled) continue;
    const std::string before = core.get("[]");
    bool skipped = false;
    if (!choose(core, menu, item).empty() || !core.import_settings(before, skipped).empty()) {
      return false;
    }
  }
  return true;
}

void every_item_writes_a_setting_the_core_takes() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  CHECK(core.set(json_path({"method"}), "\"telex\"").empty());
  CHECK(core.set(json_path({"undo_hotkey"}), "\"esc\"").empty());
  const TrayMenu menu = tray_menu(core, {.app = "a.exe"});
  CHECK(all_accepted(core, menu, menu.items));
}

void the_menu_follows_the_settings() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  CHECK(core.set(json_path({"method"}), "\"vni\"").empty());
  TrayMenu menu = tray_menu(core, {});
  CHECK(!find(menu.items, S_TELEX_W) && !find(menu.items, S_RESTORE_ENGLISH));
  CHECK(!find(menu.items, S_MENU_SETTINGS) && !find(menu.items, S_DELAY));
  CHECK(find(menu.items, S_RESTORE_MISSPELT)->enabled);
  CHECK(choose(core, menu, *find(menu.items, S_SPELL_CHECK)).empty());
  CHECK(core.set(json_path({"apps", "a&b.exe", "method"}), "\"telex\"").empty());
  CHECK(core.set(json_path({"apps", "a&b.exe", "delay_ms"}), "7").empty());
  menu = tray_menu(core, {.app = "a&b.exe", .has_window = true});
  CHECK(find(menu.items, S_TELEX_W) && find(menu.items, S_MENU_SETTINGS));
  CHECK(!find(menu.items, S_RESTORE_MISSPELT)->enabled);
  CHECK(!find(menu.items, S_NO_CAPITALS)->enabled);
  CHECK(find(menu.items, fill(S_MENU_APP, L"a&&b.exe")));
  CHECK(find(menu.items, L"7 ms")->checked);
  // Its Telex options stay when another app is in front.
  menu = tray_menu(core, {.app = "b.exe", .blocked_by = L"a&b"});
  CHECK(find(menu.items, S_TELEX_W) && find(menu.items, fill(S_MENU_BLOCKED, L"a&&b")));
}

std::wstring names(const std::vector<MenuItem> &items) {
  std::wstring out;
  for (const MenuItem &item : items) out += (item.text.empty() ? L"---" : item.text) + L"|";
  return out;
}

void the_menu_is_grouped_as_agreed() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  TrayMenu menu = tray_menu(core, {.app = "a.exe"});
  CHECK(names(menu.items) ==
        L"Tiếng Việt|Tiếng Anh|---|VNI|Telex|---|Khi gõ|Chính tả|Gõ tắt|Phím tắt|---|"
        L"Thiết lập cho a.exe|Hệ thống|---|Thoát|");
  CHECK(names(find(menu.items, S_MENU_TYPING)->items) ==
        L"Đặt dấu tự do|Đặt dấu kiểu hoà, thuý|Tự viết hoa đầu câu|---|Tự chuyển sang tiếng Việt|"
        L"Nhớ ngôn ngữ của từng ứng dụng|Mặc định tiếng Việt|---|"
        L"Phím w ra ư|Phím [ và ] ra ơ và ư|");
  const MenuItem *start = find(menu.items, S_START_VIETNAMESE);
  CHECK(start->checked && start->items.empty());
  CHECK(choose(core, menu, *start).empty());
  CHECK(!find(tray_menu(core, {}).items, S_START_VIETNAMESE)->checked);
  CHECK(core.get(json_path({"start_vietnamese"})) == "false");
  CHECK(names(find(menu.items, S_MENU_SHORTCUTS)->items) ==
        L"Chuyển Việt – Anh|Ctrl + Shift|Alt + Z|Ctrl + Dấu cách|---|"
        L"Phím chuyển thứ hai|Không dùng|Ctrl + Shift|Alt + Z|Ctrl + Dấu cách|---|"
        L"Khôi phục từ đang gõ|Không dùng|Esc|Ctrl|");
  CHECK(names(find(menu.items, S_MENU_SYSTEM)->items) ==
        L"Khởi động cùng máy|Chạy lại với quyền quản trị|---|Âm thanh khi chuyển ngôn ngữ|"
        L"Biểu tượng|---|Xuất cài đặt...|Nhập cài đặt...|---|Ghi nhật ký để tìm lỗi|Mở nhật ký|");
  CHECK(find(find(menu.items, S_MENU_SYSTEM)->items, S_MENU_ELEVATE));
  menu = tray_menu(core, {.blocked_by = L"x", .has_window = true});
  CHECK(menu.items[1].command == kMenuElevate);
  CHECK(!find(find(menu.items, S_MENU_SYSTEM)->items, S_MENU_ELEVATE));
  CHECK(find(menu.items, S_MENU_SETTINGS));
  menu = tray_menu(core, {.elevated = true});
  CHECK(!find(menu.items, S_MENU_ELEVATE));
}

// The shortcuts under a heading, up to the next line.
std::vector<MenuItem> group(const TrayMenu &menu, std::wstring_view heading) {
  const std::vector<MenuItem> &items = find(menu.items, S_MENU_SHORTCUTS)->items;
  auto at = std::ranges::find(items, heading, &MenuItem::text);
  CHECK(at != items.end() && !at->enabled && at->command == kMenuNone);
  std::vector<MenuItem> out;
  if (at == items.end()) return out;
  while (++at != items.end() && !at->text.empty()) out.push_back(*at);
  return out;
}

void shortcuts_show_their_keys_and_avoid_each_other() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  CHECK(core.set(json_path({"switch_hotkey"}), "\"cmd+shift+z\"").empty());
  CHECK(core.set(json_path({"undo_hotkey"}), "\"ctrl\"").empty());
  const TrayMenu menu = tray_menu(core, {});
  const std::vector<MenuItem> first = group(menu, S_SWITCH_HOTKEY);
  CHECK(find(first, L"Win + Shift + Z")->checked);
  // One mark in each group.
  for (const wchar_t *title : {S_SWITCH_HOTKEY, S_SWITCH_HOTKEY_2, S_UNDO_HOTKEY}) {
    CHECK(std::ranges::count_if(group(menu, title), &MenuItem::checked) == 1);
  }
  const std::vector<MenuItem> undo = group(menu, S_UNDO_HOTKEY);
  CHECK(find(undo, L"Ctrl")->checked && find(undo, L"Esc")->enabled);

  CHECK(core.set(json_path({"undo_hotkey"}), "\"shift+ctrl\"").empty());
  const TrayMenu taken = tray_menu(core, {});
  for (const wchar_t *title : {S_SWITCH_HOTKEY, S_SWITCH_HOTKEY_2}) {
    const std::vector<MenuItem> offered = group(taken, title);
    CHECK(!find(offered, L"Ctrl + Shift")->enabled);
    CHECK(find(offered, L"Alt + Z")->enabled);
  }
}

void the_macro_file_keeps_edits_that_are_not_loaded() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  CHECK(core.set(json_path({"macros", "vn"}), "\"Việt Nam\"").empty());
  MacroFile file("header");
  const std::string first = *file.next(core, std::nullopt);
  file.wrote(first);
  CHECK(file.load(core, first).load == MacroFile::Load::Unchanged && !file.next(core, first));

  const std::string edited = "ko:không\n";
  CHECK(!file.next(core, edited));
  CHECK(file.load(core, edited).load == MacroFile::Load::Loaded);
  CHECK(core.get(json_path({"macros"})) == "{\"ko\":\"không\"}");
  CHECK(!file.next(core, edited));  // the user's comments and order stay

  const MacroFile::Result bad = file.load(core, "ko:a\nhalf");
  CHECK(bad.load == MacroFile::Load::BadLine && bad.line == 2);
  CHECK(file.load(core, "ko:a\nhalf").load == MacroFile::Load::Unchanged);
  file.retry();
  CHECK(file.load(core, "ko:a\nhalf").load == MacroFile::Load::BadLine);
  CHECK(!file.next(core, "ko:a\nhalf"));
  CHECK(file.load(core, "").load == MacroFile::Load::Blank);
  CHECK(core.get(json_path({"macros"})) == "{\"ko\":\"không\"}");

  // Changed somewhere else, as by an import: the file is written again.
  CHECK(core.set(json_path({"macros", "k"}), "\"v\"").empty());
  CHECK(file.next(core, edited).has_value());
  CHECK(file.next(core, "\xEF\xBB\xBF\r\n").has_value());
  // Until it is, an edit doesn't undo that change.
  CHECK(file.load(core, "ko:khong\n").load == MacroFile::Load::Merged);
  CHECK(core.get(json_path({"macros"})) == "{\"k\":\"v\",\"ko\":\"khong\"}");
  CHECK(file.next(core, "ko:khong\n").has_value());
}

void the_macro_file_is_taken_up_again_after_a_restart() {
  TempSettings settings;
  std::string problem;
  Core core(settings.path, problem);
  const std::string taken = "a:1\nb:2\n";
  uint32_t line = 0;
  CHECK(core.load_macros(taken, false, line));
  const auto restarted = [&] {
    MacroFile file("header");
    file.resume(taken);
    return file;
  };
  CHECK(restarted().load(core, taken).load == MacroFile::Load::Unchanged);
  CHECK(!restarted().next(core, taken));

  // An edit with a mistake is still the user's.
  MacroFile file = restarted();
  CHECK(file.load(core, "a:1\nhalf").load == MacroFile::Load::BadLine);
  CHECK(!file.next(core, "a:1\nhalf"));

  // Only the file changed: it replaces the table, so a removed line goes.
  CHECK(restarted().load(core, "a:3\n").load == MacroFile::Load::Loaded);
  CHECK(core.get(json_path({"macros"})) == "{\"a\":\"3\"}");

  // Only the table changed: the file is written again.
  CHECK(restarted().load(core, taken).load == MacroFile::Load::Unchanged);
  CHECK(restarted().next(core, taken).has_value());

  // Both did, or it isn't known: both are kept.
  CHECK(restarted().load(core, "c:4\n").load == MacroFile::Load::Merged);
  CHECK(MacroFile("header").load(core, "d:5\n").load == MacroFile::Load::Merged);
  CHECK(core.get(json_path({"macros"})) == "{\"a\":\"3\",\"c\":\"4\",\"d\":\"5\"}");
}

}  // namespace

void menu_tests() {
  every_item_writes_a_setting_the_core_takes();
  the_menu_follows_the_settings();
  the_menu_is_grouped_as_agreed();
  shortcuts_show_their_keys_and_avoid_each_other();
  the_macro_file_keeps_edits_that_are_not_loaded();
  the_macro_file_is_taken_up_again_after_a_restart();
}
