#pragma once
#include <filesystem>
#include <string>
#include <string_view>

#include "core/types.h"

namespace snow {

struct Settings {
    Amount amount = Amount::Normal;
    bool onWindows = true;
    bool firstRunDone = false;
};

Settings parseSettings(std::string_view text);
std::string serializeSettings(const Settings& s);
Settings loadSettings(const std::filesystem::path& path);
bool saveSettings(const std::filesystem::path& path, const Settings& s);

}  // namespace snow
