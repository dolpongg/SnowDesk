#include "win/app.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>

#include "core/frame.h"
#include "core/pacer.h"
#include "core/windows_model.h"
#include "win/desktop_icons.h"
#include "win/festive.h"
#include "win/window_tracker.h"

namespace snow {
namespace {

constexpr wchar_t kClass[] = L"SnowDeskMain";
constexpr UINT_PTR kMenuTimer = 1;
constexpr LONGLONG kSecond100ns = 10'000'000;
constexpr ULONGLONG kSyncMs = 100;
constexpr size_t kMaxClumps = 2000;
constexpr float kGravity = 600.0f;
constexpr ULONGLONG kInputMs = 33;
constexpr float kInputSnap = 8.0f;
constexpr size_t kHitColumns = 4;  // pile columns merged into one clickable strip

constexpr wchar_t kHelp[] =
    L"일하는 중에도 눈은 내리고 쌓여요. 창이 있는 모니터에서는 모든 클릭이 아래 창으로 그대로 전달돼요.\n\n"
    L"창이 하나도 없는 모니터에서는 눈놀이를 할 수 있어요.\n"
    L"  • 쌓인 눈을 누르면 눈덩이가 떠져요\n"
    L"  • 바닥에 대고 길게 굴리면 커져요\n"
    L"  • 큰 눈덩이 위에 작은 눈덩이를 올리면 눈사람이 돼요\n"
    L"  • 빠르게 끌다 놓으면 날아가요\n"
    L"  • 눈사람은 끌어서 옮길 수 있어요. 너무 높이서 놓으면 부서져요\n"
    L"  • 눈사람은 눈덩이를 던져 맞히거나 두 번 클릭해도 부서져요\n"
    L"  • 왼쪽 아래 제설차 그림을 누르면 그 모니터의 눈을 치워요\n\n"
    L"12월 24일과 25일에는 루돌프를 탄 산타 할아버지가 선물을 나눠 주러 다녀요.\n"
    L"1월 1일부터 8일까지는 학이 날고, 눈 사이로 돈이 내리고, 제설차 대신 꼬마들이 눈을 쓸어요.\n\n"
    L"설정과 끝내기는 트레이의 아이콘 메뉴에 있어요.";

// Set by the window event hook, which runs on this same thread.
bool g_windowEvent = false;
// A window came to the front or was restored: play may have just ended.
std::function<void()> g_windowShown;

void CALLBACK onWinEvent(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG object, LONG, DWORD, DWORD) {
    if (!hwnd || object != OBJID_WINDOW || GetAncestor(hwnd, GA_ROOT) != hwnd) return;
    g_windowEvent = true;
    // Do not wait for the next frame, which may be held up by a slow shell.
    if ((event == EVENT_SYSTEM_FOREGROUND || event == EVENT_SYSTEM_MINIMIZEEND) && g_windowShown) g_windowShown();
}

// Whether today is one of the days that the given test knows.
bool today(bool (*special)(int month, int day)) {
    SYSTEMTIME now;
    GetLocalTime(&now);
    return special(now.wMonth, now.wDay);
}

std::filesystem::path iniPath() {
    wchar_t buffer[32768];
    const DWORD n = GetModuleFileNameW(nullptr, buffer, ARRAYSIZE(buffer));
    return std::filesystem::path(std::wstring(buffer, n)).parent_path() / L"snow.ini";
}

// Clickable strips over the snow lying on each surface.
void addPileHits(const PileField& piles, std::vector<Rect>& hit) {
    for (const Surface& s : piles.surfaces()) {
        const std::vector<float>& columns = piles.columns(s.id);
        for (const Segment& g : s.visible) {
            for (size_t i = 0; i < columns.size(); i += kHitColumns) {
                const float l = s.left + static_cast<float>(i) * kColumnWidth;
                const float r = l + static_cast<float>(kHitColumns) * kColumnWidth;
                if (r <= g.l || l >= g.r) continue;
                float depth = 0;
                for (size_t j = i; j < std::min(columns.size(), i + kHitColumns); ++j) {
                    depth = std::max(depth, columns[j]);
                }
                if (depth <= 1.0f) continue;
                // Rounded up in steps so the shape does not change every frame.
                const float top = s.y - std::ceil(depth / 4.0f) * 4.0f - 4.0f;
                hit.push_back({std::max(l, g.l), top, std::min(r, g.r), s.y});
            }
        }
    }
}

}  // namespace

App::~App() {
    if (iconThread_.joinable()) iconThread_.join();
}

int App::run(HINSTANCE instance) {
    settingsPath_ = iniPath();
    settings_ = loadSettings(settingsPath_);
    snowfall_.setAmount(settings_.amount);
    taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.lpszClassName = kClass;
    RegisterClassW(&wc);
    hwnd_ = CreateWindowExW(WS_EX_TOOLWINDOW, kClass, L"SnowDesk", WS_POPUP, 0, 0, 0, 0,
                            nullptr, nullptr, instance, this);
    if (!hwnd_) return 1;
    tray_.add(hwnd_);
    input_.create([this](Vec2 at, Pointer what) { pointer(at, what); });
    if (!settings_.firstRunDone) {
        tray_.balloon(L"SnowDesk", L"작업 표시줄 오른쪽의 아이콘을 누르면 메뉴가 나와요.");
        settings_.firstRunDone = true;
        save();
    }
    watchSystem(hwnd_, system_);
    g_windowShown = [this] {
        if (playing_) setClear(clearScreens(snapshotWindows(), screens_));
    };
    // Out-of-context event hooks: nothing is injected into other processes.
    const std::pair<DWORD, DWORD> events[] = {{EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND},
                                              {EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND},
                                              {EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE},
                                              {EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE}};
    std::vector<HWINEVENTHOOK> hooks;
    for (const auto& [first, last] : events) {
        hooks.push_back(SetWinEventHook(first, last, nullptr, onWinEvent, 0, 0,
                                        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS));
    }

    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                          TIMER_ALL_ACCESS);
    if (!timer) timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    if (!timer) return 1;
    // On a busy PC a thread with this little to do is woken up to 15 ms late, which shows as a hitch.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    QueryPerformanceFrequency(&frequency_);
    QueryPerformanceCounter(&last_);

