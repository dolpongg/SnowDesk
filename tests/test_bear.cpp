#include <vector>

#include "core/bear.h"
#include "core/plow.h"
#include "core/windows_model.h"
#include "test.h"

using namespace snow;

namespace {
const uint64_t kId = kFloorBit | 1;
const Surface kFloor{kId, 0, 600, 1000, 40, {{0, 600}}};
const Surface kOther{kFloorBit | 2, 0, 600, 2000, 40, {{0, 600}}};

PileField piled(const std::vector<Surface>& floors, int rounds) {
    PileField f;
    std::vector<Clump> fallen;
    f.sync(floors, 0.1f, fallen);
    for (int r = 0; r < rounds; ++r) {
        for (const Surface& s : floors) {
            for (float x = 2; x < 600; x += 4) f.deposit({x, s.y - 100}, {x, s.y + 1}, 5.0f);
        }
    }
    return f;
}
}  // namespace

TEST(bear_walks_at_90_px_per_second) {
    PileField f = piled({kFloor}, 1);
    Bear b;
    b.start(kFloor);
    CHECK(b.active());
    CHECK(b.floor() == kId);
    const float start = b.pos().x;
    for (int i = 0; i < 10; ++i) b.step(0.1f, f);
    CHECK_NEAR(b.pos().x - start, 90.0f, 0.5f);
    CHECK_NEAR(b.pos().y, 1000.0f, 0.01f);
}

TEST(bear_clears_behind_it_and_not_ahead) {
    PileField f = piled({kFloor}, 10);
    Bear b;
    b.start(kFloor);
    for (int i = 0; i < 40; ++i) b.step(0.1f, f);  // 360 px from x = -40
    CHECK(f.depthAt(kId, 100) == 0);
    CHECK(f.depthAt(kId, 550) > 0);
}

TEST(bear_finishes_past_right_edge) {
    PileField f = piled({kFloor}, 10);
    Bear b;
    b.start(kFloor);
    for (int i = 0; i < 100; ++i) b.step(0.1f, f);
    CHECK(!b.active());
    CHECK(f.depthAt(kId, 598) == 0);
}

TEST(bear_stops_if_floor_removed) {
    PileField f = piled({kFloor}, 1);
    Bear b;
    b.start(kFloor);
    std::vector<Clump> fallen;
    f.sync({}, 0.1f, fallen);
    b.step(0.1f, f);
    CHECK(!b.active());
}

TEST(bear_stride_grows_with_distance) {
    PileField f = piled({kFloor}, 1);
    Bear b;
    b.start(kFloor);
    const float first = b.stride();
    b.step(0.1f, f);
    const float second = b.stride();
    b.step(0.1f, f);
    CHECK(second > first);
    CHECK(b.stride() > second);
}

TEST(floor_is_full_only_when_deep_enough) {
    CHECK(floorIsFull(piled({kFloor}, 10), kFloor));
    CHECK(!floorIsFull(piled({kFloor}, 1), kFloor));
    CHECK(!floorIsFull(piled({kFloor}, 0), kFloor));
    PileField none;
    CHECK(!floorIsFull(none, kFloor));
}

TEST(floors_for_bears_skips_floors_with_plow_or_bear_and_non_floors) {
    const Surface ledge{5, 0, 600, 500, 40, {{0, 600}}};  // a window top, not a floor
    PileField f = piled({kFloor, kOther, ledge}, 10);
    std::vector<Plow> plows;
    std::vector<Bear> bears;
    CHECK(floorsForBears(f, plows, bears).size() == 2);

    plows.emplace_back();
    plows.back().start(kFloor);
    bears.emplace_back();
    bears.back().start(kOther);
    CHECK(floorsForBears(f, plows, bears).empty());
    CHECK(plowOn(plows, kId));
    CHECK(!plowOn(plows, kOther.id));
    CHECK(bearOn(bears, kOther.id));
    CHECK(!bearOn(bears, kId));
}

TEST(floors_for_bears_ignores_a_floor_just_cleared) {
    PileField f = piled({kFloor}, 10);
    CHECK(floorsForBears(f, {}, {}).size() == 1);
    f.clearRange(kId, 0, 600);
    CHECK(floorsForBears(f, {}, {}).empty());
}

TEST(split_plow_requests_waits_for_bear) {
    std::vector<Bear> bears;
    bears.emplace_back();
    bears.back().start(kOther);
    const PlowSplit split = splitPlowRequests({kFloor, kOther}, bears);
    CHECK(split.now.size() == 1);
    CHECK(split.now[0].id == kId);
    CHECK(split.later.size() == 1);
    CHECK(split.later[0].id == kOther.id);
}

TEST(bear_sweeps_where_the_broom_reaches_ahead_of_its_feet) {
    PileField f = piled({kFloor}, 10);
    Bear b;
    b.start(kFloor);
    for (int i = 0; i < 40; ++i) b.step(0.1f, f);  // feet at x = 320
    CHECK(f.depthAt(kId, b.pos().x + 40) == 0);    // under the broom head
    CHECK(f.depthAt(kId, b.pos().x + 80) > 0);     // still untouched further on
}

TEST(a_faster_sweeper_covers_more_ground) {
    PileField f = piled({kFloor}, 1);
    Bear b;
    b.start(kFloor, 140.0f);
    const float start = b.pos().x;
    for (int i = 0; i < 10; ++i) b.step(0.1f, f);
    CHECK_NEAR(b.pos().x - start, 140.0f, 0.5f);
}

TEST(a_lower_fraction_sends_a_sweeper_for_unevenly_piled_leaves) {
    PileField f = piled({kFloor}, 1);  // about 5 px everywhere: far from 60 % of 40
    CHECK(!floorIsFull(f, kFloor));
    CHECK(floorIsFull(f, kFloor, 0.1f));
    CHECK(floorsForBears(f, {}, {}).empty());
    CHECK(floorsForBears(f, {}, {}, 0.1f).size() == 1);
}
