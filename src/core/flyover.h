#pragma once
#include <vector>

#include "core/types.h"

namespace snow {

// Something that flies across all the monitors, from one end to the other and next time back.
struct Flyover {
    bool flying = false;
    Vec2 at{};
    float facing = 1;  // 1 to the right, -1 to the left
    float time = 0;    // seconds into this crossing
    int rounds = 0;    // crossings finished

    // height is how far down each screen it flies (0 to 1); it starts and ends margin beyond the edge.
    void start(const std::vector<Screen>& screens, float height, float margin);
    void step(float dt, const std::vector<Screen>& screens, float speed, float height, float margin);
    // The monitor it is over, or null. Where monitors are stacked they are taken in turn.
    const Screen* below(const std::vector<Screen>& screens) const;
};

}  // namespace snow
