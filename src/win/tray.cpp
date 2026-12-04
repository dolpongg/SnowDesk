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
    HMENU seasons = CreatePopupMenu();

    const Amount a = state.settings.amount;
    item(amount, Command::AmountLight, L"조금", true, a == Amount::Light);
    item(amount, Command::AmountNormal, L"보통", true, a == Amount::Normal);
    item(amount, Command::AmountHeavy, L"펑펑", true, a == Amount::Heavy);

    const SeasonMode seasonMode = state.settings.season;
    item(seasons, Command::SeasonAuto, L"자동 (날짜에 맞춰)", true, seasonMode == SeasonMode::Auto);
    item(seasons, Command::SeasonSpring, L"봄 (꽃잎)", true, seasonMode == SeasonMode::Spring);
    item(seasons, Command::SeasonSummer, L"여름 (비)", true, seasonMode == SeasonMode::Summer);
    item(seasons, Command::SeasonAutumn, L"가을 (은행잎)", true, seasonMode == SeasonMode::Autumn);
    item(seasons, Command::SeasonWinter, L"겨울 (눈)", true, seasonMode == SeasonMode::Winter);

    const bool winter = state.season == Season::Winter;
    const bool autumn = state.season == Season::Autumn;
    const wchar_t* kinds[] = {L"빨간 모자", L"초록 목도리", L"양동이 모자", L"파란 털모자", L"신사 모자"};
    const wchar_t* crows[] = {L"밀짚모자", L"빨간 두건", L"체크 셔츠", L"파란 모자", L"호박 머리"};
    for (int i = 0; i < 5; ++i) {
        item(snowmen, static_cast<Command>(static_cast<int>(Command::MakeSnowman0) + i), autumn ? crows[i] : kinds[i]);
    }

    // What falls gives the names: snow, petals, rain or ginkgo leaves.
    const wchar_t* stop = L"눈 멈추기";
    const wchar_t* howMuch = L"눈 양";
    switch (state.season) {
        case Season::Spring: stop = L"꽃잎 멈추기"; howMuch = L"꽃잎 양"; break;
        case Season::Summer: stop = L"비 멈추기"; howMuch = L"비 양"; break;
        case Season::Autumn: stop = L"은행잎 멈추기"; howMuch = L"은행잎 양"; break;
        default: break;
    }
    item(menu, Command::TogglePause, state.paused ? L"다시 내리기" : stop);
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(amount), howMuch);
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(seasons), L"계절");
    item(menu, Command::ToggleOnWindows, L"창 위에도 쌓기", true, state.settings.onWindows);
    separator(menu);
    if (winter || autumn) {
        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(snowmen), autumn ? L"허수아비 만들기" : L"눈사람 만들기");
    } else {
        DestroyMenu(snowmen);
    }
    if (winter) item(menu, Command::CallPlow, L"제설차 부르기");
    if (winter || autumn) item(menu, Command::ClearSnowmen, autumn ? L"허수아비 모두 치우기" : L"눈사람 모두 치우기");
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
