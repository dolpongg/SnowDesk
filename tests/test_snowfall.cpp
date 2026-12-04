#include <cmath>
#include <initializer_list>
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

// ---- seasons ----

namespace {
bool onlyKinds(const Snowfall& s, std::initializer_list<Kind> allowed) {
    for (const Flake& f : s.flakes()) {
        bool ok = false;
        for (Kind k : allowed) ok = ok || f.kind == k;
        if (!ok) return false;
    }
    return true;
}
Snowfall inSeason(Season season, Amount a = Amount::Normal) {
    Snowfall s;
    s.setSeason(season);
    s.setAmount(a);
    s.step(0.016f, kScreen);
    return s;
}
size_t mostCommon(const Snowfall& s, Kind* which = nullptr) {
    size_t counts[8] = {};
    for (const Flake& f : s.flakes()) ++counts[static_cast<int>(f.kind)];
    size_t best = 0;
    for (int i = 0; i < 8; ++i) {
        if (counts[i] > counts[best]) best = static_cast<size_t>(i);
    }
    if (which) *which = static_cast<Kind>(best);
    return counts[best];
}
}  // namespace

TEST(winter_only_makes_snow) {
    Snowfall s = inSeason(Season::Winter);
    CHECK(!s.flakes().empty());
    CHECK(onlyKinds(s, {Kind::Snow}));
}

TEST(spring_only_makes_the_four_petals) {
    Snowfall s = inSeason(Season::Spring);
    CHECK(!s.flakes().empty());
    CHECK(onlyKinds(s, {Kind::Plum, Kind::Cherry, Kind::Cornelian, Kind::Spicebush}));
    for (int i = 0; i < 300; ++i) s.step(0.1f, kScreen);
    CHECK(onlyKinds(s, {Kind::Plum, Kind::Cherry, Kind::Cornelian, Kind::Spicebush}));
}

TEST(spring_featured_kind_is_the_majority) {
    Snowfall s = inSeason(Season::Spring);
    CHECK(mostCommon(s) * 2 >= s.flakes().size());
}

TEST(spring_featured_kind_changes_over_time) {
    Snowfall s = inSeason(Season::Spring);
    bool seen[8] = {};
    for (int round = 0; round < 12; ++round) {
        Kind k;
        mostCommon(s, &k);
        seen[static_cast<int>(k)] = true;
        for (int i = 0; i < 500; ++i) s.step(0.1f, kScreen);
    }
    int distinct = 0;
    for (bool b : seen) distinct += b ? 1 : 0;
    CHECK(distinct >= 2);
}

TEST(autumn_only_makes_ginkgo_leaves) {
    Snowfall s = inSeason(Season::Autumn);
    CHECK(!s.flakes().empty());
    CHECK(onlyKinds(s, {Kind::Ginkgo}));
}

TEST(summer_is_empty_during_calm) {
    Snowfall s;
    s.setSeason(Season::Summer);
    s.reseed(12345);  // choosing summer starts a shower; reseeding restarts the timetable calm
    s.step(0.016f, kScreen);
    CHECK(s.flakes().empty());
    for (int i = 0; i < 100; ++i) s.step(0.1f, kScreen);  // the first calm lasts at least 15 s
    CHECK(s.flakes().empty());
}

TEST(summer_rain_comes_in_showers_and_stops) {
    Snowfall s;
    s.setSeason(Season::Summer);
    s.reseed(12345);
    s.step(0.016f, kScreen);
    const size_t most = static_cast<size_t>(std::lround(1920.0f * 1080 / 1e6f * 200.0f * 0.75f)) + 2;
    bool rained = false, clearedAfterRain = false;
    for (int i = 0; i < 12000; ++i) {  // twenty minutes
        s.step(0.1f, kScreen);
        CHECK(s.flakes().size() <= most);
        if (!s.flakes().empty()) {
            rained = true;
            CHECK(onlyKinds(s, {Kind::Rain}));
        } else if (rained) {
            clearedAfterRain = true;
        }
    }
    CHECK(rained);
    CHECK(clearedAfterRain);
}

