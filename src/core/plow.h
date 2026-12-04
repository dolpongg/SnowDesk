#pragma once
#include <optional>
#include <vector>

#include "core/pile.h"

namespace snow {

// Snow plow that drives across a floor surface from left to right.
class Plow {
public:
    void start(const Surface& floor);
    bool active() const { return active_; }
    Vec2 pos() const { return pos_; }
    uint64_t floor() const { return floor_; }
    void step(float dt, PileField& piles);
    // Whether the truck is on something round lying on the floor it clears.
    bool touches(Vec2 centre, float radius) const;

private:
    bool active_ = false;
    uint64_t floor_ = 0;
    Vec2 pos_{};
    float left_ = 0, right_ = 0;  // ends of that floor
};

// Whether a plow is running on that floor.
bool plowOn(const std::vector<Plow>& plows, uint64_t floor);

// One running plow for every floor surface, so each monitor gets cleared.
std::vector<Plow> startPlows(const std::vector<Surface>& surfaces);

// Starts plows on the given floors, skipping floors that already have one running.
void sendPlows(std::vector<Plow>& running, const std::vector<Surface>& surfaces);

// Where the desktop plow button goes on a screen: bottom left, sliding right past
// desktop icons. Empty when the whole row is taken.
std::optional<Rect> plowButtonRect(const Screen& screen, const std::vector<Rect>& icons);

}  // namespace snow
