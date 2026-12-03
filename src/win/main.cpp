#include <windows.h>
#include <objbase.h>

#include "win/app.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\SnowDesk.SingleInstance");
    if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    snow::App app;
    const int result = app.run(instance);
    CoUninitialize();
    CloseHandle(mutex);
    return result;
}
