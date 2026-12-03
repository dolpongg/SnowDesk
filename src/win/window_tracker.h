#pragma once
#include <vector>

#include "core/types.h"
#include "core/windows_model.h"

namespace snow {

std::vector<Screen> snapshotScreens();
// Top-level windows in z-order, topmost first.
std::vector<WinInfo> snapshotWindows();

}  // namespace snow
