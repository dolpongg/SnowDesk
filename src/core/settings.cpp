#include "core/settings.h"

#include <fstream>
#include <sstream>

namespace snow {

Settings parseSettings(std::string_view text) {
    Settings s;
    std::istringstream in{std::string(text)};
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        if (key == "amount") {
            if (value == "light") s.amount = Amount::Light;
            if (value == "normal") s.amount = Amount::Normal;
            if (value == "heavy") s.amount = Amount::Heavy;
        } else if (key == "on_windows" && (value == "0" || value == "1")) {
            s.onWindows = value == "1";
        } else if (key == "first_run_done" && (value == "0" || value == "1")) {
            s.firstRunDone = value == "1";
        } else if (key == "season") {
            if (value == "winter") s.season = SeasonMode::Winter;
            if (value == "spring") s.season = SeasonMode::Spring;
            if (value == "summer") s.season = SeasonMode::Summer;
            if (value == "autumn") s.season = SeasonMode::Autumn;
        }
    }
    return s;
}

std::string serializeSettings(const Settings& s) {
    const char* amount = s.amount == Amount::Light ? "light"
                       : s.amount == Amount::Heavy ? "heavy" : "normal";
    std::string out = "amount=";
    out += amount;
    out += "\non_windows=";
    out += s.onWindows ? "1" : "0";
    out += "\nfirst_run_done=";
    out += s.firstRunDone ? "1" : "0";
    const char* season = s.season == SeasonMode::Winter ? "winter"
                       : s.season == SeasonMode::Spring ? "spring"
                       : s.season == SeasonMode::Summer ? "summer"
                       : s.season == SeasonMode::Autumn ? "autumn" : "auto";
    out += "\nseason=";
    out += season;
    out += "\n";
    return out;
}

Settings loadSettings(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    char buffer[4096];
    in.read(buffer, sizeof buffer);
    return parseSettings(std::string_view(buffer, static_cast<size_t>(in.gcount())));
}

bool saveSettings(const std::filesystem::path& path, const Settings& s) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << serializeSettings(s);
    out.flush();
    return static_cast<bool>(out);
}

}  // namespace snow
