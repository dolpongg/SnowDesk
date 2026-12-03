#include "test.h"

TEST(harness_runs) { volatile int one = 1; CHECK(one + one == 2); }

int main() {
    int passed = 0, failed = 0;
    for (const auto& c : testing::cases()) {
        const int before = testing::failures();
        c.fn();
        if (testing::failures() == before) {
            ++passed;
        } else {
            ++failed;
            std::printf("FAIL %s\n", c.name);
        }
    }
    std::printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
