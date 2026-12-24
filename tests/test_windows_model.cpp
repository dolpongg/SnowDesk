#include <vector>

#include "core/windows_model.h"
#include "test.h"

using namespace snow;

namespace {
const std::vector<Screen> kOne{{{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true}};
const std::vector<Screen> kScreen{{{0, 0, 1920, 1080}, {0, 0, 1920, 1040}, true}};

WinInfo win(uint64_t id, Rect r) {
    WinInfo w{};
    w.id = id;
    w.rect = r;
    w.visible = true;
    return w;
}
WinInfo desktop() {
    WinInfo w = win(999, {0, 0, 1920, 1080});
    w.desktop = true;
    return w;
}
const Surface* find(const std::vector<Surface>& all, uint64_t id) {
    for (const auto& s : all) {
        if (s.id == id) return &s;
    }
    return nullptr;
}
}  // namespace

TEST(no_windows_is_play) { CHECK(isPlayState({desktop()}, kOne)); }

TEST(one_visible_window_is_not_play) {
    CHECK(!isPlayState({win(1, {10, 100, 500, 500}), desktop()}, kOne));
}

TEST(all_minimized_is_play) {
    WinInfo a = win(1, {10, 100, 500, 500});
    a.minimized = true;
    CHECK(isPlayState({a, desktop()}, kOne));
}

TEST(windows_below_raised_desktop_do_not_count) {
    const std::vector<WinInfo> list{desktop(), win(1, {10, 100, 500, 500})};
    CHECK(isPlayState(list, kOne));
    const auto s = buildSurfaces(list, kScreen, true);
    CHECK(s.size() == 1);
    CHECK(find(s, kFloorBit) != nullptr);
}

TEST(cloaked_tool_own_taskbar_empty_do_not_count) {
    std::vector<WinInfo> each(6, win(1, {10, 100, 500, 500}));
    each[0].cloaked = true;
    each[1].toolWindow = true;
    each[2].own = true;
    each[3].taskbar = true;
    each[4].rect = {10, 100, 10, 100};
    each[5].visible = false;
    for (const auto& w : each) {
        CHECK(isPlayState({w, desktop()}, kOne));
        CHECK(buildSurfaces({w, desktop()}, kScreen, true).size() == 1);
    }
}

TEST(upper_window_cuts_ledge) {
    const std::vector<WinInfo> list{win(1, {100, 200, 200, 400}), win(2, {0, 300, 500, 700}), desktop()};
    const auto s = buildSurfaces(list, kScreen, true);
    const Surface* lower = find(s, 2);
    CHECK(lower != nullptr);
    if (!lower) return;
    CHECK(lower->y == 300);
    CHECK(lower->maxDepth == 18);
    CHECK(lower->visible.size() == 2);
    if (lower->visible.size() != 2) return;
    CHECK(lower->visible[0].l == 0 && lower->visible[0].r == 100);
    CHECK(lower->visible[1].l == 200 && lower->visible[1].r == 500);
}

TEST(maximized_has_no_ledge) {
    WinInfo m = win(1, {0, 0, 1920, 1040});
    m.maximized = true;
    const auto s = buildSurfaces({m, desktop()}, kScreen, true);
    CHECK(find(s, 1) == nullptr);
    const Surface* floor = find(s, kFloorBit);
    CHECK(floor != nullptr && floor->visible.empty());
}

TEST(window_at_screen_top_has_no_visible_ledge) {
    const auto s = buildSurfaces({win(1, {0, 0, 500, 500}), desktop()}, kScreen, true);
    const Surface* w = find(s, 1);
    CHECK(w != nullptr && w->visible.empty());
}

TEST(floor_uses_taskbar_top) {
    auto s = buildSurfaces({desktop()}, kScreen, true);
    CHECK(s.size() == 1 && s[0].y == 1040 && s[0].maxDepth == 40);
    const std::vector<Screen> noBar{{{0, 0, 1920, 1080}, {0, 0, 1920, 1080}, true}};
    s = buildSurfaces({desktop()}, noBar, true);
    CHECK(s.size() == 1 && s[0].y == 1080);
}

TEST(on_windows_off_leaves_floor_only) {
    const auto s = buildSurfaces({win(1, {10, 100, 500, 500}), desktop()}, kScreen, false);
    CHECK(s.size() == 1);
}

TEST(fullscreen_foreground_hides) {
    CHECK(shouldHide({win(1, {0, 0, 1920, 1080}), desktop()}, kScreen, 1));
}

TEST(maximized_does_not_hide) {
    WinInfo m = win(1, {0, 0, 1920, 1040});
    m.maximized = true;
    CHECK(!shouldHide({m, desktop()}, kScreen, 1));
    const std::vector<Screen> noBar{{{0, 0, 1920, 1080}, {0, 0, 1920, 1080}, true}};
    m.rect = {0, 0, 1920, 1080};
    CHECK(!shouldHide({m, desktop()}, noBar, 1));
}

TEST(desktop_foreground_does_not_hide) { CHECK(!shouldHide({desktop()}, kScreen, 999)); }

TEST(falling_snow_is_hidden_over_windows) {
    const auto covers = coverRects({win(1, {100, 200, 500, 600}), desktop()}, kOne);
    CHECK(isCovered({300, 400}, 3, covers));
    CHECK(isCovered({98, 400}, 3, covers));    // the edge of the flake would overlap
    CHECK(!isCovered({300, 190}, 3, covers));  // above the window
    CHECK(!isCovered({700, 400}, 3, covers));  // beside the window
}

TEST(hidden_windows_do_not_hide_snow) {
    WinInfo away = win(1, {100, 200, 500, 600});
    away.minimized = true;
    CHECK(coverRects({away, desktop()}, kOne).empty());
    // "Show desktop": the window sits below the raised desktop.
    CHECK(coverRects({desktop(), win(2, {100, 200, 500, 600})}, kOne).empty());
}

TEST(offscreen_and_tiny_windows_do_not_count) {
    for (const Rect& r : {Rect{-32000, -32000, -31800, -31900}, Rect{5000, 100, 5400, 500},
                          Rect{100, 100, 101, 101}, Rect{1918, 100, 2400, 500}}) {
        const std::vector<WinInfo> list{win(1, r), desktop()};
        CHECK(isPlayState(list, kOne));
        CHECK(coverRects(list, kOne).empty());
        CHECK(buildSurfaces(list, kOne, true).size() == 1);  // the floor only
    }
    CHECK(!isPlayState({win(1, {1900, 100, 2400, 500}), desktop()}, kOne));
}

namespace {
// A desktop widget as reported on a real PC: small, always on top, no title bar, no taskbar button.
WinInfo widget() {
    WinInfo w = win(7, {1679, 844, 1904, 1024});
    w.topmost = true;
    return w;
}
}  // namespace

TEST(desktop_widget_does_not_block_play) {
    const std::vector<WinInfo> list{widget(), desktop()};
    CHECK(isPlayState(list, kOne));
    CHECK(coverRects(list, kOne).empty());
    CHECK(buildSurfaces(list, kOne, true).size() == 1);  // no snow ledge on a widget
    const auto floating = floatingRects(list, kOne);
    CHECK(floating.size() == 1);
    if (floating.size() == 1) CHECK(floating[0].l == 1679 && floating[0].b == 1024);
}

TEST(small_windows_that_are_not_widgets_still_count) {
    std::vector<WinInfo> each(4, widget());
    each[0].topmost = false;
    each[1].titleBar = true;
    each[2].appWindow = true;              // has a taskbar button
    each[3].rect = {100, 100, 700, 400};   // too big for a widget
    for (const WinInfo& w : each) {
        CHECK(!isPlayState({w, desktop()}, kOne));
        CHECK(floatingRects({w, desktop()}, kOne).empty());
    }
}

TEST(hidden_widgets_are_not_floating) {
    WinInfo away = widget();
    away.minimized = true;
    CHECK(floatingRects({away, desktop()}, kOne).empty());
}

namespace {
const std::vector<Screen> kTwo{kOne[0], {{-1920, 0, 0, 1080}, {-1920, 0, 0, 1040}, false}};
}  // namespace

TEST(only_the_monitor_without_windows_is_clear) {
    const auto clear = clearScreens({win(1, {100, 100, 800, 600}), desktop()}, kTwo);
    CHECK((clear == std::vector<bool>{false, true}));
    CHECK(isPlayState({win(1, {100, 100, 800, 600}), desktop()}, kTwo));
}

TEST(window_across_two_monitors_covers_both) {
    const auto clear = clearScreens({win(1, {-300, 100, 300, 600}), desktop()}, kTwo);
    CHECK((clear == std::vector<bool>{false, false}));
    CHECK(!isPlayState({win(1, {-300, 100, 300, 600}), desktop()}, kTwo));
}

TEST(a_sliver_over_the_next_monitor_does_not_cover_it) {
    const auto clear = clearScreens({win(1, {-8, 100, 800, 600}), desktop()}, kTwo);
    CHECK((clear == std::vector<bool>{false, true}));
}

TEST(widgets_and_minimized_windows_leave_monitors_clear) {
    WinInfo away = win(2, {-900, 100, -300, 600});
    away.minimized = true;
    CHECK((clearScreens({widget(), away, desktop()}, kTwo) == std::vector<bool>{true, true}));
}

TEST(clicks_are_only_taken_on_clear_monitors) {
    const std::vector<Rect> hit{{100, 100, 200, 200}, {-500, 100, -400, 200}, {-50, 300, 50, 400}};
    const auto kept = clipToScreens(hit, kTwo, {false, true});
    CHECK(kept.size() == 2);
    if (kept.size() != 2) return;
    CHECK(kept[0].l == -500 && kept[0].r == -400);
    CHECK(kept[1].l == -50 && kept[1].r == 0);  // cut at the busy monitor's edge
    CHECK(clipToScreens(hit, kTwo, {}).empty());
}

TEST(uncovered_keeps_what_no_window_hides) {
    const Rect whole{0, 0, 100, 100};
    auto area = [](const std::vector<Rect>& parts) {
        float sum = 0;
        for (const Rect& p : parts) sum += (p.r - p.l) * (p.b - p.t);
        return sum;
    };
    CHECK(uncovered(whole, {}).size() == 1);
    CHECK(uncovered(whole, {{100, 0, 200, 100}}).size() == 1);  // only touching
    CHECK(uncovered(whole, {{-10, -10, 110, 110}}).empty());
    CHECK(area(uncovered(whole, {{40, 40, 60, 60}})) == 9600);
    CHECK(area(uncovered(whole, {{-50, 0, 50, 200}})) == 5000);
    CHECK(area(uncovered(whole, {{0, 0, 60, 100}, {40, 0, 100, 50}})) == 2000);  // windows overlapping each other
    for (const Rect& p : uncovered(whole, {{40, 40, 60, 60}, {0, 0, 10, 100}})) {
        CHECK(!isCovered({(p.l + p.r) / 2, (p.t + p.b) / 2}, 0, {{40, 40, 60, 60}, {0, 0, 10, 100}}));
    }
}
