// Records the pictures for the manual: staged desktops drawn with the app's own simulation and
// drawing code, rendered into memory. Nothing is shown on screen or read from it.
// Usage: studio <output folder>   writes <name>.raw files of concatenated BGRA frames.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "core/windows_model.h"
#include "win/renderer.h"

using namespace snow;

namespace {

constexpr int kWidth = 640;
constexpr int kHeight = 360;
constexpr float kFloor = 320;
constexpr float kDt = 1.0f / 30;

const std::vector<Screen> kScreens{{{0, 0, kWidth, kHeight}, {0, 0, kWidth, kFloor}, true}};
// Kept above the bottom left corner, where the plow button goes.
const std::vector<Rect> kIcons{{12, 10, 76, 74}, {12, 80, 76, 144}, {12, 150, 76, 214}};

Graphics g_graphics;
ComPtr<ID2D1DeviceContext> g_dc;
ComPtr<ID2D1Bitmap1> g_target, g_staging;
std::filesystem::path g_folder;

ComPtr<ID2D1Bitmap1> bitmap(D2D1_BITMAP_OPTIONS options) {
    ComPtr<ID2D1Bitmap1> out;
    const auto props = D2D1::BitmapProperties1(
        options, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
    g_dc->CreateBitmap(D2D1::SizeU(kWidth, kHeight), nullptr, 0, props, &out);
    return out;
}

void fill(const Rect& r, UINT32 color, float radius = 0, float alpha = 1) {
    ComPtr<ID2D1SolidColorBrush> brush;
    g_dc->CreateSolidColorBrush(D2D1::ColorF(color, alpha), &brush);
    g_dc->FillRoundedRectangle(D2D1::RoundedRect({r.l, r.t, r.r, r.b}, radius, radius), brush.Get());
}

void drawWallpaper() {
    // Flat bands keep the animation files small.
    const UINT32 sky[] = {0x1B2A4A, 0x20325A, 0x263B69, 0x2D4578, 0x355087, 0x3E5B95};
    for (int i = 0; i < 6; ++i) fill({0, i * 54.0f, kWidth, (i + 1) * 54.0f}, sky[i]);
    for (const Rect& icon : kIcons) {
        fill({icon.l + 14, icon.t + 6, icon.r - 14, icon.t + 42}, 0xF2C14E, 6);
        fill({icon.l + 10, icon.t + 49, icon.r - 10, icon.t + 55}, 0xDCE6F5, 3, 0.8f);
    }
    fill({0, kFloor, kWidth, kHeight}, 0x14181F);
    for (int i = 0; i < 6; ++i) {
        const float x = 226.0f + i * 34.0f;
        fill({x, kFloor + 8, x + 24, kFloor + 32}, i == 0 ? 0x3B82F6 : 0x4B5563, 5);
    }
}

void drawWindow(const Rect& r) {
    fill({r.l + 4, r.t + 6, r.r + 4, r.b + 6}, 0x000000, 8, 0.25f);
    fill(r, 0xF4F6FA, 8);
    fill({r.l, r.t, r.r, r.t + 26}, 0xDDE3EE, 8);
    for (int i = 0; i < 3; ++i) fill({r.r - 54.0f + i * 16, r.t + 9, r.r - 46.0f + i * 16, r.t + 17}, 0x8A94A6, 4);
    for (float y = r.t + 42; y < r.b - 14; y += 18) {
        fill({r.l + 16, y, r.r - 30 - std::fmod(y * 7, 70.0f), y + 7}, 0xB8C0CF, 3);
    }
}

void drawCursor(Vec2 at) {
    ComPtr<ID2D1PathGeometry> path;
    ComPtr<ID2D1GeometrySink> sink;
    g_graphics.d2dFactory->CreatePathGeometry(&path);
    path->Open(&sink);
    sink->BeginFigure({at.x, at.y}, D2D1_FIGURE_BEGIN_FILLED);
    const D2D1_POINT_2F points[] = {{at.x, at.y + 22},     {at.x + 5, at.y + 17}, {at.x + 9, at.y + 25},
                                    {at.x + 13, at.y + 23}, {at.x + 9, at.y + 15}, {at.x + 16, at.y + 15}};
    sink->AddLines(points, 6);
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    ComPtr<ID2D1SolidColorBrush> white, black;
    g_dc->CreateSolidColorBrush(D2D1::ColorF(0xFFFFFF), &white);
    g_dc->CreateSolidColorBrush(D2D1::ColorF(0x111111), &black);
    g_dc->FillGeometry(path.Get(), white.Get());
    g_dc->DrawGeometry(path.Get(), black.Get(), 1.5f);
}

// One staged desktop, stepped the same way the app steps itself.
struct Stage {
    Snowfall snowfall;
    PileField piles;
    PlayWorld play;
    Snowmen snowmen;
    std::vector<Plow> plows;
    std::vector<Clump> clumps;
    std::vector<Rect> windows;
    Vec2 cursor{360, 200};
    bool showCursor = false, held = false;
    float time = 0, ripple = -1;
    int frame = 0;
    std::ofstream out;

    Stage() {
        snowfall.setAmount(Amount::Heavy);
        sync();
        play.step(0, kScreens);
        for (int i = 0; i < 60; ++i) snowfall.step(0.1f, kScreens);
    }

    std::vector<WinInfo> infos() const {
        std::vector<WinInfo> list;
        for (size_t i = 0; i < windows.size(); ++i) {
            WinInfo w{};
            w.id = i + 1 + static_cast<uint64_t>(windows[i].l) * 100;
            w.rect = windows[i];
            w.visible = true;
            list.push_back(w);
        }
        return list;
    }

    void sync() { piles.sync(buildSurfaces(infos(), kScreens, true), kDt, clumps); }

    // Lays snow on every surface before the recording starts.
    void prefill(float depth) {
        for (const Surface& s : piles.surfaces()) {
            const float want = std::min(depth, s.maxDepth);
            for (int pass = 0; pass < 8; ++pass) {
                for (float x = s.left + 2; x < s.right; x += kColumnWidth) {
                    const float have = piles.depthAt(s.id, x);
                    const float goal = want * (0.8f + 0.2f * std::sin(x * 0.045f));
                    if (have < goal) piles.deposit({x, s.y - 200}, {x, s.y}, (goal - have) * 0.5f);
                }
            }
        }
    }

    void step() {
        sync();
        if (held) play.drag(cursor, time, &piles);
        snowfall.step(kDt, kScreens);
        auto& flakes = snowfall.flakes();
        for (size_t i = 0; i < flakes.size(); ++i) {
            if (piles.deposit(flakes[i].prev, flakes[i].pos, flakes[i].size * 1.5f)) snowfall.respawn(i);
        }
        for (Plow& plow : plows) {
            plow.step(kDt, piles);
            play.runOver(plow);
        }
        std::erase_if(plows, [](const Plow& p) { return !p.active(); });
        snowmen.step(kDt);
        play.step(kDt, kScreens, &snowmen);
        clumps.insert(clumps.end(), play.debris().begin(), play.debris().end());
        play.debris().clear();
        for (Clump& c : clumps) {
            c.pos.y += (140.0f + c.size * 40.0f) * kDt;
            c.size -= kDt * 1.2f * 3;
        }
        std::erase_if(clumps, [](const Clump& c) { return c.size <= 0.5f; });
        time += kDt;
        if (ripple >= 0) ripple = ripple > 0.45f ? -1 : ripple + kDt;
    }

    void draw() {
        const auto covers = coverRects(infos(), kScreens);
        g_dc->SetTarget(g_target.Get());
        g_dc->BeginDraw();
        g_dc->SetTransform(D2D1::Matrix3x2F::Identity());
        drawWallpaper();
        for (auto it = windows.rbegin(); it != windows.rend(); ++it) drawWindow(*it);
        drawPiles(g_graphics, g_dc.Get(), piles, kScreens[0].bounds);
        drawSnowmen(g_dc.Get(), snowmen.all(), covers);
        drawBalls(g_dc.Get(), play.balls(), covers);
        for (const Plow& p : plows) drawPlow(g_dc.Get(), p.pos());
        drawClumps(g_dc.Get(), clumps, covers);
        drawFlakes(g_graphics, g_dc.Get(), snowfall.flakes(), kScreens[0].bounds, covers);
        if (windows.empty()) {
            if (const auto button = plowButtonRect(kScreens[0], kIcons)) drawPlowButton(g_dc.Get(), *button);
        }
        if (ripple >= 0) {
            ComPtr<ID2D1SolidColorBrush> ring;
            g_dc->CreateSolidColorBrush(D2D1::ColorF(0xFFD23F, 1.0f - ripple * 2), &ring);
            const float r = 6 + std::fmod(ripple, 0.22f) * 90;
            g_dc->DrawEllipse(D2D1::Ellipse({cursor.x, cursor.y}, r, r), ring.Get(), 3.0f);
        }
        if (showCursor) drawCursor(cursor);
        if (FAILED(g_dc->EndDraw())) std::exit(2);

        g_staging->CopyFromBitmap(nullptr, g_target.Get(), nullptr);
        D2D1_MAPPED_RECT map{};
        if (FAILED(g_staging->Map(D2D1_MAP_OPTIONS_READ, &map))) std::exit(2);
        for (int y = 0; y < kHeight; ++y) {
            out.write(reinterpret_cast<const char*>(map.bits + y * map.pitch), kWidth * 4);
        }
        g_staging->Unmap();
    }

    void record(const std::string& name) { out.open(g_folder / (name + ".raw"), std::ios::binary); }

    // Runs for a while, keeping every second frame once recording.
    void run(float seconds) {
        for (int i = 0, n = static_cast<int>(std::lround(seconds / kDt)); i < n; ++i) {
            step();
            if (out.is_open() && ++frame % 2 == 0) draw();
        }
    }

    void move(Vec2 to, float seconds) {
        const Vec2 from = cursor;
        const int n = std::max(1, static_cast<int>(std::lround(seconds / kDt)));
        for (int i = 1; i <= n; ++i) {
            const float t = static_cast<float>(i) / n;
            cursor = {from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t};
            run(kDt);
        }
    }

    void press() { held = play.press(cursor, time, piles, &snowmen); }
    void release() {
        play.release(time);
        held = false;
    }
};

void intro() {
    Stage s;
    s.windows = {{110, 130, 330, 270}, {370, 80, 590, 220}};
    s.sync();
    s.prefill(7);
    s.record("intro");
    s.run(3.5f);
    s.windows.erase(s.windows.begin() + 1);
    s.run(1.6f);
    s.windows.clear();
    s.run(2.4f);
}

void roll() {
    Stage s;
    s.prefill(24);
    s.showCursor = true;
    s.record("roll");
    s.move({140, 306}, 0.8f);
    s.press();
    s.run(0.3f);
    s.move({560, 306}, 1.8f);
    s.move({300, 306}, 1.2f);
    s.release();
    s.move({360, 220}, 0.6f);
    s.run(0.5f);
}

// Rolls a body ball before the camera starts, leaving it at x.
void makeBody(Stage& s, float x) {
    s.cursor = {90, 306};
    s.press();
    s.move({600, 306}, 1.0f);
    s.move({120, 306}, 0.9f);
    s.move({x - 40, 306}, 0.6f);
    s.move({x, 306}, 0.2f);
    s.run(0.3f);
    s.release();
    s.run(0.5f);
}

void build() {
    Stage s;
    s.prefill(24);
    makeBody(s, 380);
    s.prefill(14);
    s.showCursor = true;
    s.cursor = {250, 200};
    s.record("build");
    s.run(0.3f);
    s.move({180, 310}, 0.7f);
    s.press();
    s.move({250, 308}, 0.7f);
    const float body = s.play.balls().front().radius;
    s.move({382, kFloor - body * 2 - 46}, 1.1f);
    s.run(0.3f);
    s.release();
    s.move({490, 150}, 0.6f);
    s.run(5.5f);
    if (s.snowmen.all().empty()) std::printf("warning: build scene made no snowman\n");
}

void destroy() {
    Stage s;
    s.prefill(22);
    s.snowmen.add(0, {500, kFloor}, 40, 28);
    s.snowmen.add(3, {270, kFloor}, 38, 26);
    s.run(2.0f);
    s.showCursor = true;
    s.cursor = {200, 200};
    s.record("destroy");
    s.run(0.4f);
    s.move({120, 308}, 0.6f);
    s.press();
    s.move({330, 245}, 0.8f);
    s.run(0.3f);
    s.move({440, 245}, 0.1f);  // a quick flick
    s.release();
    s.run(1.6f);
    s.move({270, 285}, 0.8f);
    s.run(0.3f);
    s.ripple = 0;
    s.play.doubleClick(s.cursor, s.time, s.piles, s.snowmen);
    s.run(1.6f);
    if (!s.snowmen.all().empty()) std::printf("warning: %zu snowmen survived\n", s.snowmen.all().size());
}

// Drags a snowman to a new spot, then lets it fall from too high.
void relocate() {
    Stage s;
    s.prefill(18);
    s.snowmen.add(3, {190, kFloor}, 36, 25);
    s.run(2.0f);
    s.showCursor = true;
    s.cursor = {300, 180};
    s.record("move");
    s.run(0.4f);
    s.move({190, 288}, 0.7f);
    s.press();
    s.run(0.2f);
    s.move({430, 250}, 1.2f);
    s.release();
    s.run(1.2f);
    s.move({430, 288}, 0.4f);
    s.press();
    s.run(0.2f);
    s.move({390, 118}, 0.9f);
    s.run(0.4f);
    s.release();
    s.move({520, 150}, 0.5f);
    s.run(1.8f);
    if (!s.snowmen.all().empty()) std::printf("warning: the dropped snowman survived\n");
}

void plow() {
    Stage s;
    s.prefill(30);
    // Two snowballs rolled to a fair size and left in the truck's way.
    for (float x : {150.0f, 320.0f}) {
        s.cursor = {x, 296};
        s.press();
        s.move({x + 260, 306}, 0.6f);
        s.move({x + 100, 306}, 0.5f);
        s.run(0.3f);
        s.release();
        s.run(0.3f);
        s.prefill(24);  // snow for the next scoop and for the truck to clear
    }
    s.snowmen.add(1, {550, kFloor}, 36, 25);
    s.run(2.0f);
    const auto button = plowButtonRect(kScreens[0], kIcons);
    s.showCursor = true;
    s.cursor = {200, 180};
    s.record("plow");
    s.run(0.5f);
    s.move({(button->l + button->r) / 2, (button->t + button->b) / 2}, 0.8f);
    s.run(0.3f);
    s.ripple = 0;
    std::vector<Surface> floor;
    for (const Surface& surface : s.piles.surfaces()) {
        if (surface.id & kFloorBit) floor.push_back(surface);
    }
    sendPlows(s.plows, floor);
    s.move({160, 200}, 0.6f);
    s.run(2.6f);
}

void kinds() {
    Stage s;
    s.prefill(14);
    for (int i = 0; i < kSnowmanKinds; ++i) s.snowmen.add(i, {158.0f + i * 105.0f, kFloor}, 40, 28);
    s.run(2.5f);
    s.record("kinds");
    s.step();
    s.draw();
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) return 1;
    g_folder = argv[1];
    std::filesystem::create_directories(g_folder);
    if (!g_graphics.create()) return 2;
    g_graphics.d2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &g_dc);
    g_dc->SetDpi(96.0f, 96.0f);
    g_target = bitmap(D2D1_BITMAP_OPTIONS_TARGET);
    g_staging = bitmap(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW);
    intro();
    roll();
    build();
    destroy();
    relocate();
    plow();
    kinds();
    std::printf("recorded\n");
    return 0;
}
