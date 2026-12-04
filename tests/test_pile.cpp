#include <algorithm>
#include <cmath>
#include <vector>

#include "core/pile.h"
#include "core/windows_model.h"
#include "test.h"

using namespace snow;

namespace {
Surface ledge(uint64_t id, float left, float right, float y) {
    return {id, left, right, y, 18.0f, {{left, right}}};
}
bool drop(PileField& f, float x, uint64_t id, float y, float amount = 2.0f, float cap = 1.0f) {
    return f.deposit({x, y - f.depthAt(id, x) - 50.0f}, {x, y - f.depthAt(id, x) + 1.0f}, amount, cap);
}
void sync(PileField& f, std::vector<Surface> s, std::vector<Clump>& fallen, float dt = 0.1f) {
    f.sync(s, dt, fallen);
}
}  // namespace

TEST(deposit_on_visible_segment) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    CHECK(drop(f, 100, 1, 300));
    CHECK(f.depthAt(1, 100) > 0);
}

TEST(deposit_misses_hidden_segment) {
    PileField f;
    std::vector<Clump> fallen;
    Surface s = ledge(1, 0, 400, 300);
    s.visible = {{200, 400}};
    sync(f, {s}, fallen);
    CHECK(!drop(f, 100, 1, 300));
    CHECK(f.depthAt(1, 100) == 0);
}

TEST(depth_never_exceeds_max) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 40, 300)}, fallen);
    for (int i = 0; i < 10000; ++i) drop(f, 10, 1, 300);
    for (float d : f.columns(1)) CHECK(d <= 18.0f);
    CHECK(f.depthAt(1, 10) > 10);
}

TEST(closed_surface_drops_clumps) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    for (int i = 0; i < 20; ++i) drop(f, 100, 1, 300);
    sync(f, {}, fallen);
    CHECK(!fallen.empty());
    CHECK(f.depthAt(1, 100) == 0);
}

TEST(slow_move_carries_snow) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    for (int i = 0; i < 5; ++i) drop(f, 102, 1, 300);
    const float before = f.depthAt(1, 102);
    sync(f, {ledge(1, 60, 460, 300)}, fallen);  // 600 px/s
    CHECK(fallen.empty());
    CHECK_NEAR(f.depthAt(1, 162), before, 0.01f);
}

TEST(fast_move_drops_snow) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    for (int i = 0; i < 5; ++i) drop(f, 102, 1, 300);
    sync(f, {ledge(1, 180, 580, 300)}, fallen);  // 1800 px/s
    CHECK(!fallen.empty());
    CHECK(f.depthAt(1, 282) == 0);
}

TEST(resize_keeps_overlapping_columns) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    for (int i = 0; i < 5; ++i) drop(f, 302, 1, 300);
    const float before = f.depthAt(1, 302);
    sync(f, {ledge(1, 200, 400, 300)}, fallen);  // left edge dragged fast
    CHECK(fallen.empty());
    CHECK_NEAR(f.depthAt(1, 302), before, 0.01f);
}

TEST(removed_screen_drops_its_floor) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 100, 300), ledge(2, 100, 200, 300)}, fallen);
    for (int i = 0; i < 5; ++i) drop(f, 150, 2, 300);
    sync(f, {ledge(1, 0, 100, 300)}, fallen);
    CHECK(f.surfaces().size() == 1);
    CHECK(f.depthAt(2, 150) == 0);
}

TEST(negative_coordinates_work) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, -1920, 0, 300)}, fallen);
    CHECK(drop(f, -1919, 1, 300));
    CHECK(f.depthAt(1, -1919) > 0);
}

TEST(take_returns_removed_amount) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    for (int i = 0; i < 5; ++i) drop(f, 100, 1, 300);
    float total = 0;
    for (float d : f.columns(1)) total += d * 4.0f;
    CHECK_NEAR(f.take(1, 100, 100), total, 0.01f);
    CHECK(f.depthAt(1, 100) == 0);
}

TEST(clear_range_and_clear) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    drop(f, 50, 1, 300);
    drop(f, 350, 1, 300);
    f.clearRange(1, 0, 200);
    CHECK(f.depthAt(1, 50) == 0);
    CHECK(f.depthAt(1, 350) > 0);
    f.clear();
    CHECK(f.depthAt(1, 350) == 0);
    CHECK(f.surfaces().size() == 1);
}

