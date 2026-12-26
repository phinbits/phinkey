// Reads the JSON the core returns: objects, strings, whole numbers, booleans and null.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vkey {

// Only for characters of one UTF-16 unit.
void append_utf8(std::string &out, uint32_t ch);

struct Json {
  enum class Type { Null, Flag, Number, Text, Object };
  struct Member;

  Type type = Type::Null;
  bool flag = false;
  int64_t number = 0;
  std::string text;
  std::vector<Member> members;

  static std::optional<Json> parse(std::string_view source);

  // The value under key, or null when this is no object or has no such key.
  const Json *find(std::string_view key) const;
};

struct Json::Member {
  std::string key;
  Json value;
};

}  // namespace vkey
