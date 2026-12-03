#pragma once
#include <cstdint>
#include <vector>

namespace snow {

struct Vec2 { float x, y; };
struct Rect { float l, t, r, b; };
struct Screen { Rect bounds; Rect work; bool primary; };
struct Segment { float l, r; };
struct Surface { uint64_t id; float left, right, y, maxDepth; std::vector<Segment> visible; };
enum class Amount { Light, Normal, Heavy };

}  // namespace snow
