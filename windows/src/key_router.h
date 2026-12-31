// Decides what happens to each key: let through, swallowed, or replaced by an edit.
#pragma once

#include "core.h"
#include "key_event.h"
#include "key_ledger.h"
#include "output_queue.h"

#include <atomic>
#include <vector>

namespace vkey {

// What the router needs from the machine. Called from the hook, so it must never block.
class Keyboard {
 public:
  virtual ~Keyboard() = default;
  // held is what is down with the key. A command is read as if only the key was pressed, so that
  // Ctrl+Shift+1 is about "1" and not "!".
  virtual Typed read(const KeyEvent &key, unsigned held) = 0;
  // The ModifierBit flags of the keys that are down, without the event being handled.
  virtual unsigned held() const = 0;
  virtual uintptr_t front() const = 0;  // the window in front
  virtual void language_switched() = 0;
  // An edit is about to be written. Only its size is told, never its text.
  virtual void edited(uint32_t backspaces, size_t units) = 0;
};

// Used from the hook thread only, except set_paused.
class KeyRouter {
 public:
  KeyRouter(Core &core, OutputQueue &queue, Keyboard &keyboard);

  // True when the key must be swallowed.
  bool on_key(const KeyEvent &key);
  void jump() { core_.jump(); }
  // Scrolling moves no caret, but Ctrl+Shift+wheel is no switch shortcut.
  void on_scroll();
  // While paused every key goes to the app untouched, so that a shortcut can be recorded.
  void set_paused(bool paused) { paused_ = paused; }
  // Whether a key or a mouse button has gone down since forget_input. For any thread.
  bool input_seen() const { return input_seen_; }
  void note_input() { input_seen_ = true; }
  void forget_input() { input_seen_ = false; }

 private:
  void follow_held(unsigned held);
  KeyOutcome report_modifiers();
  bool on_modifier(const KeyEvent &key);
  bool on_press(const KeyEvent &key);
  bool replace(const KeyEvent &key, const KeyOutcome &outcome);
  bool after_shortcut(const KeyEvent &release, unsigned held_before, const KeyOutcome &outcome);
  void plan_edit(const KeyOutcome &outcome);
  bool deliver(const KeyEvent &key);
  bool forward(const KeyEvent &key);

  Core &core_;
  OutputQueue &queue_;
  Keyboard &keyboard_;
  KeyLedger ledger_;
  unsigned held_ = 0;
  uint32_t reported_ = 0;
  uint32_t delay_ms_ = 0;
  uint16_t shortcut_key_ = 0;  // still down since it was used as a shortcut
  std::atomic<bool> paused_ = false;
  std::atomic<bool> input_seen_ = false;
  // Kept between keys so that typing doesn't allocate.
  std::u16string text_;
  std::vector<KeyEvent> plan_;
};

}  // namespace vkey
