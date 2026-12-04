#pragma once
#include <windows.h>

#include "core/settings.h"

namespace snow {

enum class Command {
    TogglePause, AmountLight, AmountNormal, AmountHeavy, ToggleOnWindows,
    SeasonAuto, SeasonWinter, SeasonSpring, SeasonSummer, SeasonAutumn,
    MakeSnowman0, MakeSnowman1, MakeSnowman2, MakeSnowman3, MakeSnowman4,
    CallPlow, ClearSnowmen, Help, Quit
};

constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kCommandBase = 100;

struct MenuState { bool paused; Settings settings; Season season; };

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
