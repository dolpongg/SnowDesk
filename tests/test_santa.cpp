#include <vector>

#include "core/santa.h"
#include "core/settings.h"
#include "test.h"

using namespace snow;

namespace {

const std::vector<Screen> kTwo{{{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true},
                               {{1920, 200, 3840, 1280}, {1920, 200, 3840, 1240}, false}};
constexpr float kDt = 1.0f / 30.0f;

// Runs until he sets off, and says how long that took.
float untilFlying(Santa& santa, float limit) {
    float t = 0;
    while (!santa.flying() && t < limit) {
        santa.step(kDt, kTwo, true);
        t += kDt;
    }
    return t;
}

}  // namespace

TEST(santa_comes_only_on_the_24th_and_25th_of_december) {
    CHECK(isSantaDay(12, 24));
    CHECK(isSantaDay(12, 25));
    CHECK(!isSantaDay(12, 23));
    CHECK(!isSantaDay(12, 26));
    CHECK(!isSantaDay(11, 24));
    CHECK(!isSantaDay(1, 25));
}

TEST(santa_stays_away_on_other_days) {
    Santa santa;
    for (int i = 0; i < 30 * 600; ++i) santa.step(kDt, kTwo, false);
    CHECK(!santa.flying());
    CHECK(santa.gifts().empty());
}

TEST(santa_crosses_every_monitor_and_drops_presents_on_each) {
    Santa santa;
    CHECK(untilFlying(santa, 10) < 6);
    bool landed[2] = {};
    bool seen[2] = {};
    for (int i = 0; i < 30 * 55; ++i) {
        santa.step(kDt, kTwo, true);
        for (int s = 0; s < 2; ++s) {
            const Rect& b = kTwo[s].bounds;
            if (santa.flying() && santa.pos().x > b.l && santa.pos().x < b.r) seen[s] = true;
            for (const Gift& g : santa.gifts()) {
                if (g.landed >= 0 && g.pos.x >= b.l && g.pos.x < b.r) {
                    landed[s] = true;
                    CHECK(g.pos.y == kTwo[s].work.b - 1.0f);
                }
            }
        }
    }
    CHECK(seen[0] && seen[1]);
    CHECK(landed[0] && landed[1]);
    CHECK(!santa.flying());
    CHECK(santa.gifts().empty());  // nothing is left lying about
}

TEST(santa_sets_off_every_minute_and_comes_back_the_other_way) {
    Santa santa;
    untilFlying(santa, 10);
    CHECK(santa.facing() == 1.0f);
    float flight = 0;
    for (; santa.flying(); flight += kDt) santa.step(kDt, kTwo, true);
    const float every = flight + untilFlying(santa, 600);
    CHECK(every > 59 && every < 61);
    CHECK(santa.facing() == -1.0f);
    CHECK(santa.pos().x > 3840);
}

TEST(santa_finishes_his_round_after_midnight) {
    Santa santa;
    untilFlying(santa, 10);
    for (int i = 0; i < 30 * 600; ++i) santa.step(kDt, kTwo, false);
    CHECK(!santa.flying());
    CHECK(santa.gifts().empty());
}

TEST(santa_can_be_sent_away_at_once) {
    Santa santa;
    untilFlying(santa, 10);
    for (int i = 0; i < 90; ++i) santa.step(kDt, kTwo, true);
    CHECK(!santa.gifts().empty());
    santa.clear();
    CHECK(!santa.flying());
    CHECK(santa.gifts().empty());
}

TEST(santa_setting_is_kept_and_on_by_default) {
    CHECK(Settings{}.santa);
    CHECK(parseSettings("amount=light\n").santa);
    Settings off;
    off.santa = false;
    CHECK(!parseSettings(serializeSettings(off)).santa);
}
