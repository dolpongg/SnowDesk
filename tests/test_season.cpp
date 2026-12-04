#include "core/season.h"
#include "core/settings.h"
#include "test.h"

using namespace snow;

TEST(season_of_month_covers_all_twelve) {
    for (int m : {11, 12, 1, 2}) CHECK(seasonOfMonth(m) == Season::Winter);
    for (int m : {3, 4, 5}) CHECK(seasonOfMonth(m) == Season::Spring);
    for (int m : {6, 7, 8}) CHECK(seasonOfMonth(m) == Season::Summer);
    for (int m : {9, 10}) CHECK(seasonOfMonth(m) == Season::Autumn);
}

TEST(season_of_month_out_of_range_is_winter) {
    CHECK(seasonOfMonth(0) == Season::Winter);
    CHECK(seasonOfMonth(13) == Season::Winter);
    CHECK(seasonOfMonth(-5) == Season::Winter);
}

TEST(resolve_season_auto_follows_month_and_manual_overrides) {
    CHECK(resolveSeason(SeasonMode::Auto, 4) == Season::Spring);
    CHECK(resolveSeason(SeasonMode::Auto, 7) == Season::Summer);
    CHECK(resolveSeason(SeasonMode::Winter, 7) == Season::Winter);
    CHECK(resolveSeason(SeasonMode::Spring, 12) == Season::Spring);
    CHECK(resolveSeason(SeasonMode::Summer, 12) == Season::Summer);
    CHECK(resolveSeason(SeasonMode::Autumn, 1) == Season::Autumn);
}

TEST(settings_season_round_trips) {
    for (SeasonMode m : {SeasonMode::Auto, SeasonMode::Winter, SeasonMode::Spring, SeasonMode::Summer,
                         SeasonMode::Autumn}) {
        Settings in;
        in.season = m;
        CHECK(parseSettings(serializeSettings(in)).season == m);
    }
}

TEST(settings_without_season_line_is_auto) {
    CHECK(parseSettings("amount=heavy\non_windows=1\nfirst_run_done=1\n").season == SeasonMode::Auto);
}

TEST(settings_unknown_season_is_auto) {
    CHECK(parseSettings("season=monsoon\n").season == SeasonMode::Auto);
}
