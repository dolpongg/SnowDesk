#pragma once
#include <windows.h>

namespace snow {

struct SystemState { bool locked = false, suspended = false, onBattery = false, displayOff = false; };

// Starts session and power notifications for the window.
void watchSystem(HWND hwnd, SystemState& state);
// Updates state from a window message.
void handleSystemMessage(UINT message, WPARAM wp, LPARAM lp, SystemState& state);

}  // namespace snow
