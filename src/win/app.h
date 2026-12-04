#pragma once
#include <windows.h>

#include <atomic>
#include <filesystem>
#include <memory>
#include <thread>
#include <vector>

#include "core/bear.h"
#include "core/pile.h"
#include "core/play.h"
#include "core/plow.h"
#include "core/settings.h"
#include "core/snowfall.h"
#include "core/snowman.h"
#include "win/input_surface.h"
#include "win/overlay.h"
#include "win/system_state.h"
#include "win/tray.h"

namespace snow {

class App {
public:
    ~App();
    int run(HINSTANCE instance);

private:
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    LRESULT handle(UINT message, WPARAM wp, LPARAM lp);
    void command(Command c);
    void rebuild();
    void tick();
    void save();
    void refreshWindows(ULONGLONG ms);
    void simulate(float dt);
    // Picks the season from the setting (and today's month when automatic).
    void applySeason();
    // Everything a season left behind goes when the next one starts.
    void clearSeasonThings();
    void draw(ID2D1DeviceContext* dc, const Rect& view);
    void present(bool raise);
    std::vector<Rect> drawnThings() const;
    int fps() const;
    void setClear(std::vector<bool> clear);
    void setPlay(bool play);
    void shapeInput(bool urgent = false);
    size_t screenIndex(Vec2 at) const;
    void updateInput(ULONGLONG ms);
    void pointer(Vec2 at, Pointer what);
    void showHelp();
    void requestPlows(const std::vector<Surface>& floors);
    void startWaitingPlows();
    double seconds() const;

    HWND hwnd_ = nullptr;
    UINT taskbarCreated_ = 0;
    std::filesystem::path settingsPath_;
    Settings settings_;
    bool paused_ = false;
    bool dirty_ = true;  // overlays need to be (re)built
    ULONGLONG lastRebuild_ = 0;
    ULONGLONG lastRaise_ = 0;
    LARGE_INTEGER last_{}, frequency_{};
    std::vector<Screen> screens_;
    std::unique_ptr<Graphics> graphics_;
    std::vector<std::unique_ptr<Overlay>> overlays_;
    Snowfall snowfall_;
    Tray tray_;
    PileField piles_;
    PileField noPiles_;  // stands in for piles_ where only snow may be picked up
    std::vector<Clump> clumps_;
    std::vector<Plow> plows_;
    std::vector<Bear> bears_;
    std::vector<uint64_t> waitingPlows_;  // floors where a plow waits for the bear to finish
    float bearTimer_ = 0;
    Season season_ = Season::Winter;  // what falls now; the plow only works in winter
    float seasonTimer_ = 0;  // seconds since the date was last looked at
    SystemState system_;
    bool windowsChanged_ = true;
    bool hidden_ = false;
    ULONGLONG lastSync_ = 0;
    PlayWorld play_;
    Snowmen snowmen_;
    InputSurface input_;
    bool playing_ = false;        // some monitor has no windows, so its snow can be touched
    std::vector<bool> clear_;     // which monitors those are
    std::vector<Rect> hit_, taken_;  // clickable areas on all monitors, and those left to others
    size_t grabScreen_ = SIZE_MAX, pointerScreen_ = SIZE_MAX;  // of the thing in hand
    bool helpOpen_ = false;
    std::vector<Rect> icons_;
    std::vector<Rect> covers_;    // windows that falling snow stays out of
    std::vector<Rect> floating_;  // desktop widgets
    std::vector<std::pair<size_t, Rect>> buttons_;  // plow button per screen index
    // Asking the shell for the icons takes tens of milliseconds, so it is done on a thread of its own
    // (an apartment thread: the shell does not answer a free-threaded caller) and picked up later.
    std::thread iconThread_;
    std::atomic<bool> iconDone_{false};
    std::vector<Rect> iconResult_;
    unsigned iconTook_ = 0;
    ULONGLONG lastIcons_ = 0;
    unsigned iconDelay_ = 1000;
    ULONGLONG lastInput_ = 0;
    bool snowmenMoving_ = false;  // for noticing the moment one comes to rest
};

}  // namespace snow
