#include "icon_presets.h"

#include "strings.h"

namespace vkey {
namespace {

std::string json_of(const IconStyle &style) {
  return "{\"kind\":" + json_quote(style.kind) + ",\"value\":" + json_quote(style.value) +
         ",\"foreground\":" + json_quote(style.foreground) +
         ",\"background\":" + json_quote(style.background) +
         ",\"outline\":" + (style.outline ? "true" : "false") + "}";
}

bool same(const IconStyle &left, const IconStyle &right) { return json_of(left) == json_of(right); }

}  // namespace

std::span<const IconPreset> icon_presets() {
  static const IconPreset kPresets[] = {
      {S_PRESET_BLOCK, {"text", "V", "", kAutomaticColor, false}, {"text", "E", "", "", true}},
      {S_PRESET_LETTER, {"text", "V", "", "", false}, {"text", "E", "", "", false}},
      {S_PRESET_OUTLINE, {"text", "VN", "", "", true}, {"text", "EN", "", "", true}},
      {S_PRESET_COLOR, {"text", "V", "", "#D32F2F", false}, {"text", "E", "", "#1976D2", false}},
  };
  return kPresets;
}

bool uses_preset(const Core &core, const IconPreset &preset) {
  return same(read_icon(core, true), preset.vietnamese) &&
         same(read_icon(core, false), preset.english);
}

std::string write_preset(Core &core, const IconPreset &preset) {
  return core.set(json_path({"icon"}), "{\"vietnamese\":" + json_of(preset.vietnamese) +
                                           ",\"english\":" + json_of(preset.english) + "}");
}

}  // namespace vkey
