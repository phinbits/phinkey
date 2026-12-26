#pragma once

#include "win.h"

#include <vector>

namespace vkey {

struct ProcessInfo {
  std::wstring name;     // lowercase executable name, empty when it can't be read
  bool above_us = false; // Windows drops the keys we send to it
};

ProcessInfo describe_process(DWORD id);

// Lowercase executable names of everything running.
std::vector<std::wstring> running_programs();

std::wstring own_path();
bool is_elevated();

}  // namespace vkey
