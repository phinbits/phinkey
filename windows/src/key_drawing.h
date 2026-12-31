// An icon that is a keyboard key: the core describes it, and it is drawn here.
#pragma once

#include "gdi_plus.h"
#include "settings_model.h"
#include "vkey.h"

#include <optional>

namespace vkey {

// The key for an icon this many pixels high, or nothing when it is none.
std::optional<vk_key_sign> key_of(const IconStyle &style, int size);

// The key without what is on it.
void draw_key(Gdiplus::Graphics &graphics, const vk_key_sign &key, int size);

}  // namespace vkey
