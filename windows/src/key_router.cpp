#include "key_router.h"

#include "edit_plan.h"
#include "modifiers.h"

namespace vkey {
namespace {

bool is_lock_key(uint16_t vk) {
  constexpr uint16_t kCapsLock = 0x14, kNumLock = 0x90, kScrollLock = 0x91;
  return vk == kCapsLock || vk == kNumLock || vk == kScrollLock;
}

}  // namespace

KeyRouter::KeyRouter(Core &core, OutputQueue &queue, Keyboard &keyboard)
    : core_(core), queue_(queue), keyboard_(keyboard) {
  plan_.reserve(kMaxBatch);
}

bool KeyRouter::on_key(const KeyEvent &key) {
  if (!key.up) note_input();
  const bool paused = paused_;
  // Also disarms the shortcuts made of modifiers, so that none fires while being recorded.
  if (paused) core_.jump();
  // While keys wait in the queue the system's state is behind, so only held_ is right.
  if (!queue_.busy()) follow_held(keyboard_.held());
  if (modifier_bit(key.vk)) return on_modifier(key);
  if (!key.up && paused) {
    // Still held when recording ends, it must not fire the shortcut it just became.
    shortcut_key_ = key.vk;
    return deliver(key);
  }
  if (!key.up) return on_press(key);
  if (key.vk == shortcut_key_) shortcut_key_ = 0;
  return ledger_.released(key.vk) || forward(key);
}

// Catches up after changes the hook never saw, such as a release on the lock screen.
void KeyRouter::follow_held(unsigned held) {
  if (held == held_) return;
  held_ = held;
  core_.jump();
  report_modifiers();
}

void KeyRouter::on_scroll() {
  if (is_command(held_)) core_.jump();
}

KeyOutcome KeyRouter::report_modifiers() {
  const uint32_t mods = core_modifiers(held_);
  if (mods == reported_) return {};
  reported_ = mods;
  shortcut_key_ = 0;
  const KeyOutcome outcome = core_.modifiers(mods, text_);
  if (outcome.switched) keyboard_.language_switched();
  return outcome;
}

bool KeyRouter::on_modifier(const KeyEvent &key) {
  const unsigned bit = modifier_bit(key.vk);
  const unsigned before = held_;
  held_ = key.up ? held_ & ~bit : held_ | bit;
  const KeyOutcome outcome = report_modifiers();
  const bool opens_menu = outcome.switched && (before & kMenuOpeners);
  if (outcome.has_edit || opens_menu) return after_shortcut(key, before, outcome);
  return forward(key);
}

// A shortcut of modifiers only fired. The release is sent again ahead of the edit, so that the
// backspaces don't arrive with the modifier still down.
bool KeyRouter::after_shortcut(const KeyEvent &release, unsigned held_before,
                               const KeyOutcome &outcome) {
  plan_.clear();
  if (held_before & kMenuOpeners) append_press(plan_, keys::kMenuMask);
  plan_.push_back(release);
  if (outcome.has_edit) plan_edit(outcome);
  queue_.write(plan_, {delay_ms_, keyboard_.front()});
  return true;
}

void KeyRouter::plan_edit(const KeyOutcome &outcome) {
  append_edit(plan_, {outcome.backspaces, text_, outcome.method, held_});
  delay_ms_ = outcome.delay_ms;
  keyboard_.edited(outcome.backspaces, text_.size());
}

bool KeyRouter::on_press(const KeyEvent &key) {
  if (is_lock_key(key.vk) && !is_command(held_)) return forward(key);
  // Held down, the shortcut repeats, and would switch back and forth.
  if (key.vk == shortcut_key_) return true;
  const Typed typed = keyboard_.read(key, held_);
  const KeyOutcome outcome = core_.key(typed, core_modifiers(held_), text_);
  if (outcome.switched) keyboard_.language_switched();
  if (outcome.has_edit || outcome.consumed) return replace(key, outcome);
  return deliver(key);
}

bool KeyRouter::deliver(const KeyEvent &key) {
  ledger_.delivered(key.vk);
  return forward(key);
}

// The key itself is sent again after the edit instead of being let through, because a simulated
// key and the one being handled have no promised order.
bool KeyRouter::replace(const KeyEvent &key, const KeyOutcome &outcome) {
  plan_.clear();
  if (outcome.has_edit) {
    plan_edit(outcome);
  } else if (held_ & kMenuOpeners) {
    append_press(plan_, keys::kMenuMask);
  }
  // A shortcut held a little long repeats, and the repeat must not switch back or reach the app.
  const bool is_shortcut = !outcome.has_edit || is_command(held_) || key.vk == keys::kEscape.vk;
  if (outcome.consumed && is_shortcut) shortcut_key_ = key.vk;
  if (outcome.consumed) {
    ledger_.swallowed(key.vk);
  } else {
    ledger_.delivered(key.vk);
    plan_.push_back(key);
  }
  queue_.write(plan_, {outcome.has_edit ? delay_ms_ : 0, keyboard_.front()});
  return true;
}

bool KeyRouter::forward(const KeyEvent &key) {
  if (!queue_.busy()) return false;
  // Sending the right Alt again makes Windows add this key again.
  if (key.scan != kAltGrCtrlScan) queue_.write({&key, 1}, {delay_ms_});
  return true;
}

}  // namespace vkey
