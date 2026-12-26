#pragma once

#include <filesystem>
#include <random>
#include <string>

// A settings path of its own. test.sh removes the temporary folder all of them are in.
struct TempSettings {
  std::string path = (std::filesystem::temp_directory_path() /
                      std::to_string(std::random_device{}()) / "settings.json")
                         .string();
};
