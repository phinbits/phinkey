#pragma once

#include "icon_presets.h"
#include "win.h"

namespace vkey {

// Draws an owner-drawn button: both icons of the pair above its name, framed when it is in use.
void draw_preset(const DRAWITEMSTRUCT &item, const IconPreset &preset, bool in_use);

}  // namespace vkey
