#pragma once
#include <map>
#include <vector>

#include "core/types.h"

namespace snow {

// A bit of snow falling off a surface.
struct Clump { Vec2 pos; float size; };

constexpr float kColumnWidth = 4.0f;

// Depths are drawn to a quarter pixel; anything finer cannot be seen.
float outlineDepth(float depth);
// Changes only when the drawn outline of one surface would look different.
uint64_t outlineKey(const Surface& s, const std::vector<float>& columns);

class PileField {
public:
    // Matches piles to the current surfaces; snow that loses its support is added to fallen.
    void sync(const std::vector<Surface>& surfaces, float dt, std::vector<Clump>& fallen);
    // Adds amount of depth if the movement prev->now lands on a visible pile with room left.
    bool deposit(Vec2 prev, Vec2 now, float amount);
    float depthAt(uint64_t id, float x) const;
    // Removes snow within radius of x and returns the removed area.
    float take(uint64_t id, float x, float radius);
    void clearRange(uint64_t id, float from, float to);
    void clear();
    const std::vector<Surface>& surfaces() const { return surfaces_; }
    const std::vector<float>& columns(uint64_t id) const;

private:
    const Surface* find(uint64_t id) const;

    std::vector<Surface> surfaces_;
    std::map<uint64_t, std::vector<float>> depth_;
};

}  // namespace snow
