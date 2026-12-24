#pragma once
#include <optional>
#include <vector>

#include "core/pile.h"

namespace snow {

// Snow plow that drives across a floor surface from left to right,
// or in the new year two children who walk along it with brooms.
class Plow {
public:
    void start(const Surface& floor, bool kids = false);
    bool kids() const { return kids_; }
    bool active() const { return active_; }
    Vec2 pos() const { return pos_; }
    uint64_t floor() const { return floor_; }
    void step(float dt, PileField& piles);
    // Whether the truck is on something round lying on the floor it clears.
    bool touches(Vec2 centre, float radius) const;

private:
    bool active_ = false;
    bool kids_ = false;
    uint64_t floor_ = 0;
    Vec2 pos_{};
    float left_ = 0, right_ = 0;  // ends of that floor
};

// One running plow for every floor surface, so each monitor gets cleared.
std::vector<Plow> startPlows(const std::vector<Surface>& surfaces, bool kids = false);

// Starts plows on the given floors, skipping floors that already have one running.
void sendPlows(std::vector<Plow>& running, const std::vector<Surface>& surfaces, bool kids = false);

// Where the desktop plow button goes on a screen: bottom left, sliding right past
// desktop icons. Empty when the whole row is taken.
std::optional<Rect> plowButtonRect(const Screen& screen, const std::vector<Rect>& icons);

}  // namespace snow
