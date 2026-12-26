// A text field that reacts to key events the way Windows apps do.
#pragma once

#include "key_event.h"

#include <span>
#include <string>

struct FakeApp {
  std::u16string text;
  size_t selected = 0;         // units selected before the caret
  std::u16string suggestion;   // an address bar completes the text with this and selects the rest
  bool shift = false;
  bool ctrl = false;
  bool alt = false;
  std::u16string commands;     // keys that did something else because of a held modifier

  void receive(std::span<const vkey::KeyEvent> events);

 private:
  void press(const vkey::KeyEvent &key);
  void insert(char16_t unit);
  void erase();
};