    MSG msg{};
    bool running = true;
    LARGE_INTEGER due{};
    Pacer pacer;
    auto schedule = [&] {
        const double wait = pacer.wait(seconds(), 1.0 / fps());
        due.QuadPart = -static_cast<LONGLONG>(wait * kSecond100ns);
        SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
    };
    schedule();
    while (running) {
        const DWORD woke = MsgWaitForMultipleObjects(1, &timer, FALSE, INFINITE, QS_ALLINPUT);
        if (woke == WAIT_OBJECT_0) {
            tick();
            schedule();
        }
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) running = false;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    for (HWINEVENTHOOK hook : hooks) {
        if (hook) UnhookWinEvent(hook);
    }
    g_windowShown = nullptr;
    CloseHandle(timer);
    overlays_.clear();
    return 0;
}

void App::rebuild() {
    overlays_.clear();
    graphics_ = std::make_unique<Graphics>();
    screens_ = snapshotScreens();
    snowmen_.keepInside(screens_);
    if (!graphics_->create()) return;
    for (const Screen& s : screens_) {
        auto overlay = std::make_unique<Overlay>();
        if (!overlay->create(s, *graphics_)) {
            overlays_.clear();
            return;
        }
        overlays_.push_back(std::move(overlay));
    }
    dirty_ = false;
    hidden_ = false;
    windowsChanged_ = true;
}

void App::tick() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const float dt = static_cast<float>(now.QuadPart - last_.QuadPart) / static_cast<float>(frequency_.QuadPart);
    last_ = now;

    if (system_.locked || system_.suspended || system_.displayOff) {
        setClear({});
        return;
    }

    const ULONGLONG ms = GetTickCount64();
    if (dirty_) {
        // Retry once a second while the graphics device is unavailable.
        setClear({});
        if (graphics_ && ms - lastRebuild_ < 1000) return;
        lastRebuild_ = ms;
        rebuild();
        if (dirty_) return;
    }
    refreshWindows(ms);
    if (hidden_) return;
    simulate(dt);
    updateInput(ms);
    const bool raise = ms - lastRaise_ >= 1000;
    if (raise) lastRaise_ = ms;
    present(raise);
}

