#include <vector>

#include "core/frame.h"
#include "core/play.h"
#include "core/windows_model.h"
#include "test.h"

using namespace snow;

namespace {

const Screen kMain{{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true};
const Screen kSub{{-1920, 0, 0, 1080}, {-1920, 0, 0, 1040}, false};
const Rect kMaximized{-8, -8, 1928, 1048};

PileField piled(const Surface& surface) {
    PileField f;
    std::vector<Clump> fallen;
    f.sync({surface}, 0.1f, fallen);
    for (float x = surface.left + 2; x < surface.right; x += 4) {
        f.deposit({x, surface.y - 50}, {x, surface.y + 1}, 5.0f);
    }
    return f;
}

}  // namespace

TEST(quick_icon_queries_repeat_every_second) {
    CHECK(iconQueryDelayMs(16) == 1000);
    CHECK(iconQueryDelayMs(100) == 1000);
}

TEST(slow_icon_queries_back_off) { CHECK(iconQueryDelayMs(101) == 10000); }

TEST(bare_desktop_needs_drawing) { CHECK(screenNeedsDrawing(kMain, {}, PileField{}, {})); }

TEST(maximized_window_needs_no_drawing) {
    CHECK(!screenNeedsDrawing(kMain, {kMaximized}, PileField{}, {}));
}

TEST(two_windows_side_by_side_cover_the_screen) {
    // Snapped windows can leave a pixel or two between them.
    CHECK(!screenNeedsDrawing(kMain, {{0, 0, 959, 1040}, {961, 0, 1920, 1040}}, PileField{}, {}));
}

TEST(window_leaving_a_gap_needs_drawing) {
    CHECK(screenNeedsDrawing(kMain, {{0, 0, 1800, 1040}}, PileField{}, {}));
    CHECK(screenNeedsDrawing(kMain, {{0, 100, 1920, 1040}}, PileField{}, {}));
}

TEST(only_the_covered_monitor_rests) {
    CHECK(!screenNeedsDrawing(kMain, {kMaximized}, PileField{}, {}));
    CHECK(screenNeedsDrawing(kSub, {kMaximized}, PileField{}, {}));
}

TEST(snowman_keeps_a_covered_screen_drawn) {
    CHECK(screenNeedsDrawing(kMain, {kMaximized}, PileField{}, {{500, 900, 580, 1040}}));
    CHECK(!screenNeedsDrawing(kMain, {kMaximized}, PileField{}, {{-500, 900, -420, 1040}}));
}

TEST(visible_snow_keeps_a_covered_screen_drawn) {
    const PileField ledge = piled({5, 100, 900, 300, 18, {{100, 900}}});
    CHECK(screenNeedsDrawing(kMain, {kMaximized}, ledge, {}));
    CHECK(!screenNeedsDrawing(kSub, {{-1928, -8, 8, 1048}}, ledge, {}));
}

TEST(hidden_or_empty_snow_does_not_count) {
    const PileField hidden = piled({kFloorBit | 0, 0, 1920, 1040, 40, {}});
    CHECK(!screenNeedsDrawing(kMain, {kMaximized}, hidden, {}));
    PileField bare;
    std::vector<Clump> fallen;
    bare.sync({{kFloorBit | 0, 0, 1920, 1040, 40, {{0, 1920}}}}, 0.1f, fallen);
    CHECK(!screenNeedsDrawing(kMain, {kMaximized}, bare, {}));
}

TEST(frame_rate_follows_what_is_happening) {
    CHECK(frameRate({false, false, false}) == 30);
    CHECK(frameRate({false, false, true}) == 60);
    CHECK(frameRate({false, true, true}) == 20);
    CHECK(frameRate({true, false, true}) == 5);
}

TEST(play_world_reports_movement) {
    const std::vector<Screen> screens{kMain};
    PileField f = piled({kFloorBit | 0, 0, 1920, 1040, 40, {{0, 1920}}});
    PlayWorld w;
    w.step(0, screens);
    CHECK(!w.moving());
    w.press({300, 1037}, 0, f);
    CHECK(w.moving());  // held
    w.drag({900, 500}, 1.0);
    w.release(2.0);
    w.step(1.0f / 30, screens);
    CHECK(w.moving());  // falling
    for (int i = 0; i < 300; ++i) w.step(1.0f / 30, screens);
    CHECK(!w.moving());
}

TEST(snap_rounds_outward_to_the_grid) {
    const Rect r = snapOut({3, 10, 21, 17}, 8);
    CHECK(r.l == 0 && r.t == 8 && r.r == 24 && r.b == 24);
    const Rect same = snapOut({8, 16, 24, 32}, 8);
    CHECK(same.l == 8 && same.t == 16 && same.r == 24 && same.b == 32);
    const Rect negative = snapOut({-9, -1, -2, 1}, 8);
    CHECK(negative.l == -16 && negative.t == -8 && negative.r == 0 && negative.b == 8);
}

TEST(small_moves_share_one_snapped_shape) {
    // A ball rolling a few pixels keeps the same clickable shape.
    CHECK(snapOut({101, 50, 141, 90}, 8).l == snapOut({103, 52, 143, 92}, 8).l);
    CHECK(snapOut({101, 50, 141, 90}, 8).r == snapOut({103, 52, 143, 92}, 8).r);
}

TEST(input_shape_changes_are_spaced_out) {
    CHECK(!inputReshapeDue(0));
    CHECK(!inputReshapeDue(999));
    CHECK(inputReshapeDue(1000));
}

TEST(frame_rate_drops_when_three_or_more_screens_are_drawn) {
    CHECK(frameRate({false, false, false, 2}) == 30);
    CHECK(frameRate({false, false, false, 3}) == 20);
    CHECK(frameRate({false, false, true, 3}) == 40);
    CHECK(frameRate({false, true, true, 3}) == 20);
    CHECK(frameRate({true, false, true, 3}) == 5);
}

TEST(bare_desktop_needs_no_drawing_when_nothing_falls) {
    CHECK(!screenNeedsDrawing(kMain, {}, PileField{}, {}, false));
    CHECK(screenNeedsDrawing(kMain, {}, PileField{}, {}, true));
}

TEST(things_still_need_drawing_when_nothing_falls) {
    CHECK(screenNeedsDrawing(kMain, {}, PileField{}, {{100, 100, 200, 200}}, false));
}

TEST(hidden_floor_leaves_the_taskbar_strip_to_be_kept_clear) {
    // A maximized window hides the whole floor line: the strip down to the screen edge is shut off.
    Surface floor{kFloorBit | 0, 0, 1920, 1040, 40, {}};
    PileField f;
    std::vector<Clump> fallen;
    f.sync({floor}, 0.1f, fallen);
    const std::vector<Rect> strips = hiddenFloorStrips(f, {kMain});
    CHECK(strips.size() == 1);
    if (strips.empty()) return;
    CHECK_NEAR(strips[0].l, 0.0f, 0.01f);
    CHECK_NEAR(strips[0].r, 1920.0f, 0.01f);
    CHECK_NEAR(strips[0].t, 1040.0f, 0.01f);
    CHECK_NEAR(strips[0].b, 1080.0f, 0.01f);
}

TEST(visible_floor_stays_open_and_partly_hidden_floor_shuts_only_the_hidden_part) {
    Surface open{kFloorBit | 0, 0, 1920, 1040, 40, {{0, 1920}}};
    PileField f;
    std::vector<Clump> fallen;
    f.sync({open}, 0.1f, fallen);
    CHECK(hiddenFloorStrips(f, {kMain}).empty());
    Surface part{kFloorBit | 0, 0, 1920, 1040, 40, {{0, 600}, {1000, 1920}}};
    f.sync({part}, 0.1f, fallen);
    const std::vector<Rect> strips = hiddenFloorStrips(f, {kMain});
    CHECK(strips.size() == 1);
    if (strips.empty()) return;
    CHECK_NEAR(strips[0].l, 600.0f, 0.01f);
    CHECK_NEAR(strips[0].r, 1000.0f, 0.01f);
}

TEST(a_floor_at_the_screen_edge_has_no_strip) {
    Surface floor{kFloorBit | 0, 0, 1920, 1080, 40, {}};  // taskbar on the side or hidden
    PileField f;
    std::vector<Clump> fallen;
    f.sync({floor}, 0.1f, fallen);
    CHECK(hiddenFloorStrips(f, {kMain}).empty());
}
