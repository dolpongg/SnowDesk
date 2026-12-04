#include "core/pile.h"

#include <algorithm>
#include <cmath>

#include "core/windows_model.h"

namespace snow {
namespace {

constexpr float kDropSpeed = 1200.0f;  // surfaces moving faster than this shed their snow
constexpr float kSlope = 3.0f;         // largest height step between neighbouring columns

size_t columnCount(const Surface& s) {
    return static_cast<size_t>(std::max(0.0f, std::ceil((s.right - s.left) / kColumnWidth)));
}

float centre(const Surface& s, size_t i) { return s.left + (static_cast<float>(i) + 0.5f) * kColumnWidth; }

// How deep column i can get: broad uneven hills, so a full pile is not a straight line.
// Measured from the left end, so the shape moves along with a window.
float depthLimit(const Surface& s, size_t i) {
    const float turn = 6.2832f * (static_cast<float>(i) + 0.5f) * kColumnWidth;
    const float seed = static_cast<float>(s.id % 97);  // each surface gets its own shape
    const float wave = 0.5f * std::sin(turn / 310.0f + seed) + 0.3f * std::sin(turn / 137.0f + seed * 2.1f) +
                       0.2f * std::sin(turn / 67.0f + seed * 3.7f);
    return s.maxDepth * (0.78f + 0.22f * wave);  // 56% to 100% of the deepest
}

// Index of the column holding x, or -1.
int columnAt(const Surface& s, size_t count, float x) {
    if (x < s.left || x >= s.right) return -1;
    const int i = static_cast<int>((x - s.left) / kColumnWidth);
    return i < static_cast<int>(count) ? i : -1;
}

void shed(const Surface& s, const std::vector<float>& columns, std::vector<Clump>& fallen) {
    for (size_t i = 0; i < columns.size(); i += 2) {
        const float d = columns[i];
        if (d > 1.0f) fallen.push_back({{centre(s, i), s.y - d * 0.5f}, std::min(6.0f, 1.5f + d * 0.2f)});
    }
}

}  // namespace

const Surface* PileField::find(uint64_t id) const {
    for (const Surface& s : surfaces_) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

void PileField::sync(const std::vector<Surface>& surfaces, float dt, std::vector<Clump>& fallen) {
    std::map<uint64_t, std::vector<float>> next;
    for (const Surface& now : surfaces) {
        std::vector<float> columns(columnCount(now), 0.0f);
        const Surface* old = find(now.id);
        if (old) {
            const std::vector<float>& before = depth_[now.id];
            // A resize leaves one edge in place; a move shifts both.
            const float dl = now.left - old->left;
            const float dr = now.right - old->right;
            const float dx = std::fabs(dl) < std::fabs(dr) ? dl : dr;
            const float speed = std::hypot(dx, now.y - old->y) / std::max(dt, 1.0f / 120.0f);
            if (speed > kDropSpeed) {
                shed(*old, before, fallen);
            } else {
                for (size_t i = 0; i < columns.size(); ++i) {
                    const int j = columnAt(*old, before.size(), centre(now, i) - dx);
                    if (j >= 0) columns[i] = std::min(before[static_cast<size_t>(j)], now.maxDepth);
                }
            }
        }
        next[now.id] = std::move(columns);
    }
    for (const Surface& old : surfaces_) {
        if (!next.count(old.id)) shed(old, depth_[old.id], fallen);
    }
    depth_ = std::move(next);
    surfaces_ = surfaces;
}

namespace {

// The column the movement prev->now lands on at the top of its pile, or -1.
int landingColumn(const Surface& s, const std::vector<float>& columns, Vec2 prev, Vec2 now) {
    const bool visible = std::any_of(s.visible.begin(), s.visible.end(), [&](const Segment& g) {
        return now.x >= g.l && now.x < g.r;
    });
    if (!visible) return -1;
    const int i = columnAt(s, columns.size(), now.x);
    if (i < 0) return -1;
    const float top = s.y - columns[static_cast<size_t>(i)];
    return prev.y < top && now.y >= top ? i : -1;
}

}  // namespace

bool PileField::touches(Vec2 prev, Vec2 now) const {
    for (const Surface& s : surfaces_) {
        const auto it = depth_.find(s.id);
        if (it == depth_.end()) continue;
        if (landingColumn(s, it->second, prev, now) >= 0) return true;
    }
    return false;
}

bool PileField::deposit(Vec2 prev, Vec2 now, float amount, float cap, bool floorOnly) {
    for (const Surface& s : surfaces_) {
        if (floorOnly && !(s.id & kFloorBit)) continue;
        std::vector<float>& columns = depth_[s.id];
        const int i = landingColumn(s, columns, prev, now);
        if (i < 0) continue;
        float& d = columns[static_cast<size_t>(i)];
        const float limit = depthLimit(s, static_cast<size_t>(i)) * cap;
        if (d >= limit) continue;
        d = std::min(limit, d + amount);
        // Let snow slide sideways so piles stay rounded.
        for (int side : {-1, 1}) {
            const int n = i + side;
            if (n < 0 || n >= static_cast<int>(columns.size())) continue;
            float& other = columns[static_cast<size_t>(n)];
            const float excess = d - other - kSlope;
            if (excess > 0) {
                d -= excess * 0.5f;
                other += excess * 0.5f;
            }
        }
        return true;
    }
    return false;
}

float PileField::depthAt(uint64_t id, float x) const {
    const Surface* s = find(id);
    if (!s) return 0;
    const auto& columns = depth_.at(id);
    const int i = columnAt(*s, columns.size(), x);
    return i < 0 ? 0 : columns[static_cast<size_t>(i)];
}

float PileField::take(uint64_t id, float x, float radius) {
    const Surface* s = find(id);
    if (!s) return 0;
    std::vector<float>& columns = depth_[id];
    float area = 0;
    for (size_t i = 0; i < columns.size(); ++i) {
        if (std::fabs(centre(*s, i) - x) > radius) continue;
        area += columns[i] * kColumnWidth;
        columns[i] = 0;
    }
    return area;
}

void PileField::clearRange(uint64_t id, float from, float to) {
    const Surface* s = find(id);
    if (!s) return;
    std::vector<float>& columns = depth_[id];
    for (size_t i = 0; i < columns.size(); ++i) {
        const float x = centre(*s, i);
        if (x >= from && x < to) columns[i] = 0;
    }
}

void PileField::dry(float amount) {
    for (auto& [id, columns] : depth_) {
        for (float& d : columns) d = std::max(0.0f, d - amount);
    }
}

void PileField::clear() {
    for (auto& [id, columns] : depth_) std::fill(columns.begin(), columns.end(), 0.0f);
}

float outlineDepth(float depth) { return std::round(depth * 4.0f) / 4.0f; }

uint64_t outlineKey(const Surface& s, const std::vector<float>& columns) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&h](int64_t v) { h = (h ^ static_cast<uint64_t>(v)) * 1099511628211ull; };
    auto bits = [&mix](float v) { mix(std::llround(v * 4.0f)); };
    bits(s.left);
    bits(s.right);
    bits(s.y);
    mix(static_cast<int64_t>(s.visible.size()));
    for (const Segment& g : s.visible) {
        bits(g.l);
        bits(g.r);
    }
    mix(static_cast<int64_t>(columns.size()));
    for (float d : columns) bits(outlineDepth(d));
    return h;
}

const std::vector<float>& PileField::columns(uint64_t id) const {
    static const std::vector<float> none;
    const auto it = depth_.find(id);
    return it == depth_.end() ? none : it->second;
}

}  // namespace snow