// Bounds of everything drawn besides lying snow, flakes and what flies behind the windows.
// Those show only where the desktop is bare, and such a screen is drawn anyway.
std::vector<Rect> App::drawnThings() const {
    std::vector<Rect> things;
    for (const Snowman& m : snowmen_.all()) {
        if (isBehind(snowmanRect(m), covers_)) continue;
        things.push_back({m.base.x - m.bodyR * 2, m.base.y - m.bodyR * 2 - m.headR * 3, m.base.x + m.bodyR * 2,
                          m.base.y});
    }
    for (const Ball& b : play_.balls()) {
        const Rect box{b.pos.x - b.radius, b.pos.y - b.radius, b.pos.x + b.radius, b.pos.y + b.radius};
        if (!isBehind(box, covers_)) things.push_back(box);
    }
    for (const Plow& plow : plows_) {
        const Vec2 at = plow.pos();
        things.push_back({at.x - 70, at.y - 64, at.x + 70, at.y});
    }
    for (const Clump& c : clumps_) {
        if (isCovered(c.pos, c.size, covers_)) continue;
        things.push_back({c.pos.x - c.size, c.pos.y - c.size, c.pos.x + c.size, c.pos.y + c.size});
    }
    return things;
}

// Draws the monitors that have something to show and takes the others off screen.
void App::present(bool raise) {
    const std::vector<Rect> things = drawnThings();
    for (auto& overlay : overlays_) {
        const Rect& bounds = overlay->bounds();
        const auto screen = std::find_if(screens_.begin(), screens_.end(), [&](const Screen& s) {
            return s.bounds.l == bounds.l && s.bounds.t == bounds.t;
        });
        if (screen != screens_.end() && !screenNeedsDrawing(*screen, covers_, piles_, things)) {
            overlay->setVisible(false);
            continue;
        }
        if (raise && overlay->visible()) overlay->raise();
        // Draw before showing, so an old frame never flashes up.
        if (!overlay->render([&](ID2D1DeviceContext* dc) { draw(dc, overlay->bounds()); })) dirty_ = true;
        overlay->setVisible(true);
    }
}

bool App::newYear() const { return settings_.newYear && today(isNewYearDay); }

int App::fps() const {
    const bool shown = std::any_of(overlays_.begin(), overlays_.end(),
                                   [](const auto& overlay) { return overlay->visible(); });
    const bool resting = system_.locked || system_.suspended || system_.displayOff || hidden_ ||
                         (!overlays_.empty() && !shown);
    const int drawn = static_cast<int>(
        std::count_if(overlays_.begin(), overlays_.end(), [](const auto& overlay) { return overlay->visible(); }));
    // The children walk slowly enough for the usual rate.
    const bool truck = std::any_of(plows_.begin(), plows_.end(), [](const Plow& plow) { return !plow.kids(); });
    return frameRate({resting, system_.onBattery, play_.moving() || snowmen_.moving() || truck, drawn});
}

void App::refreshWindows(ULONGLONG ms) {
    if (g_windowEvent) windowsChanged_ = true;
    g_windowEvent = false;
    if (!windowsChanged_ && ms - lastSync_ < kSyncMs) return;
    const float elapsed = static_cast<float>(ms - lastSync_) / 1000.0f;
    lastSync_ = ms;
    windowsChanged_ = false;

    const auto windows = snapshotWindows();
    const bool hide = shouldHide(windows, screens_, reinterpret_cast<uint64_t>(GetForegroundWindow()));
    if (hide != hidden_) {
        hidden_ = hide;
        // They come back with the next frame once there is something to show.
        if (hide) {
            for (auto& overlay : overlays_) overlay->setVisible(false);
        }
    }
    if (!hide) piles_.sync(buildSurfaces(windows, screens_, settings_.onWindows), elapsed, clumps_);
    covers_ = coverRects(windows, screens_);
    floating_ = floatingRects(windows, screens_);
    setClear(hide ? std::vector<bool>{} : clearScreens(windows, screens_));
}

