#include "desk.h"
#include "modifiers.h"

using namespace vkey;

namespace {

void input_is_noticed_until_forgotten() {
  Desk desk;
  desk.up_key('A');
  CHECK(!desk.router.input_seen());
  desk.type("a");
  CHECK(desk.router.input_seen());
  desk.router.forget_input();
  CHECK(!desk.router.input_seen());
  // As the mouse hook does.
  desk.router.note_input();
  CHECK(desk.router.input_seen());
}

void the_reported_bug() {
  Desk plain;
  plain.app.suggestion = u"docs.example";
  plain.type("D9");
  CHECK(plain.app.text == u"dđ");  // what other keyboards do

  Desk browser(true);
  browser.app.suggestion = u"docs.example";
  browser.type("D9");
  CHECK(browser.app.text == u"đ");
}

void typing_with_shift_held() {
  for (const char *output : {"\"backspace\"", "\"guard\"", "\"select\""}) {
    Desk desk;
    CHECK(desk.core.set(json_path({"method"}), "\"telex\"").empty());
    CHECK(desk.core.set(json_path({"apps", "app.exe", "output"}), output).empty());
    desk.down_key(0xA0);
    desk.type("DDAAS");
    CHECK(desk.app.text == u"ĐẤ");
    CHECK(desk.app.shift && desk.app.commands.empty());
    desk.up_key(0xA0);
    CHECK(!desk.app.shift && desk.down == 0);
  }
}

void enter_comes_after_the_macro() {
  Desk desk;
  CHECK(desk.core.set(json_path({"macros", "BR"}), "\"x\\ny\"").empty());
  desk.down_key(0xA0);
  desk.type("BR");
  desk.up_key(0xA0);
  desk.type("\r");
  CHECK(desk.app.text == u"x\ny\n");
  desk.type("A");
  CHECK(desk.app.text == u"x\ny\na");
}

void releases_match_presses() {
  Desk desk;
  desk.type("A");
  const size_t before = desk.sent.size();
  desk.down_key('1');
  desk.up_key('1');
  for (size_t i = before; i < desk.sent.size(); ++i) CHECK(desk.sent[i].vk != '1');
  desk.down_key('B');
  CHECK(!desk.event({'B', 1, false, true}));
}

void shortcuts() {
  Desk desk;
  desk.down_key(0xA2);
  desk.down_key(0xA0);
  desk.down_key(0xA0);  // auto-repeat must not cancel the shortcut
  desk.up_key(0xA0);
  desk.up_key(0xA2);
  CHECK(desk.switches == 1 && !desk.core.vietnamese());

  CHECK(desk.core.set(json_path({"switch_hotkey"}), "\"alt+z\"").empty());
  desk.sent.clear();
  desk.down_key(0xA4);
  desk.type("Z");
  desk.up_key(0xA4);
  CHECK(desk.switches == 2 && desk.core.vietnamese());
  const std::vector<KeyEvent> masked{
      {0xA4, 1}, {0xE8, 0}, {0xE8, 0, false, true}, {0xA4, 1, false, true}};
  CHECK(desk.sent == masked);
}

void switching_converts_the_word() {
  Desk desk(true);
  desk.core.set_vietnamese(false);
  desk.type("VIE6T5");
  desk.down_key(0xA2);
  desk.down_key(0xA0);
  desk.up_key(0xA0);  // Ctrl is still down, and must not turn a Backspace into Ctrl+Backspace
  CHECK(desk.app.text == u"việt" && desk.switches == 1 && desk.core.vietnamese());
  desk.up_key(0xA2);
  CHECK(desk.down == 0 && desk.app.commands.empty());

  desk.core.set_vietnamese(false);
  CHECK(desk.core.set(json_path({"auto_switch"}), "true").empty());
  CHECK(desk.core.set(json_path({"undo_hotkey"}), "\"ctrl\"").empty());
  desk.type(" VIE6T5 ");
  CHECK(desk.app.text == u"việt việt " && desk.switches == 2 && desk.core.vietnamese());
  desk.down_key(0xA2);
  desk.up_key(0xA2);
  CHECK(desk.app.text == u"việt vie6t5 " && desk.switches == 3 && !desk.core.vietnamese());
}

void a_held_shortcut_switches_once() {
  Desk desk;
  CHECK(desk.core.set(json_path({"switch_hotkey"}), "\"ctrl+z\"").empty());
  desk.down_key(0xA2);
  for (int i = 0; i < 4; ++i) desk.down_key('Z');
  CHECK(desk.switches == 1);
  desk.up_key('Z');
  desk.type("Z");
  CHECK(desk.switches == 2);
  desk.up_key(0xA2);
  CHECK(desk.app.text.empty() && desk.app.commands.empty() && desk.down == 0);
}

void other_uses_of_the_shortcut_keys() {
  Desk desk;
  const auto with_ctrl_shift = [&](auto action) {
    desk.down_key(0xA2);
    desk.down_key(0xA0);
    action();
    desk.up_key(0xA0);
    desk.up_key(0xA2);
  };
  with_ctrl_shift([&] { desk.type("T"); });
  with_ctrl_shift([&] { desk.router.on_scroll(); });
  with_ctrl_shift([&] { desk.router.jump(); });
  with_ctrl_shift([&] { desk.type("\x14"); });  // Caps Lock
  desk.input_method = true;
  with_ctrl_shift([&] { desk.type("T"); });
  CHECK(desk.switches == 0);
  desk.input_method = false;
  CHECK(desk.core.set(json_path({"switch_hotkey"}), "\"ctrl+shift+1\"").empty());
  with_ctrl_shift([&] { desk.type("1"); });
  CHECK(desk.switches == 1);
}

void a_paced_edit_stops_in_another_window() {
  std::promise<void> open;
  Desk desk;
  desk.gate = open.get_future().share();
  CHECK(desk.core.set(json_path({"method"}), "\"telex\"").empty());
  CHECK(desk.core.set(json_path({"apps", "app.exe", "delay_ms"}), "5").empty());
  desk.down_key(0xA0);
  desk.type("AS");  // Shift goes up, then the worker waits at the gate
  while (desk.pauses == 0) std::this_thread::yield();
  desk.window = 2;
  desk.type("B");
  desk.up_key(0xA0);
  open.set_value();
  desk.finish_writing();
  CHECK(desk.app.text == u"AB");
  CHECK(desk.down == 0 && !desk.app.shift);
}

void a_release_the_hook_missed() {
  Desk desk;
  desk.down_key(0xA2);
  desk.down_key(0xA0);
  desk.down = 0;  // let go on the lock screen
  desk.type("A1");
  CHECK(desk.switches == 0 && desk.app.text.ends_with(u"á"));
}

void paced_keys_stay_in_order() {
  std::promise<void> open;
  Desk desk;
  desk.gate = open.get_future().share();
  CHECK(desk.core.set(json_path({"apps", "app.exe", "delay_ms"}), "5").empty());
  desk.type("A1");  // the worker now waits at the gate
  CHECK(desk.queue.busy());
  CHECK(desk.event({'N', 1}) && desk.event({'N', 1, false, true}));
  desk.down_key(0xA0);
  desk.type("B");
  desk.up_key(0xA0);
  desk.type(" A2\r");
  CHECK(desk.event({0xA2, 0x21D}) && desk.event({0xA2, 0x21D, false, true}));
  open.set_value();
  desk.finish_writing();
  CHECK(desk.app.text == u"ánB à\n");
  CHECK(desk.pauses > 5 && desk.down == 0);
  for (const KeyEvent &event : desk.sent) CHECK(event.scan != 0x21D);
  CHECK(!desk.event({'C', 1}));
}

void a_long_macro_leaves_the_hook() {
  Desk desk;
  const std::string value(1000, 'x');
  CHECK(desk.core.set(json_path({"macros", "a"}), json_quote(value)).empty());
  desk.type("A\rB");
  desk.finish_writing();
  CHECK(desk.app.text == std::u16string(1000, u'x') + u"\nb");
}

void closing_sends_what_is_left() {
  std::vector<KeyEvent> sent;
  std::vector<KeyEvent> events;
  for (uint16_t i = 0; i < 50; ++i) events.push_back({0, i});
  {
    OutputQueue queue({[&](auto batch) { sent.insert(sent.end(), batch.begin(), batch.end()); },
                       [](uint32_t) {}, [] { return uintptr_t{1}; }});
    queue.write(events, {5, 1});
  }
  CHECK(sent == events);
}

}  // namespace

void key_router_tests() {
  input_is_noticed_until_forgotten();
  the_reported_bug();
  typing_with_shift_held();
  enter_comes_after_the_macro();
  releases_match_presses();
  shortcuts();
  switching_converts_the_word();
  a_held_shortcut_switches_once();
  other_uses_of_the_shortcut_keys();
  a_paced_edit_stops_in_another_window();
  a_release_the_hook_missed();
  paced_keys_stay_in_order();
  a_long_macro_leaves_the_hook();
  closing_sends_what_is_left();
}
