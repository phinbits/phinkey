// Which colours an icon is drawn in. GDI+ does the drawing: see icon_renderer.cpp.
#pragma once

#include "settings_model.h"

#include <cstdint>
#include <optional>

namespace vkey {

// Whether the icon is a hole in an automatic badge, which is one colour, so that the taskbar shows
// through it. A picture in its own colours can't be one.
bool cuts_out(const IconStyle &style);

// The box behind the icon, white for a picture that can't be cut out of an automatic one.
std::optional<uint32_t> box_color(const IconStyle &style);

// The colour of the letter, symbol, outline or one-colour picture, as 0xRRGGBB.
uint32_t ink_color(const IconStyle &style, bool light_taskbar);

}  // namespace vkey
