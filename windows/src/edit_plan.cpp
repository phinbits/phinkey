#include "edit_plan.h"

#include "modifiers.h"
#include "vkey.h"

namespace vkey {
namespace {

// A narrow no-break space: invisible, and typing it replaces a selected suggestion.
constexpr char16_t kGuard = 0x202F;

class Planner {
 public:
  Planner(std::vector<KeyEvent> &out, unsigned held) : out_(out), original_(held), now_(held) {
    mask_menu();
    hold(held & ~(kCtrls | kMenuOpeners));
  }

  void unit(char16_t unit) { append_press(out_, {0, static_cast<uint16_t>(unit)}); }

  void plain_key(KeyEvent key) {
    hold(now_ & ~kShifts);
    append_press(out_, key);
  }

  void select_left(uint32_t count) {
    const unsigned before = now_;
    if (!(now_ & kShifts)) hold(now_ | kLeftShift);
    for (uint32_t i = 0; i < count; ++i) append_press(out_, keys::kLeft);
    hold(before);
  }

  void text(std::u16string_view text) {
    for (size_t i = 0; i < text.size(); ++i) {
      const bool newline = text[i] == u'\n' || text[i] == u'\r';
      if (!newline) {
        unit(text[i]);
        continue;
      }
      if (text[i] == u'\r' && i + 1 < text.size() && text[i + 1] == u'\n') ++i;
      plain_key(keys::kEnter);
    }
  }

  void finish() {
    hold(original_);
    mask_menu();
  }

 private:
  // Alt or Win let go, or pressed again, with nothing else in between would open a menu.
  void mask_menu() {
    if (original_ & kMenuOpeners) append_press(out_, keys::kMenuMask);
  }

  void hold(unsigned wanted) {
    for (const ModifierKey &key : kModifierKeys) {
      if ((now_ ^ wanted) & key.bit) {
        KeyEvent event = key.press;
        event.up = !(wanted & key.bit);
        out_.push_back(event);
      }
    }
    now_ = wanted;
  }

  std::vector<KeyEvent> &out_;
  const unsigned original_;
  unsigned now_;
};

void remove(Planner &planner, const EditRequest &edit) {
  if (edit.method == VK_WRITE_SELECT) {
    planner.select_left(edit.backspaces);
    if (edit.text.empty()) planner.plain_key(keys::kBackspace);
    return;
  }
  uint32_t count = edit.backspaces;
  if (edit.method == VK_WRITE_GUARD) {
    planner.unit(kGuard);
    ++count;
  }
  for (uint32_t i = 0; i < count; ++i) planner.plain_key(keys::kBackspace);
}

}  // namespace

void append_press(std::vector<KeyEvent> &out, KeyEvent key) {
  key.up = false;
  out.push_back(key);
  key.up = true;
  out.push_back(key);
}

void append_edit(std::vector<KeyEvent> &out, const EditRequest &edit) {
  Planner planner(out, edit.held);
  if (edit.backspaces > 0) remove(planner, edit);
  planner.text(edit.text);
  planner.finish();
}

}  // namespace vkey
