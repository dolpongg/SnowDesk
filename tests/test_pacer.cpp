#include "core/pacer.h"
#include "test.h"

using namespace snow;

constexpr double kFrame = 1.0 / 60;

TEST(pacer_subtracts_the_time_spent_drawing) {
    Pacer p;
    CHECK_NEAR(p.wait(10.0, kFrame), kFrame, 1e-9);
    // Woke on time, then spent 3 ms working.
    CHECK_NEAR(p.wait(10.0 + kFrame + 0.003, kFrame), kFrame - 0.003, 1e-9);
}

TEST(pacer_holds_sixty_frames_with_slow_frames) {
    Pacer p;
    double now = 0;
    for (int i = 0; i < 600; ++i) now += p.wait(now, kFrame) + 0.004;  // each frame costs 4 ms
    CHECK_NEAR(now, 10.0, 0.05);
}

TEST(pacer_does_not_burst_after_a_stall) {
    Pacer p;
    p.wait(0, kFrame);
    CHECK_NEAR(p.wait(5.0, kFrame), kFrame, 1e-9);
    CHECK_NEAR(p.wait(5.0 + kFrame, kFrame), kFrame, 1e-9);
}

TEST(pacer_always_waits_a_little) {
    Pacer p;
    p.wait(0, kFrame);
    CHECK(p.wait(kFrame * 2.5, kFrame) >= 0.001);
}
