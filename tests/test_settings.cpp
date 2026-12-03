#include <filesystem>
#include <string>

#include "core/settings.h"
#include "test.h"

using namespace snow;

TEST(settings_roundtrip) {
    const Settings in{Amount::Heavy, false, true};
    const Settings out = parseSettings(serializeSettings(in));
    CHECK(out.amount == Amount::Heavy);
    CHECK(out.onWindows == false);
    CHECK(out.firstRunDone == true);
}

TEST(settings_file_roundtrip) {
    const auto path = std::filesystem::temp_directory_path() / "snowdesk_test.ini";
    CHECK(saveSettings(path, Settings{Amount::Light, false, true}));
    const Settings out = loadSettings(path);
    CHECK(out.amount == Amount::Light);
    CHECK(out.onWindows == false);
    std::filesystem::remove(path);
}

TEST(settings_garbage_gives_defaults) {
    const std::string junk("\xff\x00" "amount=lots\n=", 15);
    const Settings out = parseSettings(junk);
    CHECK(out.amount == Amount::Normal);
    CHECK(out.onWindows == true);
    CHECK(out.firstRunDone == false);
}

TEST(settings_save_unwritable_returns_false) {
    const auto path = std::filesystem::temp_directory_path() / "snowdesk_no_such_dir" / "x" / "snow.ini";
    CHECK(!saveSettings(path, Settings{}));
}
