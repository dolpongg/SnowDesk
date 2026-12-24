#pragma once
#include <windows.h>

#include "core/settings.h"

namespace snow {

enum class Command {
    TogglePause, AmountLight, AmountNormal, AmountHeavy, ToggleOnWindows,
    MakeSnowman0, MakeSnowman1, MakeSnowman2, MakeSnowman3, MakeSnowman4,
    CallPlow, ClearSnow, ClearSnowmen, ToggleSanta, ToggleNewYear, Help, Quit
};

constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kCommandBase = 100;

struct MenuState { bool paused; Settings settings; bool santaDay = false, newYearDay = false; };

class Tray {
public:
    ~Tray();
    // Safe to call again after Explorer restarts.
    bool add(HWND owner);
    void showMenu(const MenuState& state);
    void balloon(const wchar_t* title, const wchar_t* text);

private:
    HWND owner_ = nullptr;
};

}  // namespace snow
