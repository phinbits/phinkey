// The typing core behind one lock, with owned strings.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

#include "vkey.h"

namespace vkey {

// A key as the core wants it: VK_KIND_* and, for characters, the code point.
struct Typed {
  uint32_t kind = VK_KIND_JUMP;
  uint32_t ch = 0;
};

struct KeyOutcome {
  bool has_edit = false;
  bool consumed = false;
  bool switched = false;
  uint32_t backspaces = 0;
  uint32_t method = VK_WRITE_BACKSPACE;
  uint32_t delay_ms = 0;
};

std::string json_quote(std::string_view text);
std::string json_path(std::initializer_list<std::string_view> keys);

// Takes a string the core returned.
std::string take(char *text);

// Why a macro file is refused, as vk_macro_error says it.
struct MacroError {
  uint32_t problem = 0;
  uint32_t line = 0;
  uint32_t first_line = 0;
  std::string name;
};

class Core {
 public:
  // problem says why an unreadable settings file was put aside; it is empty when all is well.
  Core(const std::string &path, std::string &problem);
  // How the settings file was found at start: one of the VK_OPENED_ numbers.
  uint32_t opened() const { return vk_opened(handle_.get()); }

  KeyOutcome key(Typed typed, uint32_t mods, std::u16string &text);
  // A shortcut of modifiers only may switch the language or change the word.
  KeyOutcome modifiers(uint32_t mods, std::u16string &text);
  void jump();
  bool app(const std::string &id, bool is_browser);

  bool vietnamese() const;
  void set_vietnamese(bool vietnamese);
  void toggle();

  // JSON, or empty when there is no such setting.
  std::string get(const std::string &path) const;
  // Returns what went wrong, or an empty string.
  std::string set(const std::string &path, const std::string &json);
  // Replaces every setting with an exported file's. skipped says that some of it is from a newer
  // version and was left out. Returns what was wrong with the file, or an empty string.
  std::string import_settings(const std::string &json, bool &skipped);

  // The settings as text if they changed since the last call, else empty.
  std::string take_unsaved();

  uint32_t import_macros(const std::string &content);

  // The macro table as a file to edit by hand, keeping what else the old content holds.
  std::string macros_text(const std::string &header, std::string_view old = "") const;
  // Replaces the table with such a file's content, or adds that to it with keep. When it can't,
  // error says why.
  bool load_macros(std::string_view content, bool keep, MacroError &error);

 private:
  struct Close {
    void operator()(vk_handle *handle) const { vk_close(handle); }
  };

  mutable std::mutex mutex_;
  std::unique_ptr<vk_handle, Close> handle_;
};

}  // namespace vkey
