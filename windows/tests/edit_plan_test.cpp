#include "check.h"
#include "edit_plan.h"
#include "fake_app.h"
#include "modifiers.h"
#include "vkey.h"

using namespace vkey;

namespace {

FakeApp run(const std::u16string &before, const EditRequest &edit) {
  FakeApp app;
  app.text = before;
  app.shift = edit.held & kShifts;
  app.ctrl = edit.held & kCtrls;
  std::vector<KeyEvent> plan;
  append_edit(plan, edit);
  app.receive(plan);
  CHECK(app.shift == static_cast<bool>(edit.held & kShifts));
  CHECK(app.ctrl == static_cast<bool>(edit.held & kCtrls));
  CHECK(app.commands.empty());
  CHECK(app.selected == 0);
  return app;
}

void every_method_with_every_held_modifier() {
  for (const uint32_t method : {VK_WRITE_BACKSPACE, VK_WRITE_GUARD, VK_WRITE_SELECT}) {
    for (unsigned held = 0; held < 16; ++held) {
      CHECK(run(u"abcd", {2, u"xyz", method, held}).text == u"abxyz");
      CHECK(run(u"abcd", {2, u"", method, held}).text == u"ab");
      CHECK(run(u"abcd", {0, u"x", method, held}).text == u"abcdx");
      CHECK(run(u"abcd", {1, u"a\nb\r\nc\rd", method, held}).text == u"abca\nb\nc\nd");
      CHECK(run(u"abcd", {1, u"\n", method, held}).text == u"abc\n");
    }
  }
}

void exact_events() {
  std::vector<KeyEvent> plan;
  append_edit(plan, {1, u"đ", VK_WRITE_GUARD, 0});
  const std::vector<KeyEvent> guard{
      {0, 0x202F}, {0, 0x202F, false, true}, {8, 0x0E}, {8, 0x0E, false, true},
      {8, 0x0E},   {8, 0x0E, false, true},   {0, 0x111}, {0, 0x111, false, true}};
  CHECK(plan == guard);

  plan.clear();
  append_edit(plan, {1, u"Đ", VK_WRITE_BACKSPACE, kRightShift});
  const std::vector<KeyEvent> shifted{{0xA1, 0x36, true, true}, {8, 0x0E}, {8, 0x0E, false, true},
                                      {0, 0x110}, {0, 0x110, false, true}, {0xA1, 0x36, true}};
  CHECK(plan == shifted);
}

void surrogate_pairs() {
  std::vector<KeyEvent> plan;
  append_edit(plan, {0, u"\U0001F600", VK_WRITE_BACKSPACE, 0});
  const std::vector<KeyEvent> pair{
      {0, 0xD83D}, {0, 0xD83D, false, true}, {0, 0xDE00}, {0, 0xDE00, false, true}};
  CHECK(plan == pair);
  for (const uint32_t method : {VK_WRITE_BACKSPACE, VK_WRITE_GUARD, VK_WRITE_SELECT}) {
    CHECK(run(u"a\U0001F600", {1, u"b", method, 0}).text == u"ab");
  }
}

}  // namespace

void edit_plan_tests() {
  every_method_with_every_held_modifier();
  exact_events();
  surrogate_pairs();
}
