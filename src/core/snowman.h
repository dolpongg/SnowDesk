#pragma once
#include <vector>

#include "core/pile.h"

namespace snow {

struct Ball;

enum class Pose { Breathe, Wave, Dance };

constexpr int kSnowmanKinds = 5;

struct Snowman {
    int id;
    int kind;
    Vec2 base;  // bottom centre, standing on the floor
    float bodyR, headR, age;
    Pose pose;
    bool held = false, falling = false;
    float speed = 0;       // downward speed while falling
    float dropHeight = 0;  // how high above the floor it was let go
    // How many of arms, eyes, nose and hat have appeared (0-4).
    int parts() const;
};

// The room a snowman takes, hat included.
Rect snowmanRect(const Snowman& m);

class Snowmen {
public:
    void add(int kind, Vec2 base, float bodyR, float headR);
    // Turns a head ball placed on a big enough body ball into a snowman.
    bool tryStack(const Ball& top, const Ball& bottom, float room = 1e9f);
    // Builds a ready-sized snowman somewhere on the screen's floor.
    void make(int kind, const Screen& screen);
    void step(float dt);
    // Keeps everyone standing on a floor after the monitors change.
    void keepInside(const std::vector<Screen>& screens);
    void clear() { all_.clear(); }
    // Picks up the front snowman at the point. False if there is none.
    bool grab(Vec2 at);
    // Moves the held snowman along with the pointer, once it has been dragged a little.
    void carry(Vec2 at, const std::vector<Screen>& screens);
    // Lets go: it falls to the floor below, and breaks if that is too far.
    void release(const std::vector<Screen>& screens);
    // Puts the held snowman straight on the floor, unharmed.
    void putDown(const std::vector<Screen>& screens);
    void fall(float dt, const std::vector<Screen>& screens, std::vector<Clump>& debris);
    // One is held or falling.
    bool moving() const;
    // Crumbles the front snowman within reach of the point into debris. False if there is none.
    bool knockDown(Vec2 at, float reach, std::vector<Clump>& debris);
    const std::vector<Snowman>& all() const { return all_; }

private:
    int hit(Vec2 at, float reach) const;  // index of the front snowman there, or -1

    Snowman* held();

    std::vector<Snowman> all_;
    Vec2 grip_{};          // where it was picked up
    Vec2 offset_{};        // from the pointer to its base
    bool dragged_ = false;  // moved far enough to count
    int nextId_ = 1;
    int nextKind_ = 0;
};

}  // namespace snow
