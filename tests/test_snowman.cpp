#include <vector>

#include "core/play.h"
#include "core/snowman.h"
#include "core/windows_model.h"
#include "test.h"

using namespace snow;

namespace {

const std::vector<Screen> kScreens{{{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true}};

Ball ball(float x, float y, float r) { return {1, {x, y}, {0, 0}, r, false}; }

PileField snowy() {
    PileField f;
    std::vector<Clump> fallen;
    f.sync({{kFloorBit | 0, 0, 1920, 1040, 40, {{0, 1920}}}}, 0.1f, fallen);
    for (int n = 0; n < 4; ++n) {
        for (float x = 2; x < 1920; x += 4) f.deposit({x, 900}, {x, 1041}, 5.0f);
    }
    return f;
}

// Rolls a big ball to x=1100, then scoops a second one and lets it go at head.
void dropHead(PlayWorld& w, PileField& f, Vec2 head) {
    w.step(0, kScreens);
    w.press({100, 1035}, 0, f);
    for (int i = 1; i <= 100; ++i) w.drag({100.0f + i * 10, 1035}, i * 0.02);
    w.release(3.0);
    w.press({300, 1035}, 4.0, f);
    w.drag(head, 5.0);
    w.release(6.0);
}

}  // namespace

TEST(small_on_big_makes_snowman) {
    Snowmen s;
    CHECK(s.tryStack(ball(505, 940, 25), ball(500, 1000, 40)));
    CHECK(s.all().size() == 1);
    if (s.all().empty()) return;
    CHECK_NEAR(s.all()[0].base.x, 500.0f, 0.01f);
    CHECK_NEAR(s.all()[0].base.y, 1040.0f, 0.01f);
    CHECK_NEAR(s.all()[0].bodyR, 40.0f, 0.01f);
    CHECK_NEAR(s.all()[0].headR, 25.0f, 0.01f);
}

TEST(too_small_or_off_center_does_not) {
    Snowmen s;
    CHECK(!s.tryStack(ball(500, 960, 15), ball(500, 1011, 29)));  // bottom too small
    CHECK(!s.tryStack(ball(500, 935, 33), ball(500, 1000, 40)));  // head too big
    CHECK(!s.tryStack(ball(521, 940, 25), ball(500, 1000, 40)));  // off centre
    CHECK(!s.tryStack(ball(505, 1000, 25), ball(500, 1000, 40)));  // beside, not on top
    CHECK(!s.tryStack(ball(500, 700, 25), ball(500, 1000, 40)));  // far above
    CHECK(s.all().empty());
}

TEST(parts_appear_in_order) {
    Snowmen s;
    s.add(0, {500, 1040}, 40, 28);
    CHECK(s.all()[0].parts() == 0);
    for (int i = 0; i < 5; ++i) s.step(0.1f);
    CHECK(s.all()[0].parts() == 1);
    for (int i = 0; i < 12; ++i) s.step(0.1f);
    CHECK(s.all()[0].parts() == 4);
}

TEST(snowman_changes_pose) {
    Snowmen s;
    s.add(0, {500, 1040}, 40, 28);
    bool seen[3] = {};
    for (int i = 0; i < 300; ++i) {
        s.step(0.1f);
        seen[static_cast<int>(s.all()[0].pose)] = true;
    }
    CHECK(seen[0] && seen[1] && seen[2]);
}

TEST(eleventh_replaces_oldest) {
    Snowmen s;
    for (int i = 0; i < 11; ++i) s.make(i % 5, kScreens[0]);
    CHECK(s.all().size() == 10);
    CHECK(s.all().front().id == 2);
    for (const Snowman& m : s.all()) {
        CHECK(m.base.x >= m.bodyR && m.base.x <= 1920 - m.bodyR);
        CHECK_NEAR(m.base.y, 1040.0f, 0.01f);
    }
}

TEST(keep_inside_after_screen_change) {
    Snowmen s;
    s.add(1, {1800, 1040}, 40, 28);
    s.keepInside({{{0, 0, 1280, 720}, {0, 0, 1280, 680}, true}});
    CHECK_NEAR(s.all()[0].base.x, 1240.0f, 0.01f);
    CHECK_NEAR(s.all()[0].base.y, 680.0f, 0.01f);
}

TEST(dropped_head_becomes_snowman) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    dropHead(w, f, {1100, 850});
    for (int i = 0; i < 60; ++i) w.step(1.0f / 60, kScreens, &s);
    CHECK(s.all().size() == 1);
    CHECK(w.balls().empty());
}

