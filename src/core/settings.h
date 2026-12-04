#pragma once
#include <filesystem>
#include <string>
#include <string_view>

#include "core/season.h"
#include "core/types.h"

namespace snow {

struct Settings {
    Amount amount = Amount::Normal;
    bool onWindows = true;
    bool firstRunDone = false;
    SeasonMode season = SeasonMode::Auto;
};

Settings parseSettings(std::string_view text);
std::string serializeSettings(const Settings& s);
Settings loadSettings(const std::filesystem::path& path);
bool saveSettings(const std::filesystem::path& path, const Settings& s);

}  // namespace snow
