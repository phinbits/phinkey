#include "core.h"

#include <cstdio>

namespace vkey {
namespace {

// Call with the lock held: the text and the output rule belong to the last result.
KeyOutcome outcome_of(const vk_handle *handle, const vk_result &result, std::u16string &text) {
  text.clear();
  KeyOutcome outcome{result.has_edit, result.consumed, result.switched};
  if (result.has_edit) {
    const vk_output_rule rule = vk_output(handle);
    outcome.backspaces = result.backspaces;
    outcome.method = rule.method;
    outcome.delay_ms = rule.delay_ms;
    for (uint32_t i = 0; i < result.text_len; ++i) {
      text.push_back(static_cast<char16_t>(result.text[i]));
    }
  }
  return outcome;
}

}  // namespace

std::string take(char *text) {
  std::string copy = text ? text : "";
  vk_free(text);
  return copy;
}

std::string json_quote(std::string_view text) {
  std::string out = "\"";
  for (const char ch : text) {
    const auto byte = static_cast<unsigned char>(ch);
    if (byte < 0x20) {
      char escape[7];
      std::snprintf(escape, sizeof escape, "\\u%04x", static_cast<unsigned>(byte));
      out += escape;
      continue;
    }
    if (ch == '"' || ch == '\\') out += '\\';
    out += ch;
  }
  return out + '"';
}

std::string json_path(std::initializer_list<std::string_view> keys) {
  std::string out = "[";
  for (const std::string_view key : keys) {
    if (out.size() > 1) out += ',';
    out += json_quote(key);
  }
  return out + ']';
}

Core::Core(const std::string &path, std::string &problem) {
  char *found = nullptr;
  handle_.reset(vk_open(path.c_str(), &found));
  problem = take(found);
}

KeyOutcome Core::key(Typed typed, uint32_t mods, std::u16string &text) {
  std::lock_guard lock(mutex_);
  return outcome_of(handle_.get(), vk_key(handle_.get(), typed.kind, typed.ch, mods), text);
}

KeyOutcome Core::modifiers(uint32_t mods, std::u16string &text) {
  std::lock_guard lock(mutex_);
  return outcome_of(handle_.get(), vk_modifiers(handle_.get(), mods), text);
}

void Core::jump() {
  std::lock_guard lock(mutex_);
  vk_jump(handle_.get());
}

bool Core::app(const std::string &id, bool is_browser) {
  std::lock_guard lock(mutex_);
  return vk_app(handle_.get(), id.c_str(), is_browser);
}

bool Core::vietnamese() const {
  std::lock_guard lock(mutex_);
  return vk_vietnamese(handle_.get());
}

void Core::set_vietnamese(bool vietnamese) {
  std::lock_guard lock(mutex_);
  vk_set_vietnamese(handle_.get(), vietnamese);
}

void Core::toggle() {
  std::lock_guard lock(mutex_);
  vk_set_vietnamese(handle_.get(), !vk_vietnamese(handle_.get()));
}

std::string Core::get(const std::string &path) const {
  std::lock_guard lock(mutex_);
  return take(vk_get(handle_.get(), path.c_str()));
}

std::string Core::set(const std::string &path, const std::string &json) {
  std::lock_guard lock(mutex_);
  return take(vk_set(handle_.get(), path.c_str(), json.c_str()));
}

std::string Core::import_settings(const std::string &json, bool &skipped) {
  std::lock_guard lock(mutex_);
  return take(vk_import_settings(handle_.get(), json.c_str(), &skipped));
}

std::string Core::take_unsaved() {
  std::lock_guard lock(mutex_);
  return take(vk_take_unsaved(handle_.get()));
}

uint32_t Core::import_macros(const std::string &content) {
  std::lock_guard lock(mutex_);
  return vk_import_macros(handle_.get(), content.c_str());
}

std::string Core::macros_text(const std::string &header, std::string_view old) const {
  std::lock_guard lock(mutex_);
  return take(vk_macros_text(handle_.get(), header.c_str(),
                             reinterpret_cast<const uint8_t *>(old.data()), old.size()));
}

bool Core::load_macros(std::string_view content, bool keep, MacroError &error) {
  std::lock_guard lock(mutex_);
  vk_macro_error found{};
  const bool loaded =
      vk_load_macros(handle_.get(), reinterpret_cast<const uint8_t *>(content.data()),
                     content.size(), keep, &found);
  error = {found.problem, found.line, found.first_line, found.name ? take(found.name) : ""};
  return loaded;
}

}  // namespace vkey
