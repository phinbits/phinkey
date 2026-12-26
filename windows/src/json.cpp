#include "json.h"

#include <charconv>

namespace vkey {

void append_utf8(std::string &out, uint32_t ch) {
  if (ch < 0x80) {
    out += static_cast<char>(ch);
  } else if (ch < 0x800) {
    out += static_cast<char>(0xC0 | (ch >> 6));
    out += static_cast<char>(0x80 | (ch & 0x3F));
  } else {
    out += static_cast<char>(0xE0 | (ch >> 12));
    out += static_cast<char>(0x80 | ((ch >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (ch & 0x3F));
  }
}

namespace {

class Parser {
 public:
  explicit Parser(std::string_view source) : rest_(source) {}

  bool whole(Json &out) {
    if (!value(out, 0)) return false;
    skip_space();
    return rest_.empty();
  }

 private:
  static constexpr int kMaxDepth = 16;

  void skip_space() {
    const size_t at = rest_.find_first_not_of(" \t\r\n");
    rest_.remove_prefix(at == std::string_view::npos ? rest_.size() : at);
  }

  bool take(std::string_view word) {
    skip_space();
    if (!rest_.starts_with(word)) return false;
    rest_.remove_prefix(word.size());
    return true;
  }

  bool value(Json &out, int depth) {
    if (take("null")) return true;
    out.flag = take("true");
    if (out.flag || take("false")) {
      out.type = Json::Type::Flag;
      return true;
    }
    if (take("{")) return depth < kMaxDepth && object(out, depth);
    if (take("\"")) {
      out.type = Json::Type::Text;
      return string(out.text);
    }
    return number(out);
  }

  bool object(Json &out, int depth) {
    out.type = Json::Type::Object;
    if (take("}")) return true;
    do {
      Json::Member member;
      if (!take("\"") || !string(member.key) || !take(":")) return false;
      if (!value(member.value, depth + 1)) return false;
      out.members.push_back(std::move(member));
    } while (take(","));
    return take("}");
  }

  bool number(Json &out) {
    out.type = Json::Type::Number;
    const char *end = rest_.data() + rest_.size();
    const auto [stop, error] = std::from_chars(rest_.data(), end, out.number);
    if (error != std::errc{}) return false;
    rest_.remove_prefix(static_cast<size_t>(stop - rest_.data()));
    return true;
  }

  bool string(std::string &out) {
    while (!rest_.empty()) {
      const char ch = rest_.front();
      rest_.remove_prefix(1);
      if (ch == '"') return true;
      if (ch != '\\') {
        out += ch;
      } else if (!escape(out)) {
        return false;
      }
    }
    return false;
  }

  bool escape(std::string &out) {
    if (rest_.empty()) return false;
    const char ch = rest_.front();
    rest_.remove_prefix(1);
    constexpr std::string_view kNames = "\"\\/bfnrt", kValues = "\"\\/\b\f\n\r\t";
    if (const size_t at = kNames.find(ch); at != std::string_view::npos) {
      out += kValues[at];
      return true;
    }
    return ch == 'u' && unicode(out);
  }

  // The core writes only control characters this way, so surrogates are refused.
  bool unicode(std::string &out) {
    uint32_t ch = 0;
    if (rest_.size() < 4) return false;
    const auto [stop, error] = std::from_chars(rest_.data(), rest_.data() + 4, ch, 16);
    if (error != std::errc{} || stop != rest_.data() + 4) return false;
    rest_.remove_prefix(4);
    if (ch >= 0xD800 && ch < 0xE000) return false;
    append_utf8(out, ch);
    return true;
  }

  std::string_view rest_;
};

}  // namespace

std::optional<Json> Json::parse(std::string_view source) {
  Json out;
  if (!Parser(source).whole(out)) return std::nullopt;
  return out;
}

const Json *Json::find(std::string_view key) const {
  for (const Member &member : members) {
    if (member.key == key) return &member.value;
  }
  return nullptr;
}

}  // namespace vkey
