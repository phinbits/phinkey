// How app rules are named in the tray menu and in the settings window.
#pragma once

#include "strings.h"

namespace vkey {

// In the order of AppLanguage.
inline constexpr const wchar_t *kLanguageNames[] = {S_LANGUAGE_LAST, S_LANGUAGE_VIETNAMESE,
                                                    S_LANGUAGE_ENGLISH};
// In the order of kOutputs.
inline constexpr const wchar_t *kOutputNames[] = {S_OUTPUT_AUTO, S_OUTPUT_BACKSPACE,
                                                  S_OUTPUT_GUARD, S_OUTPUT_SELECT};

}  // namespace vkey
