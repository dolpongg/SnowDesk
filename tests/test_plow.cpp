#include <vector>

#include "core/plow.h"
#include "core/windows_model.h"
#include "test.h"

using namespace snow;

namespace {
const Surface kFloor{7, 0, 600, 1000, 40, {{0, 600}}};

PileField filled() {
    PileField f;
    std::vector<Clump> fallen;
    f.sync({kFloor}, 0.1f, fallen);
    for (float x = 2; x < 600; x += 4) f.deposit({x, 900}, {x, 1001}, 5.0f);
    return f;
}
}  // namespace

TEST(plow_clears_behind_it) {
    PileField f = filled();
    Plow p;
    p.start(kFloor);
    CHECK(p.active());
    for (int i = 0; i < 10; ++i) p.step(0.1f, f);  // 300 px travelled from x = -60
    CHECK_NEAR(p.pos().x, 240.0f, 0.5f);
    CHECK(f.depthAt(7, 100) == 0);
    CHECK(f.depthAt(7, 500) > 0);
}

TEST(plow_finishes_past_right_edge) {
    PileField f = filled();
    Plow p;
    p.start(kFloor);
    for (int i = 0; i < 100; ++i) p.step(0.1f, f);
    CHECK(!p.active());
    CHECK(f.depthAt(7, 598) == 0);
}

TEST(plow_stops_if_floor_removed) {
    PileField f = filled();
    Plow p;
    p.start(kFloor);
    std::vector<Clump> fallen;
    f.sync({}, 0.1f, fallen);
    p.step(0.1f, f);
    CHECK(!p.active());
}

TEST(plows_start_on_every_floor_only) {
    const Surface window{5, 0, 300, 400, 18, {{0, 300}}};
    const Surface main{kFloorBit | 0, 0, 600, 1040, 40, {{0, 600}}};
    const Surface sub{kFloorBit | 1, -1280, 0, 720, 40, {{-1280, 0}}};
    const auto plows = startPlows({window, main, sub});
    CHECK(plows.size() == 2);
    if (plows.size() != 2) return;
    CHECK(plows[0].pos().y == 1040);
    CHECK(plows[1].pos().y == 720);
    CHECK(plows[1].pos().x < -1280);
}

TEST(running_plow_is_not_doubled_but_other_floors_still_start) {
    const Surface main{kFloorBit | 0, 0, 600, 1040, 40, {{0, 600}}};
    const Surface sub{kFloorBit | 1, -1280, 0, 720, 40, {{-1280, 0}}};
    std::vector<Plow> running;
    sendPlows(running, {main});
    sendPlows(running, {main});
    CHECK(running.size() == 1);
    sendPlows(running, {main, sub});
    CHECK(running.size() == 2);
}

TEST(button_sits_bottom_left) {
    const auto r = plowButtonRect({{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true}, {});
    CHECK(r.has_value());
    if (!r) return;
    CHECK(r->l == 12 && r->t == 948 && r->r == 80 && r->b == 992);  // just the truck
}

TEST(button_slides_right_past_icons) {
    const Rect icon{0, 940, 100, 1000};
    const auto r = plowButtonRect({{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true}, {icon});
    CHECK(r.has_value());
    if (!r) return;
    CHECK(r->l == 108 && r->r == 176);
}

TEST(button_hidden_when_no_room) {
    const auto r = plowButtonRect({{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true}, {{0, 940, 1920, 1000}});
    CHECK(!r.has_value());
}

TEST(button_on_negative_monitor) {
    const auto r = plowButtonRect({{-1280, 0, 0, 720}, {-1280, 0, 0, 720}, false}, {});
    CHECK(r.has_value());
    if (!r) return;
    CHECK(r->l == -1268 && r->b == 672);
}

TEST(plow_touches_only_things_on_its_own_floor_near_the_truck) {
    const Surface sub{7, 600, 1200, 1000, 40, {{600, 1200}}};
    PileField f;
    std::vector<Clump> fallen;
    f.sync({sub}, 0.1f, fallen);
    Plow p;
    p.start(sub);  // starts just left of its floor, over the neighbouring monitor
    CHECK(!p.touches({560, 988}, 12));  // on the neighbour's floor
    for (int i = 0; i < 3; ++i) p.step(0.1f, f);  // now at x = 630
    CHECK(p.touches({640, 988}, 12));
    CHECK(!p.touches({800, 988}, 12));  // not reached yet
    CHECK(!p.touches({640, 800}, 12));  // high above the truck
}
