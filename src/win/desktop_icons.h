#pragma once
#include <vector>

#include "core/types.h"

namespace snow {

// Screen rectangles of the desktop icons, asked from the shell. Empty if it cannot answer
// or the icons are turned off. Needs COM initialised on the calling thread.
std::vector<Rect> desktopIconRects();

}  // namespace snow