TEST(summer_first_shower_time_depends_on_the_seed) {
    auto firstRain = [](unsigned seed) {
        Snowfall s;
        s.setSeason(Season::Summer);
        s.reseed(seed);
        for (int i = 0; i < 6000; ++i) {
            s.step(0.1f, kScreen);
            if (!s.flakes().empty()) return i;
        }
        return -1;
    };
    CHECK(firstRain(1) == firstRain(1));
    CHECK(firstRain(1) >= 0);
    CHECK(firstRain(1) != firstRain(2) || firstRain(1) != firstRain(3));
}

TEST(season_change_keeps_existing_flakes_until_they_leave) {
    Snowfall s = inSeason(Season::Winter);
    const size_t before = s.flakes().size();
    s.setSeason(Season::Autumn);
    s.step(0.016f, kScreen);
    CHECK(s.flakes().size() >= before - 5);  // nothing is cut off at once
    CHECK(s.flakes()[0].kind == Kind::Snow);
    for (int i = 0; i < 1000; ++i) s.step(0.1f, kScreen);
    CHECK(onlyKinds(s, {Kind::Ginkgo}));
    const float expected = 0.15f * 200.0f * 1920 * 1080 / 1e6f;
    CHECK_NEAR(static_cast<float>(s.flakes().size()), expected, expected * 0.1f);
}

TEST(choosing_summer_starts_with_a_shower) {
    Snowfall s = inSeason(Season::Winter);
    s.setSeason(Season::Summer);
    bool anyRain = false;
    for (int i = 0; i < 100 && !anyRain; ++i) {  // within ten seconds
        s.step(0.1f, kScreen);
        for (const Flake& f : s.flakes()) anyRain = anyRain || f.kind == Kind::Rain;
    }
    CHECK(anyRain);
}

TEST(petals_and_leaves_are_sparse) {
    const size_t snow = inSeason(Season::Winter).flakes().size();
    CHECK(inSeason(Season::Spring).flakes().size() * 3 <= snow);
    CHECK(inSeason(Season::Autumn).flakes().size() * 5 <= snow);
}

TEST(amount_scales_petals_and_leaves) {
    for (Season season : {Season::Spring, Season::Autumn}) {
        const size_t light = inSeason(season, Amount::Light).flakes().size();
        const size_t normal = inSeason(season, Amount::Normal).flakes().size();
        const size_t heavy = inSeason(season, Amount::Heavy).flakes().size();
        CHECK(light < normal);
        CHECK(normal < heavy);
    }
}

TEST(paused_drains_every_kind_and_never_refills) {
    for (Season season : {Season::Spring, Season::Autumn}) {
        Snowfall s = inSeason(season);
        const size_t count = s.flakes().size();
        s.setPaused(true);
        for (int i = 0; i < 1200; ++i) s.step(0.1f, kScreen);
        CHECK(s.flakes().empty());
        s.setPaused(false);
        s.step(0.016f, kScreen);
        CHECK(s.flakes().size() == count);
    }
}

TEST(no_screens_clears_every_kind) {
    Snowfall s = inSeason(Season::Spring);
    CHECK(!s.flakes().empty());
    s.step(0.016f, {});
    CHECK(s.flakes().empty());
}

TEST(flakes_never_have_non_finite_values) {
    for (Season season : {Season::Winter, Season::Spring, Season::Summer, Season::Autumn}) {
        Snowfall s;
        s.setSeason(season);
        s.reseed(7);
        for (int i = 0; i < 3000; ++i) {
            s.step(0.1f, kScreen);
            for (const Flake& f : s.flakes()) {
                CHECK(std::isfinite(f.pos.x) && std::isfinite(f.pos.y) && std::isfinite(f.spin));
            }
        }
    }
}

TEST(showers_keep_real_time_when_frames_are_slow) {
    for (unsigned seed = 1; seed <= 6; ++seed) {
        Snowfall s;
        s.setSeason(Season::Summer);
        s.reseed(seed);
        bool rained = false;
        for (int i = 0; i < 700 && !rained; ++i) {  // 140 s of slow 5 fps frames; the first calm is at most 120 s
            s.step(0.2f, kScreen);
            rained = !s.flakes().empty();
        }
        CHECK(rained);
    }
}
