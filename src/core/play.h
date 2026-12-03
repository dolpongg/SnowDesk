#pragma once
#include <deque>
#include <utility>
#include <vector>

#include "core/pile.h"
#include "core/plow.h"
#include "core/snowman.h"

namespace snow {

struct Ball {
    int id;
    Vec2 pos, vel;
    float radius;
    bool held;
    bool thrown = false;  // only a thrown ball can shatter
};

// Where a ball takes clicks: around it, but never below the floor, so the taskbar stays free.
Rect ballHitRect(const Ball& ball, const std::vector<Screen>& screens);

// Snowballs the user scoops, rolls and throws.
class PlayWorld {
public:
    // Picks up the ball under at, or scoops a new one from piled snow. False if neither is there.
    // With no ball there, a snowman under the pointer is picked up instead.
    bool press(Vec2 at, double t, PileField& piles, Snowmen* snowmen = nullptr);
    // Knocks down the snowman clicked twice; anywhere else it works like press.
    void doubleClick(Vec2 at, double t, PileField& piles, Snowmen& snowmen);
    // Pass piles so a ball rolled along the floor picks up the snow on its way.
    void drag(Vec2 at, double t, PileField* piles = nullptr);
    // Lets go; a quick enough drag throws the ball.
    void release(double t);
    // Drops the held ball where it is.
    void cancel();
    void clear();
    // Breaks the balls a snow plow drives into; the held one is safe.
    void runOver(const Plow& plow);
    // Pass snowmen to let a ball placed on another become one, and thrown balls knock them down.
    void step(float dt, const std::vector<Screen>& screens, Snowmen* snowmen = nullptr);
    const std::vector<Ball>& balls() const { return balls_; }
    // A ball is held, flying or still rolling.
    bool moving() const;
    // Pieces of shattered balls, for the caller to take.
    std::vector<Clump>& debris() { return debris_; }

private:
    Ball* held();
    Ball* ballAt(Vec2 at);  // the front ball there, or null
    void shatter(const Ball& ball);
    void moveHeld(Ball& ball, Vec2 at, PileField* piles);
    bool advance(Ball& ball, float h);  // false when the ball shatters
    void stack(Snowmen& snowmen);

    std::vector<Ball> balls_;
    std::vector<Clump> debris_;
    std::vector<Screen> screens_;
    Snowmen* carrying_ = nullptr;  // set while a snowman is being moved
    std::deque<std::pair<double, Vec2>> trail_;  // recent pointer positions
    bool onFloor_ = false;                       // the held ball is touching the floor
    Vec2 grab_{};                                // from the pointer to the held ball's centre
    int nextId_ = 1;
};

}  // namespace snow
