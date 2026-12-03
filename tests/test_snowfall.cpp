#include <vector>

#include "core/snowfall.h"
#include "test.h"

using namespace snow;

namespace {
const std::vector<Screen> kScreen{{{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true}};

size_t countFor(Amount a) {
    Snowfall s;
    s.setAmount(a);
    s.step(0.016f, kScreen);
    return s.flakes().size();
}
}  // namespace

TEST(snowfall_amount_scales) {
    const size_t light = countFor(Amount::Light);
    const size_t normal = countFor(Amount::Normal);
    const size_t heavy = countFor(Amount::Heavy);
    CHECK(light < normal);
    CHECK(normal < heavy);
    const float expected = 200.0f * 1920 * 1080 / 1e6f;
    CHECK_NEAR(static_cast<float>(normal), expected, expected * 0.05f);
    CHECK(countFor(Amount::Light) == light);
}

TEST(snowfall_paused_lets_flakes_finish_falling) {
    Snowfall s;
    s.step(0.016f, kScreen);
    const size_t count = s.flakes().size();
    const float before = s.flakes()[0].pos.y;
    s.setPaused(true);
    s.step(0.05f, kScreen);
    CHECK(s.flakes()[0].pos.y > before);
    for (int i = 0; i < 600; ++i) s.step(0.1f, kScreen);  // slowest flake needs 36 s
    CHECK(count > 0);
    CHECK(s.flakes().empty());
    s.setPaused(false);
    s.step(0.016f, kScreen);
    CHECK(s.flakes().size() == count);
}

TEST(snowfall_paused_does_not_replace_a_landed_flake) {
    Snowfall s;
    s.step(0.016f, kScreen);
    const size_t count = s.flakes().size();
    s.setPaused(true);
    s.respawn(0);
    s.step(0.016f, kScreen);
    CHECK(s.flakes().size() < count);
}

TEST(snowfall_clamps_long_dt) {
    Snowfall s;
    s.step(0.016f, kScreen);
    s.step(3600.0f, kScreen);
    CHECK(!s.flakes().empty());
    for (const auto& f : s.flakes()) CHECK(f.pos.y - f.prev.y <= f.speed * 0.1f + 0.01f);
}

TEST(snowfall_flakes_stay_on_screens_after_screen_change) {
    Snowfall s;
    s.step(0.016f, kScreen);
    const std::vector<Screen> moved{{{-1280, 0, 0, 720}, {-1280, 0, 0, 680}, true}};
    s.step(0.016f, moved);
    for (const auto& f : s.flakes()) {
        CHECK(f.pos.x >= -1280 && f.pos.x <= 0);
        CHECK(f.pos.y <= 720);
    }
}

TEST(snowfall_respawn_moves_flake_to_top) {
    Snowfall s;
    s.step(0.016f, kScreen);
    s.flakes()[0].pos = {100, 900};
    s.respawn(0);
    CHECK(s.flakes()[0].pos.y <= 0);
}