TEST(head_dropped_elsewhere_stays_a_ball) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    dropHead(w, f, {600, 850});
    for (int i = 0; i < 60; ++i) w.step(1.0f / 60, kScreens, &s);
    CHECK(s.all().empty());
    CHECK(w.balls().size() == 2);
}

TEST(knock_down_removes_only_the_one_hit) {
    Snowmen s;
    s.add(0, {500, 1040}, 40, 28);
    s.add(1, {900, 1040}, 40, 28);
    std::vector<Clump> debris;
    CHECK(s.knockDown({500, 940}, 0, debris));  // on the first one's head
    CHECK(s.all().size() == 1);
    if (s.all().size() != 1) return;
    CHECK(s.all()[0].base.x == 900);
    CHECK(!debris.empty());
}

TEST(knock_down_misses_beside_a_snowman) {
    Snowmen s;
    s.add(0, {500, 1040}, 40, 28);
    std::vector<Clump> debris;
    CHECK(!s.knockDown({560, 960}, 0, debris));
    CHECK(s.knockDown({560, 1000}, 25, debris));  // a ball that reaches the body
    CHECK(s.all().empty());
}

TEST(thrown_ball_knocks_down_a_snowman) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    w.step(0, kScreens);
    s.add(0, {900, 1040}, 40, 28);
    w.press({300, 1035}, 0, f, &s);
    for (int i = 1; i <= 5; ++i) w.drag({500.0f + i * 20, 960}, i * 0.02);
    w.release(0.1);
    for (int i = 0; i < 60; ++i) w.step(1.0f / 60, kScreens, &s);
    CHECK(s.all().empty());
    CHECK(w.balls().empty());
    CHECK(!w.debris().empty());
}

TEST(placed_ball_leaves_the_snowman_standing) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    w.step(0, kScreens);
    s.add(0, {900, 1040}, 40, 28);
    w.press({300, 1035}, 0, f, &s);
    w.drag({900, 800}, 1.0);
    w.release(2.0);
    for (int i = 0; i < 120; ++i) w.step(1.0f / 60, kScreens, &s);
    CHECK(s.all().size() == 1);
    CHECK(w.balls().size() == 1);
}

TEST(pressing_a_snowman_does_not_scoop_the_snow_behind_it) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    w.step(0, kScreens);
    s.add(0, {900, 1040}, 40, 28);
    CHECK(w.press({900, 1035}, 0, f, &s));  // picks the snowman up instead
    CHECK(w.balls().empty());
}

TEST(double_click_knocks_down_a_snowman) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    w.step(0, kScreens);
    s.add(0, {900, 1040}, 40, 28);
    w.doubleClick({900, 1000}, 0, f, s);
    CHECK(s.all().empty());
    CHECK(w.balls().empty());
    CHECK(!w.debris().empty());
}

TEST(double_click_on_snow_still_scoops) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    w.step(0, kScreens);
    w.doubleClick({300, 1035}, 0, f, s);
    CHECK(w.balls().size() == 1);
}

namespace {

// One snowman at x=900, picked up by its body and dragged to a point, still held.
void carrySnowman(PlayWorld& w, PileField& f, Snowmen& s, Vec2 to, const std::vector<Screen>& screens = kScreens) {
    w.step(0, screens);
    s.add(0, {900, 1040}, 40, 28);
    w.press({900, 1000}, 0, f, &s);
    w.drag(to, 0.5);
}

void settle(PlayWorld& w, Snowmen& s, const std::vector<Screen>& screens = kScreens) {
    for (int i = 0; i < 180; ++i) w.step(1.0f / 60, screens, &s);
}

}  // namespace

TEST(snowman_follows_the_pointer_while_held) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    carrySnowman(w, f, s, {500, 800});
    CHECK_NEAR(s.all()[0].base.x, 500.0f, 0.01f);
    CHECK_NEAR(s.all()[0].base.y, 840.0f, 0.01f);
    for (int i = 0; i < 60; ++i) w.step(1.0f / 60, kScreens, &s);
    CHECK_NEAR(s.all()[0].base.y, 840.0f, 0.01f);  // does not fall while held
    CHECK(s.moving());
}

TEST(snowman_dropped_gently_settles_on_the_floor) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    carrySnowman(w, f, s, {500, 800});
    w.release(1.0);
    settle(w, s);
    CHECK(s.all().size() == 1);
    if (s.all().empty()) return;
    CHECK_NEAR(s.all()[0].base.x, 500.0f, 0.01f);
    CHECK_NEAR(s.all()[0].base.y, 1040.0f, 0.01f);
    CHECK(!s.moving());
    CHECK(w.debris().empty());
}

