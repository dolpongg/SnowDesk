#include <cmath>
#include <vector>

#include "core/play.h"
#include "core/windows_model.h"
#include "test.h"

using namespace snow;

namespace {

const std::vector<Screen> kScreens{{{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true}};
const Surface kFloor{kFloorBit | 0, 0, 1920, 1040, 40, {{0, 1920}}};

PileField snowy() {
    PileField f;
    std::vector<Clump> fallen;
    f.sync({kFloor}, 0.1f, fallen);
    for (int n = 0; n < 4; ++n) {
        for (float x = 2; x < 1920; x += 4) f.deposit({x, 900}, {x, 1041}, 5.0f);
    }
    return f;
}

// A world that already knows the screens.
PlayWorld world() {
    PlayWorld w;
    w.step(0, kScreens);
    return w;
}

// Scoops a ball at x and leaves it held.
void scoop(PlayWorld& w, PileField& f, float x, double t = 0) { w.press({x, 1035}, t, f); }

// Lifts a fresh ball to a point without any throwing speed.
void carry(PlayWorld& w, PileField& f, Vec2 to) {
    scoop(w, f, 300);
    w.drag(to, 1.0);
    w.drag(to, 1.5);
}

}  // namespace

TEST(press_on_snow_scoops_ball) {
    PileField f = snowy();
    PlayWorld w = world();
    const float before = f.depthAt(kFloor.id, 300);
    CHECK(w.press({300, 1035}, 0, f));
    CHECK(w.balls().size() == 1);
    if (w.balls().empty()) return;
    CHECK_NEAR(w.balls()[0].radius, 12.0f, 0.01f);
    CHECK(w.balls()[0].held);
    CHECK(f.depthAt(kFloor.id, 300) < before);
}

TEST(press_on_nothing_returns_false) {
    PileField f = snowy();
    PlayWorld w = world();
    CHECK(!w.press({300, 500}, 0, f));
    CHECK(w.balls().empty());
}

TEST(press_on_ball_picks_it_up_again) {
    PileField f = snowy();
    PlayWorld w = world();
    carry(w, f, {900, 600});
    w.release(2.0);
    const Vec2 at = w.balls()[0].pos;
    CHECK(w.press(at, 3.0, f));
    CHECK(w.balls().size() == 1);
    CHECK(w.balls()[0].held);
}

TEST(rolling_on_floor_grows) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 100);
    for (int i = 1; i <= 50; ++i) w.drag({100.0f + i * 10, 1035}, i * 0.02);
    CHECK_NEAR(w.balls()[0].radius, 24.5f, 0.5f);
    CHECK(w.balls()[0].pos.y + w.balls()[0].radius <= 1040.5f);
    for (int i = 0; i < 400; ++i) w.drag({i % 2 ? 100.0f : 900.0f, 1035}, 2.0 + i * 0.02);
    CHECK_NEAR(w.balls()[0].radius, 378.0f, 0.01f);  // across 70% of the monitor
}

TEST(carrying_in_the_air_does_not_grow) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 100);
    w.drag({100, 500}, 0.1);
    w.drag({900, 500}, 0.2);
    CHECK_NEAR(w.balls()[0].radius, 12.0f, 0.01f);
}

TEST(fast_release_throws) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 100);
    for (int i = 1; i <= 5; ++i) w.drag({100.0f + i * 20, 500}, i * 0.02);  // 1000 px/s
    w.release(0.1);
    CHECK(w.balls()[0].vel.x > 600);
    CHECK(!w.balls()[0].held);
}

TEST(slow_release_just_falls) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 100);
    for (int i = 1; i <= 5; ++i) w.drag({100.0f + i * 4, 500}, i * 0.02);  // 200 px/s
    w.release(0.1);
    CHECK(w.balls()[0].vel.x == 0);
    CHECK(w.balls()[0].vel.y == 0);
}

TEST(pause_before_release_is_not_a_throw) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 100);
    for (int i = 1; i <= 5; ++i) w.drag({100.0f + i * 40, 500}, i * 0.02);
    w.release(1.0);
    CHECK(w.balls()[0].vel.x == 0);
}