void App::setClear(std::vector<bool> clear) {
    if (clear == clear_) return;
    // Drop what is in hand if a window opens on the monitor it came from or is over.
    auto lost = [&](size_t i) { return i < clear_.size() && clear_[i] && !(i < clear.size() && clear[i]); };
    const bool drop = lost(grabScreen_) || lost(pointerScreen_);
    clear_ = std::move(clear);
    if (drop) {
        play_.cancel();
        grabScreen_ = pointerScreen_ = SIZE_MAX;
    }
    const bool wasPlaying = playing_;
    setPlay(std::find(clear_.begin(), clear_.end(), true) != clear_.end());
    // Free the busy monitors at once; this asks the shell nothing. When play has only just
    // started the icons are not known yet, so the next frame shapes the input instead.
    if (wasPlaying && playing_) shapeInput(true);
}

size_t App::screenIndex(Vec2 at) const {
    for (size_t i = 0; i < screens_.size(); ++i) {
        const Rect& b = screens_[i].bounds;
        if (at.x >= b.l && at.x < b.r && at.y >= b.t && at.y < b.b) return i;
    }
    return SIZE_MAX;
}

void App::shapeInput(bool urgent) {
    buttons_.clear();
    std::vector<Rect> hit = hit_;
    for (size_t i = 0; i < screens_.size() && i < clear_.size(); ++i) {
        if (!clear_[i]) continue;
        if (const auto at = plowButtonRect(screens_[i], taken_)) {
            buttons_.push_back({i, *at});
            hit.push_back(*at);
        }
    }
    input_.update(playing_, clipToScreens(hit, screens_, clear_), taken_, urgent);
}

void App::setPlay(bool play) {
    if (play == playing_) return;
    playing_ = play;
    lastIcons_ = 0;
    lastInput_ = 0;
    if (!play) {
        // A held snowball drops where it is.
        play_.cancel();
        grabScreen_ = pointerScreen_ = SIZE_MAX;
        buttons_.clear();
        hit_.clear();
        input_.update(false, {}, {});
    }
}

void App::updateInput(ULONGLONG ms) {
    if (!playing_ || ms - lastInput_ < kInputMs) return;
    lastInput_ = ms;
    if (iconThread_.joinable() && iconDone_.load(std::memory_order_acquire)) {
        iconThread_.join();
        icons_ = std::move(iconResult_);
        lastIcons_ = GetTickCount64();
        iconDelay_ = iconQueryDelayMs(iconTook_);
    }
    if (!iconThread_.joinable() && (lastIcons_ == 0 || ms - lastIcons_ >= iconDelay_)) {
        iconDone_.store(false, std::memory_order_relaxed);
        iconThread_ = std::thread([this] {
            const ULONGLONG start = GetTickCount64();
            if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
                iconResult_ = desktopIconRects();
                CoUninitialize();
            } else {
                iconResult_.clear();
            }
            iconTook_ = static_cast<unsigned>(GetTickCount64() - start);
            iconDone_.store(true, std::memory_order_release);
        });
    }
    // Until the first answer arrives nothing is known about the icons, so the shape waits for it.
    if (lastIcons_ == 0) return;
    std::vector<Rect> hit;
    addPileHits(piles_, hit);
    for (const Ball& b : play_.balls()) hit.push_back(ballHitRect(b, screens_));
    for (const Snowman& m : snowmen_.all()) {
        hit.push_back({m.base.x - m.bodyR, m.base.y - m.bodyR * 2 - m.headR * 2.5f, m.base.x + m.bodyR, m.base.y});
    }
    // Coarse steps on the top edge only, so snow creeping up does not reshape the window every
    // time. The other edges stay exact: widening them would take clicks from neighbouring windows.
    for (Rect& r : hit) r.t = snapOut(r, kInputSnap).t;
    // Icons and widgets come first: their clicks are left to them.
    taken_ = icons_;
    taken_.insert(taken_.end(), floating_.begin(), floating_.end());
    // Asking the shell for icons pumps messages, so the state may have changed meanwhile.
    if (!playing_) return;
    hit_ = std::move(hit);
    // Once a snowman or snowball has come to rest, make the click area follow at once instead of waiting.
    const bool moving = snowmen_.moving() || play_.moving();
    const bool settled = thingsMoving_ && !moving;
    thingsMoving_ = moving;
    shapeInput(settled);
}

