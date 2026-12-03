#include "win/system_state.h"

#include <wtsapi32.h>

namespace snow {
namespace {

bool onBattery() {
    SYSTEM_POWER_STATUS status{};
    return GetSystemPowerStatus(&status) && status.ACLineStatus == 0;
}

}  // namespace

void watchSystem(HWND hwnd, SystemState& state) {
    WTSRegisterSessionNotification(hwnd, NOTIFY_FOR_THIS_SESSION);
    state.onBattery = onBattery();
    // Windows sends the current state right away, then again on every change.
    RegisterPowerSettingNotification(hwnd, &GUID_CONSOLE_DISPLAY_STATE, DEVICE_NOTIFY_WINDOW_HANDLE);
}

void handleSystemMessage(UINT message, WPARAM wp, LPARAM lp, SystemState& state) {
    if (message == WM_WTSSESSION_CHANGE) {
        if (wp == WTS_SESSION_LOCK) state.locked = true;
        if (wp == WTS_SESSION_UNLOCK) state.locked = false;
    } else if (message == WM_POWERBROADCAST) {
        if (wp == PBT_APMSUSPEND) state.suspended = true;
        if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND) state.suspended = false;
        if (wp == PBT_APMPOWERSTATUSCHANGE) state.onBattery = onBattery();
        if (wp == PBT_POWERSETTINGCHANGE) {
            const auto* setting = reinterpret_cast<const POWERBROADCAST_SETTING*>(lp);
            if (IsEqualGUID(setting->PowerSetting, GUID_CONSOLE_DISPLAY_STATE) && setting->DataLength >= 1) {
                state.displayOff = setting->Data[0] == 0;  // 0 off, 1 on, 2 dimmed
            }
        }
    }
}

}  // namespace snow
