#include <algorithm>
#include <cmath>
#include <vector>

#include "core/new_year.h"
#include "core/plow.h"
#include "core/settings.h"
#include "core/windows_model.h"
#include "test.h"

using namespace snow;

namespace {

const std::vector<Screen> kTwo{{{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true},
                               {{1920, 200, 3840, 1280}, {1920, 200, 3840, 1240}, false}};
constexpr float kDt = 1.0f / 30.0f;

}  // namespace

TEST(new_year_lasts_from_the_first_to_the_eighth_of_january) {
    CHECK(isNewYearDay(1, 1));
    CHECK(isNewYearDay(1, 8));
    CHECK(!isNewYearDay(1, 9));
    CHECK(!isNewYearDay(12, 31));
    CHECK(!isNewYearDay(2, 1));
}

TEST(cranes_glide_slowly_over_every_monitor_and_come_back) {
    Cranes cranes;
    bool seen[2] = {};
    bool left = false;
    float fastest = 0;
    float before = -1e9f;
    for (int i = 0; i < 30 * 300; ++i) {
        cranes.step(kDt, kTwo, true);
        const auto all = cranes.all();
        if (all.empty()) {
            before = -1e9f;
            continue;
        }
        const Vec2 at = all.front().pos;
        for (int s = 0; s < 2; ++s) seen[s] = seen[s] || (at.x > kTwo[s].bounds.l && at.x < kTwo[s].bounds.r);
        if (before > -1e8f) fastest = std::max(fastest, std::abs(at.x - before) / kDt);
        before = at.x;
        left = left || cranes.facing() < 0;
        for (const Crane& c : all) CHECK(c.wing >= -1.0f && c.wing <= 1.0f);
    }
    CHECK(seen[0] && seen[1]);
    CHECK(left);
    CHECK(fastest < 80);
}

TEST(cranes_and_money_stay_away_on_other_days) {
    Cranes cranes;
    MoneyFall money;
    for (int i = 0; i < 30 * 120; ++i) {
        cranes.step(kDt, kTwo, false);
        money.step(kDt, kTwo, false);
    }
    CHECK(cranes.all().empty());
    CHECK(money.all().empty());
}

TEST(money_falls_sparsely_on_every_monitor_and_never_below_the_floor) {
    MoneyFall money;
    bool seen[2] = {};
    bool coin = false, note = false;
    for (int i = 0; i < 30 * 120; ++i) {
        money.step(kDt, kTwo, true);
        CHECK(money.all().size() <= 20);
        for (const Money& m : money.all()) {
            (m.coin ? coin : note) = true;
            for (int s = 0; s < 2; ++s) {
                const Rect& b = kTwo[s].bounds;
                if (m.pos.x < b.l || m.pos.x >= b.r) continue;
                CHECK(m.pos.y <= kTwo[s].work.b + 5);
                if (m.pos.y > b.t) seen[s] = true;
            }
        }
    }
    CHECK(seen[0] && seen[1]);
    CHECK(coin && note);
    // Once it is over the last ones land and nothing follows.
    for (int i = 0; i < 30 * 60; ++i) money.step(kDt, kTwo, false);
    CHECK(money.all().empty());
}

TEST(children_sweep_the_floor_clean_more_slowly_than_the_truck) {
    const Surface floor{kFloorBit, 0, 600, 1000, 40, {{0, 600}}};
    float took[2] = {};
    for (bool kids : {false, true}) {
        PileField piles;
        std::vector<Clump> fallen;
        piles.sync({floor}, 0.1f, fallen);
        for (float x = 2; x < 600; x += 4) piles.deposit({x, 900}, {x, 1001}, 5.0f);
        std::vector<Plow> plows;
        sendPlows(plows, piles.surfaces(), kids);
        CHECK(plows.size() == 1 && plows[0].kids() == kids);
        while (plows[0].active() && took[kids] < 60) {
            plows[0].step(kDt, piles);
            took[kids] += kDt;
        }
        for (float d : piles.columns(floor.id)) CHECK(d == 0);
    }
    CHECK(took[1] > took[0] * 2);
}

TEST(new_year_setting_is_kept_and_on_by_default) {
    CHECK(Settings{}.newYear);
    CHECK(parseSettings("santa=0\n").newYear);
    Settings off;
    off.newYear = false;
    CHECK(!parseSettings(serializeSettings(off)).newYear);
    CHECK(parseSettings(serializeSettings(off)).santa);
}
