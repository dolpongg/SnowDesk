#include "win/tray.h"

#include <shellapi.h>
#include <strsafe.h>

namespace snow {
namespace {

NOTIFYICONDATAW iconData(HWND owner) {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof data;
    data.hWnd = owner;
    data.uID = 1;
    return data;
}

void item(HMENU menu, Command c, const wchar_t* text, bool enabled = true, bool checked = false) {
    UINT flags = MF_STRING;
    if (!enabled) flags |= MF_GRAYED;
    if (checked) flags |= MF_CHECKED;
    AppendMenuW(menu, flags, kCommandBase + static_cast<UINT>(c), text);
}

void separator(HMENU menu) { AppendMenuW(menu, MF_SEPARATOR, 0, nullptr); }

}  // namespace

Tray::~Tray() {
    if (!owner_) return;
    auto data = iconData(owner_);
    Shell_NotifyIconW(NIM_DELETE, &data);
}

bool Tray::add(HWND owner) {
    owner_ = owner;
    auto data = iconData(owner);
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = kTrayMessage;
    data.hIcon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED));
    if (!data.hIcon) data.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    StringCchCopyW(data.szTip, ARRAYSIZE(data.szTip), L"SnowDesk");
    return Shell_NotifyIconW(NIM_ADD, &data) != FALSE;
}

void Tray::balloon(const wchar_t* title, const wchar_t* text) {
    auto data = iconData(owner_);
    data.uFlags = NIF_INFO;
    data.dwInfoFlags = NIIF_INFO;
    StringCchCopyW(data.szInfoTitle, ARRAYSIZE(data.szInfoTitle), title);
    StringCchCopyW(data.szInfo, ARRAYSIZE(data.szInfo), text);
    Shell_NotifyIconW(NIM_MODIFY, &data);
}

void Tray::showMenu(const MenuState& state) {
    HMENU menu = CreatePopupMenu();
    HMENU amount = CreatePopupMenu();
    HMENU snowmen = CreatePopupMenu();

    const Amount a = state.settings.amount;
    item(amount, Command::AmountLight, L"조금", true, a == Amount::Light);
    item(amount, Command::AmountNormal, L"보통", true, a == Amount::Normal);
    item(amount, Command::AmountHeavy, L"펑펑", true, a == Amount::Heavy);

    const wchar_t* kinds[] = {L"빨간 모자", L"초록 목도리", L"양동이 모자", L"파란 털모자", L"신사 모자"};
    for (int i = 0; i < 5; ++i) {
        item(snowmen, static_cast<Command>(static_cast<int>(Command::MakeSnowman0) + i), kinds[i]);
    }

    item(menu, Command::TogglePause, state.paused ? L"다시 내리기" : L"눈 멈추기");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(amount), L"눈 양");
    item(menu, Command::ToggleOnWindows, L"창 위에도 쌓기", true, state.settings.onWindows);
    separator(menu);
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(snowmen), L"눈사람 만들기");
    item(menu, Command::CallPlow, state.newYearDay && state.settings.newYear ? L"눈 쓰는 꼬마들 부르기" : L"제설차 부르기");
    item(menu, Command::ClearSnow, L"쌓인 눈 치우기");
    item(menu, Command::ClearSnowmen, L"눈사람 모두 치우기");
    if (state.santaDay) {
        separator(menu);
        item(menu, Command::ToggleSanta, L"산타 할아버지 보기", true, state.settings.santa);
    }
    if (state.newYearDay) {
        separator(menu);
        item(menu, Command::ToggleNewYear, L"새해 장식 보기", true, state.settings.newYear);
    }
    separator(menu);
    item(menu, Command::Help, L"사용법");
    item(menu, Command::Quit, L"끝내기");

    POINT at;
    GetCursorPos(&at);
    SetForegroundWindow(owner_);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, at.x, at.y, 0, owner_, nullptr);
    PostMessageW(owner_, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

}  // namespace snow
