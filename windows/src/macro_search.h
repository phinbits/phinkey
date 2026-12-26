// Finding macros in the list, and checking the abbreviation of a new one.
#pragma once

#include "settings_model.h"

namespace vkey {

// Whether the abbreviation or the content holds the query, ignoring case and Vietnamese marks.
bool matches_search(const Macro &macro, std::string_view query);

enum class NameProblem { None, Invalid, Taken };
// original is the abbreviation of the macro being edited, empty for a new one.
NameProblem check_macro_name(const std::string &name, const std::string &original,
                             const std::vector<Macro> &macros);

}  // namespace vkey