double App::seconds() const {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart) / static_cast<double>(frequency_.QuadPart);
}

void App::pointer(Vec2 at, Pointer what) {
    if (what == Pointer::Cancel) {
        play_.cancel();
        grabScreen_ = pointerScreen_ = SIZE_MAX;
        return;
    }
    if (!playing_) return;
    if (what == Pointer::Drag) {
        pointerScreen_ = screenIndex(at);
        play_.drag(at, seconds(), &piles_);
    } else if (what == Pointer::Release) {
        play_.release(seconds());
        grabScreen_ = pointerScreen_ = SIZE_MAX;
    } else {
        grabScreen_ = pointerScreen_ = screenIndex(at);
        for (const auto& [screen, button] : buttons_) {
            if (at.x < button.l || at.x >= button.r || at.y < button.t || at.y >= button.b) continue;
            std::vector<Surface> floor;
            for (const Surface& s : piles_.surfaces()) {
                if (s.id == (kFloorBit | screen)) floor.push_back(s);
            }
            sendPlows(plows_, floor, newYear());
            return;
        }
        if (what == Pointer::DoubleClick) {
            play_.doubleClick(at, seconds(), piles_, snowmen_);
        } else {
            play_.press(at, seconds(), piles_, &snowmen_);
        }
    }
}

void App::showHelp() {
    if (helpOpen_) return;
    helpOpen_ = true;
    // The message box runs its own loop, so keep animating with a timer.
    SetTimer(hwnd_, kMenuTimer, 16, nullptr);
    MessageBoxW(nullptr, kHelp, L"SnowDesk 사용법", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
    KillTimer(hwnd_, kMenuTimer);
    helpOpen_ = false;
}

void App::simulate(float dt) {
    snowfall_.step(dt, screens_);
    auto& flakes = snowfall_.flakes();
    for (size_t i = 0; i < flakes.size(); ++i) {
        if (piles_.deposit(flakes[i].prev, flakes[i].pos, flakes[i].size * 1.5f)) snowfall_.respawn(i);
    }

    const float step = std::clamp(dt, 0.0f, 0.1f);
    for (Plow& plow : plows_) {
        plow.step(step, piles_);
        play_.runOver(plow);
    }
    snowmen_.step(step);
    play_.step(step, screens_, &snowmen_);
    clumps_.insert(clumps_.end(), play_.debris().begin(), play_.debris().end());
    play_.debris().clear();
    std::erase_if(plows_, [](const Plow& plow) { return !plow.active(); });
    santa_.step(dt, screens_, settings_.santa && today(isSantaDay));
    const bool festive = newYear();
    cranes_.step(dt, screens_, festive);
    money_.step(dt, screens_, festive && !paused_);
    for (Clump& c : clumps_) {
        c.pos.y += (140.0f + c.size * 40.0f) * step + kGravity * step * step;
        c.size -= step * 1.2f;
    }
    std::erase_if(clumps_, [](const Clump& c) { return c.size <= 0.5f; });
    if (clumps_.size() > kMaxClumps) {
        clumps_.erase(clumps_.begin(), clumps_.end() - static_cast<ptrdiff_t>(kMaxClumps));
    }
}

void App::draw(ID2D1DeviceContext* dc, const Rect& view) {
    // Falling snow also stays off widgets.
    std::vector<Rect> shade = covers_;
    shade.insert(shade.end(), floating_.begin(), floating_.end());
    drawCranes(dc, cranes_, view, shade);
    drawSanta(dc, santa_, view, shade);
    drawPiles(*graphics_, dc, piles_, view);
    drawSnowmen(dc, snowmen_.all(), covers_);
    drawBalls(dc, play_.balls(), covers_);
    for (const Plow& plow : plows_) {
        if (plow.kids()) {
            drawSweepers(dc, plow.pos());
        } else {
            drawPlow(dc, plow.pos());
        }
    }
    // Nothing falls on through a taskbar whose floor line a maximized window has hidden.
    const std::vector<Rect> shut = hiddenFloorStrips(piles_, screens_);
    shade.insert(shade.end(), shut.begin(), shut.end());
    drawClumps(dc, clumps_, shade);
    drawMoney(dc, money_, view, shade);
    drawFlakes(*graphics_, dc, snowfall_.flakes(), view, shade);
    drawGifts(dc, santa_, view, shade);
    for (const auto& [screen, button] : buttons_) drawPlowButton(dc, button, newYear());
}

void App::save() { saveSettings(settingsPath_, settings_); }

void App::command(Command c) {
    switch (c) {
        case Command::TogglePause:
            paused_ = !paused_;
            snowfall_.setPaused(paused_);
            break;
        case Command::AmountLight:
        case Command::AmountNormal:
        case Command::AmountHeavy:
            settings_.amount = c == Command::AmountLight ? Amount::Light
                             : c == Command::AmountHeavy ? Amount::Heavy : Amount::Normal;
            snowfall_.setAmount(settings_.amount);
            save();
            break;
        case Command::ToggleOnWindows:
            settings_.onWindows = !settings_.onWindows;
            windowsChanged_ = true;
            save();
            break;
        case Command::MakeSnowman0:
        case Command::MakeSnowman1:
        case Command::MakeSnowman2:
        case Command::MakeSnowman3:
        case Command::MakeSnowman4: {
            if (screens_.empty()) break;
            // On the monitor where the menu was used.
            POINT cursor{};
            GetCursorPos(&cursor);
            const Screen* at = &screens_.front();
            for (const Screen& s : screens_) {
                if (cursor.x >= s.bounds.l && cursor.x < s.bounds.r && cursor.y >= s.bounds.t &&
                    cursor.y < s.bounds.b) {
                    at = &s;
                }
            }
            snowmen_.make(static_cast<int>(c) - static_cast<int>(Command::MakeSnowman0), *at);
            break;
        }
        case Command::CallPlow:
            sendPlows(plows_, piles_.surfaces(), newYear());
            break;
        case Command::ClearSnow:
            piles_.clear();
            play_.clear();
            break;
        case Command::ClearSnowmen:
            snowmen_.clear();
            break;
        case Command::ToggleSanta:
            // Turned on again, he sets off within seconds.
            settings_.santa = !settings_.santa;
            santa_.clear();
            save();
            break;
        case Command::ToggleNewYear:
            settings_.newYear = !settings_.newYear;
            cranes_.clear();
            money_.clear();
            save();
            break;
        case Command::Help:
            showHelp();
            break;
        case Command::Quit:
            save();
            DestroyWindow(hwnd_);
            break;
        default:
            break;
    }
}

LRESULT CALLBACK App::proc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lp);
        auto* app = static_cast<App*>(create->lpCreateParams);
        app->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    }
    auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    return app ? app->handle(message, wp, lp) : DefWindowProcW(hwnd, message, wp, lp);
}