TEST(wall_bounces) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 100);
    for (int i = 1; i <= 5; ++i) w.drag({140.0f - i * 20, 300}, i * 0.02);  // leftwards 1000 px/s
    w.release(0.1);
    for (int i = 0; i < 12; ++i) w.step(1.0f / 120, kScreens);
    CHECK(w.balls().size() == 1);
    if (w.balls().empty()) return;
    CHECK_NEAR(w.balls()[0].vel.x, 600.0f, 30.0f);
    CHECK(w.balls()[0].pos.x >= w.balls()[0].radius - 0.5f);
}

TEST(ball_crosses_to_the_next_monitor) {
    const std::vector<Screen> two{{{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true},
                                  {{-1920, 0, 0, 1080}, {-1920, 0, 0, 1040}, false}};
    PileField f = snowy();
    PlayWorld w;
    w.step(0, two);
    scoop(w, f, 100);
    for (int i = 1; i <= 5; ++i) w.drag({140.0f - i * 20, 300}, i * 0.02);
    w.release(0.1);
    for (int i = 0; i < 24; ++i) w.step(1.0f / 120, two);
    CHECK(w.balls()[0].pos.x < 0);
    CHECK(w.balls()[0].vel.x < 0);
}

TEST(hard_hit_shatters) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 300);
    for (int i = 1; i <= 5; ++i) w.drag({300.0f - i * 50, 300}, i * 0.02);  // 2500 px/s
    w.release(0.1);
    for (int i = 0; i < 40; ++i) w.step(1.0f / 120, kScreens);
    CHECK(w.balls().empty());
    CHECK(!w.debris().empty());
}

TEST(cancel_drops_held_ball) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 100);
    for (int i = 1; i <= 5; ++i) w.drag({100.0f + i * 40, 500}, i * 0.02);
    w.cancel();
    CHECK(!w.balls()[0].held);
    CHECK(w.balls()[0].vel.x == 0);
    w.drag({900, 200}, 0.2);
    CHECK(w.balls()[0].pos.x < 400);
}

TEST(long_dt_does_not_tunnel) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 300);
    w.drag({300, 300}, 0.01);
    w.drag({900, 900}, 0.02);  // absurdly fast
    w.release(0.02);
    w.step(10.0f, kScreens);
    for (const Ball& b : w.balls()) {
        CHECK(b.pos.x >= 0 && b.pos.x <= 1920);
        CHECK(b.pos.y >= 0 && b.pos.y <= 1040);
    }
}

TEST(screen_removed_moves_ball_inside) {
    PileField f = snowy();
    PlayWorld w = world();
    carry(w, f, {1800, 600});
    w.release(2.0);
    const std::vector<Screen> small{{{0, 0, 1280, 720}, {0, 0, 1280, 680}, true}};
    w.step(1.0f / 120, small);
    CHECK(w.balls().size() == 1);
    if (w.balls().empty()) return;
    CHECK(w.balls()[0].pos.x <= 1280 - w.balls()[0].radius + 0.5f);
    CHECK(w.balls()[0].pos.y <= 680);
}

TEST(ball_count_capped_at_30) {
    PileField f = snowy();
    PlayWorld w = world();
    for (int i = 0; i < 35; ++i) {
        scoop(w, f, 30.0f + i * 50, i);
        w.release(i + 0.5);
    }
    CHECK(w.balls().size() == 30);
    if (w.balls().size() != 30) return;
    CHECK(w.balls().front().id > 1);
}

TEST(clear_removes_every_ball) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 100);
    w.clear();
    CHECK(w.balls().empty());
}

TEST(gentle_drop_from_high_does_not_shatter) {
    PileField f = snowy();
    PlayWorld w = world();
    carry(w, f, {900, 50});
    w.release(2.0);
    for (int i = 0; i < 360; ++i) w.step(1.0f / 120, kScreens);
    CHECK(w.balls().size() == 1);
    CHECK(w.debris().empty());
}

TEST(ball_hit_area_stops_at_the_floor) {
    const Rect resting = ballHitRect({1, {500, 1028}, {0, 0}, 12, false}, kScreens);
    CHECK(resting.b == 1040);
    CHECK(resting.l == 484 && resting.t == 1012 && resting.r == 516);
    CHECK(ballHitRect({1, {500, 300}, {0, 0}, 12, false}, kScreens).b == 316);
}

TEST(rolling_sweeps_up_the_snow_along_the_way) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 100);
    for (int i = 1; i <= 50; ++i) w.drag({100.0f + i * 10, 1035}, i * 0.02, &f);
    for (float x = 100; x <= 600; x += 20) CHECK(f.depthAt(kFloor.id, x) == 0);
    CHECK(f.depthAt(kFloor.id, 900) > 0);
}

