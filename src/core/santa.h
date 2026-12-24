#pragma once
#include <vector>

#include "core/flyover.h"
#include "core/types.h"

namespace snow {

// He only comes on Christmas Eve and Christmas Day.
bool isSantaDay(int month, int day);

struct Gift {
    Vec2 pos;  // bottom centre of the box
    int kind;  // picks the colours
    float landed = -1;  // seconds on the floor, negative while still falling
    // 1 until it starts to vanish, then down to 0.
    float scale() const;
};

// Santa rides Rudolph across all the monitors now and then, dropping presents on the way.
class Santa {
public:
    // Pass due = false on other days: he finishes his round but starts no new one.
    void step(float dt, const std::vector<Screen>& screens, bool due);
    void clear() { *this = Santa{}; }
    bool flying() const { return path_.flying; }
    Vec2 pos() const;                                // the middle of Rudolph
    float facing() const { return path_.facing; }         // 1 to the right, -1 to the left
    float time() const { return path_.time; }             // seconds into this round, for the gallop
    const std::vector<Gift>& gifts() const { return gifts_; }

private:
    Flyover path_;
    float wait_ = 5;      // seconds until the next round
    float nextGift_ = 0;  // seconds until the next present
    int dropped_ = 0;
    std::vector<Gift> gifts_;
};

// The room they take.
Rect santaRect(Vec2 at);
Rect giftRect(const Gift& gift);

}  // namespace snow
