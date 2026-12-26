#include "macro_search.h"

#include <algorithm>

namespace vkey {
namespace {

struct Family {
  char32_t plain;
  std::u32string_view marked;
};
constexpr Family kFamilies[] = {
    {U'a', U"àáảãạăằắẳẵặâầấẩẫậÀÁẢÃẠĂẰẮẲẴẶÂẦẤẨẪẬ"},
    {U'd', U"đĐ"},
    {U'e', U"èéẻẽẹêềếểễệÈÉẺẼẸÊỀẾỂỄỆ"},
    {U'i', U"ìíỉĩịÌÍỈĨỊ"},
    {U'o', U"òóỏõọôồốổỗộơờớởỡợÒÓỎÕỌÔỒỐỔỖỘƠỜỚỞỠỢ"},
    {U'u', U"ùúủũụưừứửữựÙÚỦŨỤƯỪỨỬỮỰ"},
    {U'y', U"ỳýỷỹỵỲÝỶỸỴ"},
};

// The settings hold valid UTF-8 only.
std::u32string code_points(std::string_view text) {
  std::u32string points;
  for (const char byte : text) {
    const auto value = static_cast<unsigned char>(byte);
    if ((value & 0xC0) == 0x80 && !points.empty()) {
      points.back() = (points.back() << 6) | (value & 0x3F);
    } else {
      points += value < 0x80 ? value : value & (value < 0xE0 ? 0x1F : value < 0xF0 ? 0x0F : 0x07);
    }
  }
  return points;
}

bool is_space(char32_t point) {
  return point == U' ' || (point >= U'\t' && point <= U'\r') || point == 0x85 || point == 0xA0 ||
         point == 0x1680 || (point >= 0x2000 && point <= 0x200A) || point == 0x2028 ||
         point == 0x2029 || point == 0x202F || point == 0x205F || point == 0x3000;
}

char32_t plain(char32_t point) {
  if (is_space(point)) return U' ';
  if (point >= U'A' && point <= U'Z') return point - U'A' + U'a';
  if (point < 0x80) return point;
  for (const Family &family : kFamilies) {
    if (family.marked.find(point) != std::u32string_view::npos) return family.plain;
  }
  return point;
}

std::u32string folded(std::string_view text) {
  std::u32string result;
  for (const char32_t point : code_points(text)) {
    // Text from some programs holds the marks apart from their letters.
    if (point < 0x300 || point > 0x36F) result += plain(point);
  }
  return result;
}

}  // namespace

bool matches_search(const Macro &macro, std::string_view query) {
  if (query.empty()) return true;
  const std::u32string wanted = folded(query);
  return folded(macro.key).find(wanted) != std::u32string::npos ||
         folded(macro.text).find(wanted) != std::u32string::npos;
}

NameProblem check_macro_name(const std::string &name, const std::string &original,
                             const std::vector<Macro> &macros) {
  if (name.empty() || std::ranges::any_of(code_points(name), is_space)) return NameProblem::Invalid;
  const bool taken = name != original && std::ranges::any_of(macros, [&](const Macro &macro) {
                       return macro.key == name;
                     });
  return taken ? NameProblem::Taken : NameProblem::None;
}

}  // namespace vkey