TEST(full_pile_has_gentle_hills_not_a_straight_line) {
    PileField f;
    std::vector<Clump> fallen;
    const Surface floor{7, 0, 1920, 1040, 40.0f, {{0, 1920}}};
    sync(f, {floor}, fallen);
    for (int pass = 0; pass < 80; ++pass) {
        for (float x = 2; x < 1920; x += 4) drop(f, x, 7, 1040, 3.0f);
    }
    const std::vector<float>& c = f.columns(7);
    float low = c[0], high = c[0], step = 0;
    for (size_t i = 0; i < c.size(); ++i) {
        low = std::min(low, c[i]);
        high = std::max(high, c[i]);
        if (i) step = std::max(step, std::fabs(c[i] - c[i - 1]));
    }
    CHECK(high <= 40.0f);
    CHECK(low >= 20.0f);          // still well covered everywhere
    CHECK(high - low >= 10.0f);   // visibly uneven
    CHECK(step <= 3.0f);          // without jagged teeth
}

TEST(outline_key_ignores_changes_too_small_to_see) {
    const Surface s = ledge(1, 0, 40, 300);
    std::vector<float> a(10, 5.0f), b = a;
    b[4] += 0.02f;  // far less than a pixel
    CHECK(outlineKey(s, a) == outlineKey(s, b));
}

TEST(outline_key_changes_when_the_pile_visibly_changes) {
    const Surface s = ledge(1, 0, 40, 300);
    std::vector<float> a(10, 5.0f), b = a;
    b[4] += 1.0f;
    CHECK(outlineKey(s, a) != outlineKey(s, b));
}

TEST(outline_key_changes_when_the_surface_moves_or_is_covered) {
    const std::vector<float> c(10, 5.0f);
    const Surface s = ledge(1, 0, 40, 300);
    Surface moved = s;
    moved.y = 301;
    Surface covered = s;
    covered.visible = {{0, 20}};
    CHECK(outlineKey(s, c) != outlineKey(moved, c));
    CHECK(outlineKey(s, c) != outlineKey(covered, c));
}

TEST(outline_depth_snaps_to_quarter_pixels) {
    CHECK(outlineDepth(5.0f) == 5.0f);
    CHECK(outlineDepth(5.02f) == 5.0f);
    CHECK(outlineDepth(5.2f) == 5.25f);
}

TEST(touches_matches_deposit_but_leaves_columns_unchanged) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    const Vec2 above{200, 100}, onto{200, 301};
    CHECK(f.touches(above, onto));
    CHECK_NEAR(f.depthAt(1, 200), 0.0f, 1e-6f);
    CHECK(!f.touches({200, 100}, {200, 200}));  // still in the air
    CHECK(!f.touches({500, 100}, {500, 301}));  // beside the ledge
    CHECK(f.deposit(above, onto, 2.0f));
    CHECK_NEAR(f.depthAt(1, 200), 2.0f, 1e-6f);
}

TEST(touches_hidden_segment_is_a_miss) {
    PileField f;
    std::vector<Clump> fallen;
    Surface s = ledge(1, 0, 400, 300);
    s.visible = {{0, 100}};
    sync(f, {s}, fallen);
    CHECK(!f.touches({200, 100}, {200, 301}));
    CHECK(f.touches({50, 100}, {50, 301}));
}

TEST(touches_still_true_on_a_full_pile) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    for (int i = 0; i < 100; ++i) drop(f, 200, 1, 300);
    const float depth = f.depthAt(1, 200);
    CHECK(f.touches({200, 300 - depth - 40}, {200, 300 - depth + 1}));
}

TEST(capped_deposit_stops_at_a_share_of_the_limit) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    for (int i = 0; i < 200; ++i) drop(f, 100, 1, 300, 1.0f, 0.1f);
    CHECK(f.depthAt(1, 100) > 0);
    CHECK(f.depthAt(1, 100) <= 18.0f * 0.1f + 0.001f);
}

TEST(floor_only_deposit_ignores_windows) {
    PileField f;
    std::vector<Clump> fallen;
    Surface floor = ledge(kFloorBit | 1, 0, 400, 300);
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    CHECK(!f.deposit({100, 200}, {100, 301}, 1.0f, 1.0f, true));
    PileField g;
    sync(g, {floor}, fallen);
    CHECK(g.deposit({100, 200}, {100, 301}, 1.0f, 1.0f, true));
}

TEST(dry_lowers_every_column_and_stops_at_zero) {
    PileField f;
    std::vector<Clump> fallen;
    sync(f, {ledge(1, 0, 400, 300)}, fallen);
    drop(f, 100, 1, 300, 2.0f);
    const float before = f.depthAt(1, 100);
    f.dry(0.5f);
    CHECK(f.depthAt(1, 100) < before);
    f.dry(100.0f);
    CHECK(f.depthAt(1, 100) == 0);
}