TEST(snowman_dropped_from_too_high_breaks) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    carrySnowman(w, f, s, {500, 400});  // 600 px above the floor
    w.release(1.0);
    settle(w, s);
    CHECK(s.all().empty());
    CHECK(!w.debris().empty());
}

TEST(snowman_click_without_dragging_stays_put) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    carrySnowman(w, f, s, {903, 1002});
    w.release(1.0);
    CHECK_NEAR(s.all()[0].base.x, 900.0f, 0.01f);
    CHECK_NEAR(s.all()[0].base.y, 1040.0f, 0.01f);
}

TEST(snowman_cannot_be_pushed_below_the_floor_or_off_screen) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    carrySnowman(w, f, s, {5, 1078});
    CHECK_NEAR(s.all()[0].base.y, 1040.0f, 0.01f);
    w.release(1.0);
    CHECK_NEAR(s.all()[0].base.x, 40.0f, 0.01f);
}

TEST(snowman_is_set_down_safely_when_play_ends) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    carrySnowman(w, f, s, {500, 300});
    w.cancel();
    CHECK_NEAR(s.all()[0].base.y, 1040.0f, 0.01f);
    settle(w, s);
    CHECK(s.all().size() == 1);
    CHECK(!s.moving());
}

TEST(snowman_can_move_to_another_monitor) {
    const std::vector<Screen> two{kScreens[0], {{-1280, 0, 0, 720}, {-1280, 0, 0, 680}, false}};
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;
    carrySnowman(w, f, s, {-600, 500}, two);
    w.release(1.0);
    settle(w, s, two);
    CHECK(s.all().size() == 1);
    if (s.all().empty()) return;
    CHECK_NEAR(s.all()[0].base.x, -600.0f, 0.01f);
    CHECK_NEAR(s.all()[0].base.y, 680.0f, 0.01f);
}

TEST(too_tall_snowman_is_scaled_to_fit) {
    Snowmen s;
    CHECK(s.tryStack(ball(500, 100, 200), ball(500, 662, 378), 1040));
    if (s.all().empty()) return;
    const Snowman& m = s.all()[0];
    CHECK_NEAR(2 * m.bodyR + 2.22f * m.headR, 1040.0f, 0.5f);
    CHECK_NEAR(m.headR / m.bodyR, 200.0f / 378.0f, 0.001f);
    CHECK(s.tryStack(ball(505, 940, 25), ball(500, 1000, 40), 1040));
    CHECK_NEAR(s.all()[1].bodyR, 40.0f, 0.01f);  // a small one keeps its size
}

TEST(huge_snowman_breaks_into_small_pieces) {
    Snowmen s;
    s.add(0, {900, 1040}, 300, 150);
    std::vector<Clump> debris;
    CHECK(s.knockDown({900, 740}, 0, debris));
    CHECK(debris.size() > 60);
    for (const Clump& c : debris) CHECK(c.size <= 16.0f);
}

TEST(snowman_is_behind_a_window_that_covers_its_spot) {
    Snowmen s;
    s.add(0, {500, 1040}, 40, 28);
    const Rect box = snowmanRect(s.all()[0]);
    CHECK(isBehind(box, {{-8, -8, 1928, 1048}}));     // maximized
    CHECK(isBehind(box, {{300, 700, 700, 990}}));     // only the head
    CHECK(!isBehind(box, {{300, 200, 700, 800}}));    // window above it
    CHECK(!isBehind(box, {{600, 700, 900, 1040}}));   // beside it
    CHECK(!isBehind(box, {{200, 700, 468, 1040}}));   // an 8px overhang, as from the next monitor
    CHECK(!isBehind(box, {}));
}

TEST(a_scarecrow_can_be_moved_again_and_again) {
    PileField f = snowy();
    PlayWorld w;
    Snowmen s;

    w.step(0, kScreens);
    s.add(kSnowmanKinds + 2, {900, 1040}, 40, 28);
    for (float x : {500.0f, 1200.0f, 300.0f}) {
        CHECK(w.press({s.all()[0].base.x, s.all()[0].base.y - 60}, 0, f, &s));
        w.drag({x, 800}, 0.5);
        w.release(1.0);
        settle(w, s);
        CHECK(s.all().size() == 1);
        if (s.all().empty()) return;
        CHECK_NEAR(s.all()[0].base.x, x, 0.01f);
        CHECK(!s.moving());
    }
}
