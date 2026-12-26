#pragma once

#include "key_router.h"
#include "win.h"

#include <functional>

namespace vkey {

// The window in front, as KeyRouter and OutputQueue compare it.
uintptr_t front_window();

// Reads keys with the layout of the app in front.
class WindowsKeyboard : public Keyboard {
 public:
  struct Events {
    std::function<bool()> blocked;
    std::function<void()> switched;
    std::function<void(uint32_t backspaces, size_t units)> edited;  // must not block
  };

  explicit WindowsKeyboard(Events events) : events_(std::move(events)) {}

  Typed read(const KeyEvent &key, unsigned held) override;
  unsigned held() const override;
  uintptr_t front() const override { return front_window(); }
  void language_switched() override { events_.switched(); }
  void edited(uint32_t backspaces, size_t units) override { events_.edited(backspaces, units); }

 private:
  Typed translate(const KeyEvent &key, unsigned held, HKL layout);

  Events events_;
  bool after_dead_key_ = false;
};

}  // namespace vkey
