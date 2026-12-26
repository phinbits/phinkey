// The ready-made pairs of icons.
#pragma once

#include "settings_model.h"

#include <span>

namespace vkey {

struct IconPreset {
  const wchar_t *name;
  IconStyle vietnamese;
  IconStyle english;
};

std::span<const IconPreset> icon_presets();
bool uses_preset(const Core &core, const IconPreset &preset);
// Returns what went wrong, or an empty string.
std::string write_preset(Core &core, const IconPreset &preset);

}  // namespace vkey
