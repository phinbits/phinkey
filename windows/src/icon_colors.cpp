#include "icon_colors.h"

#include "vkey.h"

namespace vkey {
namespace {

bool is_light(uint32_t rgb) {
  const uint32_t red = rgb >> 16, green = (rgb >> 8) & 0xFF, blue = rgb & 0xFF;
  return red * 299 + green * 587 + blue * 114 > 150 * 1000;
}

}  // namespace

bool cuts_out(const IconStyle &style) {
  const bool own_colors = style.kind == "image" && style.foreground.empty();
  return style.background == kAutomaticColor && !own_colors;
}

std::optional<uint32_t> box_color(const IconStyle &style) {
  if (style.background == kAutomaticColor && !cuts_out(style)) return 0xFFFFFF;
  return parse_color(style.background);
}

// Automatic text must be readable on what is behind it: the box if there is one, else the taskbar.
uint32_t ink_color(const IconStyle &style, bool light_taskbar) {
  if (const auto chosen = parse_color(style.foreground)) return *chosen;
  // A key has its own, the same at every size.
  vk_key_sign key{};
  if (vk_key_sign_of(style.background.c_str(), 16, "", &key)) return key.ink;
  const auto box = box_color(style);
  const bool on_light = box ? is_light(*box) : light_taskbar;
  return on_light ? 0x1A1A1A : 0xFFFFFF;
}

}  // namespace vkey