TEST(one_long_drag_step_leaves_no_snow_behind) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 700);
    w.drag({300, 1035}, 0.02, &f);  // leftwards, a single big move
    CHECK(f.depthAt(kFloor.id, 500) == 0);
    CHECK(f.depthAt(kFloor.id, 100) > 0);
}

TEST(carrying_in_the_air_leaves_the_snow) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 100);
    const float before = f.depthAt(kFloor.id, 500);
    w.drag({100, 500}, 0.1, &f);
    w.drag({900, 500}, 0.2, &f);
    CHECK(f.depthAt(kFloor.id, 500) == before);
}

TEST(plow_takes_away_the_balls_it_drives_over) {
    PileField f = snowy();
    PlayWorld w = world();
    scoop(w, f, 200);
    w.release(0.5);  // lying on the floor
    carry(w, f, {900, 500});
    w.release(2.0);  // not stepped yet, still high above the floor
    scoop(w, f, 1500, 3.0);  // held
    Plow p;
    p.start(kFloor);
    for (int i = 0; i < 80; ++i) {
        p.step(0.1f, f);
        w.runOver(p);
    }
    CHECK(!p.active());
    CHECK(w.balls().size() == 2);
    for (const Ball& b : w.balls()) CHECK(b.pos.x > 800);
    CHECK(!w.debris().empty());
}

namespace {
// Scoops a ball at x and rolls it to full size, ending at endX.
void rollBig(PlayWorld& w, PileField& f, float x, float endX, double t) {
    scoop(w, f, x, t);
    for (int i = 0; i < 400; ++i) w.drag({i % 2 ? 400.0f : 1500.0f, 1035}, t + i * 0.02);
    w.drag({endX, 1035}, t + 9.0);
    w.release(t + 10.0);
    for (int i = 0; i < 60; ++i) w.step(1.0f / 120, kScreens);
}
}  // namespace

TEST(grabbing_a_big_ball_does_not_make_it_jump) {
    PileField f = snowy();
    PlayWorld w = world();
    rollBig(w, f, 300, 900, 0);
    const Ball before = w.balls()[0];
    const Vec2 top{before.pos.x, before.pos.y - before.radius + 10};
    CHECK(w.press(top, 20.0, f));
    CHECK_NEAR(w.balls()[0].pos.y, before.pos.y, 0.5f);
    w.drag({top.x + 100, top.y}, 20.1);  // still rolls when pushed from the top
    CHECK_NEAR(w.balls()[0].pos.x, before.pos.x + 100, 0.5f);
    CHECK_NEAR(w.balls()[0].pos.y + w.balls()[0].radius, 1040.0f, 0.5f);
    w.drag({top.x + 100, top.y - 100}, 20.2);  // and lifts with the pointer
    CHECK_NEAR(w.balls()[0].pos.y, before.pos.y - 100, 0.5f);
}

TEST(huge_snowman_stays_on_the_screen) {
    PileField f = snowy();
    PlayWorld w = world();
    Snowmen men;
    rollBig(w, f, 200, 500, 60.0);
    f = snowy();
    scoop(w, f, 1500, 90.0);
    for (int i = 0; i < 8; ++i) w.drag({i % 2 ? 1000.0f : 1800.0f, 1035}, 90.0 + i * 0.02);  // a middling head
    w.drag({500, 60}, 93.0);
    w.release(94.0);
    for (int i = 0; i < 90; ++i) w.step(1.0f / 120, kScreens, &men);
    CHECK(men.all().size() == 1);
    if (men.all().empty()) return;
    const Snowman& m = men.all()[0];
    CHECK(2 * m.bodyR + 2.22f * m.headR <= 1040.5f);  // hat included
}

TEST(big_ball_breaks_into_small_pieces) {
    PileField f = snowy();
    PlayWorld w = world();
    rollBig(w, f, 300, 900, 0);
    Plow plow;
    plow.start(kFloor);
    for (int i = 0; i < 100 && !w.balls().empty(); ++i) {
        plow.step(0.1f, f);
        w.runOver(plow);
    }
    CHECK(w.balls().empty());
    CHECK(w.debris().size() > 40);
    for (const Clump& c : w.debris()) CHECK(c.size <= 16.0f);
}