LRESULT App::handle(UINT message, WPARAM wp, LPARAM lp) {
    if (message == taskbarCreated_ && taskbarCreated_ != 0) {
        tray_.add(hwnd_);
        dirty_ = true;
        return 0;
    }
    handleSystemMessage(message, wp, lp, system_);
    switch (message) {
        case kTrayMessage:
            if (LOWORD(lp) == WM_RBUTTONUP || LOWORD(lp) == WM_LBUTTONUP) {
                tray_.showMenu({paused_, settings_, today(isSantaDay), today(isNewYearDay)});
            }
            return 0;
        case WM_COMMAND:
            if (LOWORD(wp) >= kCommandBase) command(static_cast<Command>(LOWORD(wp) - kCommandBase));
            return 0;
        // The menu runs its own message loop, so keep animating with a timer.
        case WM_ENTERMENULOOP:
            SetTimer(hwnd_, kMenuTimer, 16, nullptr);
            return 0;
        case WM_EXITMENULOOP:
            KillTimer(hwnd_, kMenuTimer);
            return 0;
        case WM_TIMER:
            if (wp == kMenuTimer) tick();
            return 0;
        case WM_DISPLAYCHANGE:
            dirty_ = true;
            return 0;
        case WM_SETTINGCHANGE:
            if (wp == SPI_SETWORKAREA) {
                screens_ = snapshotScreens();
                snowmen_.keepInside(screens_);
                windowsChanged_ = true;
            }
            return 0;
        case WM_ENDSESSION:
            if (wp) save();
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd_, message, wp, lp);
    }
}

}  // namespace snow
