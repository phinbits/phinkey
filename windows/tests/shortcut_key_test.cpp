#include "desk.h"

#include <algorithm>
#include <ranges>

using namespace vkey;

namespace {

// Telex, with "as" just typed, so that there is a word to undo.
void type_a_marked_word(Desk &desk, const char *undo_hotkey) {
  CHECK(desk.core.set(json_path({"method"}), "\"telex\"").empty());
  CHECK(desk.core.set(json_path({"undo_hotkey"}), json_quote(undo_hotkey)).empty());
  desk.type("AS");
  desk.finish_writing();
  CHECK(desk.app.text == u"á");
  desk.sent.clear();
}

size_t mask_presses(const Desk &desk) {
  return static_cast<size_t>(std::ranges::count(desk.sent, KeyEvent{0xE8, 0}));
}

void a_ctrl_tap_undoes_the_word() {
  Desk desk;
  type_a_marked_word(desk, "ctrl");
  desk.down_key(0xA2);
  CHECK(desk.event({0xA2, 1, false, true}));
  CHECK(desk.app.text == u"as" && desk.app.commands.empty() && desk.down == 0);
  CHECK(desk.sent[1] == (KeyEvent{0xA2, 1, false, true}));  // released before the edit
  CHECK(mask_presses(desk) == 0);
  desk.down_key(0xA2);
  CHECK(!desk.event({0xA2, 1, false, true}));  // nothing left to undo
}

void a_lone_alt_or_win_undoes_without_opening_a_menu() {
  for (const auto &[hotkey, vk] : {std::pair{"alt", 0xA4}, std::pair{"cmd", 0x5B}}) {
    Desk desk;
    type_a_marked_word(desk, hotkey);
    const auto key = static_cast<uint16_t>(vk);
    desk.down_key(key);
    desk.up_key(key);
    CHECK(desk.app.text == u"as" && desk.app.commands.empty() && desk.down == 0);
    const std::vector<KeyEvent> start{
        {key, 1}, {0xE8, 0}, {0xE8, 0, false, true}, {key, 1, false, true}};
    CHECK(std::ranges::equal(start, desk.sent | std::views::take(4)));
  }
}

void a_lone_alt_switches_without_opening_a_menu() {
  Desk desk;
  CHECK(desk.core.set(json_path({"switch_hotkey_2"}), "\"alt\"").empty());
  desk.down_key(0xA4);
  desk.up_key(0xA4);
  CHECK(desk.switches == 1 && mask_presses(desk) == 1 && desk.down == 0);
}

void the_other_modifier_of_an_undo_shortcut_is_lifted() {
  Desk desk;
  type_a_marked_word(desk, "alt+shift");
  desk.down_key(0xA4);
  desk.down_key(0xA0);
  desk.up_key(0xA0);  // Alt is still down while the edit is written
  CHECK(desk.app.text == u"as" && desk.app.commands.empty() && desk.app.alt);
  desk.up_key(0xA4);
  CHECK(desk.down == 0 && !desk.app.alt);
}

void a_key_shortcut_with_alt_undoes() {
  Desk desk;
  type_a_marked_word(desk, "alt+z");
  desk.down_key(0xA4);
  CHECK(desk.event({'Z', 1}) && desk.event({'Z', 1}) && desk.event({'Z', 1, false, true}));
  desk.up_key(0xA4);
  CHECK(desk.app.text == u"as" && desk.app.commands.empty() && desk.down == 0);
}

void escape_is_swallowed_only_when_it_undoes() {
  Desk desk;
  type_a_marked_word(desk, "esc");
  CHECK(desk.event({0x1B, 1}));
  CHECK(desk.event({0x1B, 1}));  // auto-repeat doesn't reach the app
  CHECK(desk.event({0x1B, 1, false, true}));
  CHECK(desk.app.text == u"as" && desk.edits == 2);
  CHECK(!desk.event({0x1B, 1}) && !desk.event({0x1B, 1, false, true}));
}

void a_paced_app_is_undone_in_order() {
  Desk desk;
  CHECK(desk.core.set(json_path({"apps", "app.exe", "delay_ms"}), "5").empty());
  type_a_marked_word(desk, "ctrl");
  desk.down_key(0xA2);
  desk.up_key(0xA2);
  desk.type("B");
  desk.finish_writing();
  CHECK(desk.app.text == u"asb" && desk.app.commands.empty() && desk.down == 0);
}

void a_command_is_not_a_tap() {
  Desk desk;
  type_a_marked_word(desk, "ctrl");
  desk.down_key(0xA2);
  desk.type("C");
  desk.up_key(0xA2);
  desk.down_key(0xA2);
  desk.router.jump();  // Ctrl+click
  desk.up_key(0xA2);
  CHECK(desk.app.text == u"á" && desk.edits == 1);
}

void a_paused_router_leaves_every_key() {
  Desk desk;
  CHECK(desk.core.set(json_path({"switch_hotkey_2"}), "\"alt+z\"").empty());
  desk.router.set_paused(true);
  for (const uint16_t vk : {0xA2, 0xA0}) desk.down_key(vk);
  for (const uint16_t vk : {0xA0, 0xA2}) desk.up_key(vk);
  desk.down_key(0xA4);
  CHECK(!desk.event({'Z', 1}) && !desk.event({'Z', 1, false, true}));
  desk.up_key(0xA4);
  CHECK(desk.switches == 0 && desk.down == 0);
  desk.down_key(0xA4);
  desk.down_key('Z');
  desk.router.set_paused(false);
  CHECK(desk.event({'Z', 1}) && desk.switches == 0);  // held a little longer than the recording
  desk.up_key('Z');
  CHECK(desk.event({'Z', 1}) && desk.switches == 1);
}

}  // namespace

void shortcut_key_tests() {
  a_ctrl_tap_undoes_the_word();
  a_lone_alt_or_win_undoes_without_opening_a_menu();
  a_lone_alt_switches_without_opening_a_menu();
  the_other_modifier_of_an_undo_shortcut_is_lifted();
  a_key_shortcut_with_alt_undoes();
  escape_is_swallowed_only_when_it_undoes();
  a_paced_app_is_undone_in_order();
  a_command_is_not_a_tap();
  a_paused_router_leaves_every_key();
}
