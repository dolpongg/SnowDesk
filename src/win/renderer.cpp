#include "win/renderer.h"

#include <algorithm>
#include <cmath>

#include "core/windows_model.h"

namespace snow {
namespace {

constexpr float kCell = 16.0f;  // every picture of the atlas is one cell, centred
constexpr int kCells = 7;       // Snow, Plum, Cherry, Cornelian, Spicebush, Ginkgo, Rain (same order as Kind)
constexpr float kPi = 3.14159265f;

// Draws every falling thing once into one bitmap and sets up batching.
bool makeFlakeSprite(Graphics& g) {
    ComPtr<ID2D1DeviceContext> dc;
    if (FAILED(g.d2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc))) return false;
    const auto props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
    const auto size = D2D1::SizeU(static_cast<UINT32>(kCell) * kCells, static_cast<UINT32>(kCell));
    if (FAILED(dc->CreateBitmap(size, nullptr, 0, props, g.flake.ReleaseAndGetAddressOf()))) return false;
    ComPtr<ID2D1SolidColorBrush> brush;
    dc->CreateSolidColorBrush(D2D1::ColorF(0xFFFFFF), &brush);
    if (!brush) return false;
    ComPtr<ID2D1PathGeometry> fan;  // a ginkgo leaf: a fan with its stem
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(g.d2dFactory->CreatePathGeometry(&fan)) || FAILED(fan->Open(&sink))) return false;
    {
        const D2D1_POINT_2F apex{8.0f, 12.0f};
        const float reach = 7.4f, spread = 62.0f * kPi / 180.0f;
        const D2D1_POINT_2F left{apex.x + reach * std::cos(-kPi / 2 - spread), apex.y + reach * std::sin(-kPi / 2 - spread)};
        const D2D1_POINT_2F right{apex.x + reach * std::cos(-kPi / 2 + spread), apex.y + reach * std::sin(-kPi / 2 + spread)};
        sink->BeginFigure(apex, D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(left);
        sink->AddArc(D2D1::ArcSegment(right, D2D1::SizeF(reach, reach), 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE,
                                      D2D1_ARC_SIZE_SMALL));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if (FAILED(sink->Close())) return false;
    }

    auto slide = D2D1::Matrix3x2F::Identity();  // moves the picture being drawn into its cell
    auto color = [&](UINT32 rgb, float alpha = 1.0f) { brush->SetColor(D2D1::ColorF(rgb, alpha)); };
    auto disc = [&](float x, float y, float rx, float ry, UINT32 rgb, float alpha = 1.0f) {
        color(rgb, alpha);
        dc->FillEllipse(D2D1::Ellipse({x, y}, rx, ry), brush.Get());
    };
    ComPtr<ID2D1PathGeometry> petalShape;
    {
        ComPtr<ID2D1GeometrySink> out;
        if (FAILED(g.d2dFactory->CreatePathGeometry(&petalShape)) || FAILED(petalShape->Open(&out))) return false;
        out->BeginFigure({8.0f, 13.6f}, D2D1_FIGURE_BEGIN_FILLED);
        out->AddBezier(D2D1::BezierSegment({3.0f, 11.6f}, {2.4f, 6.6f}, {4.8f, 3.4f}));
        out->AddLine({8.0f, 5.4f});
        out->AddLine({11.2f, 3.4f});
        out->AddBezier(D2D1::BezierSegment({13.6f, 6.6f}, {13.0f, 11.6f}, {8.0f, 13.6f}));
        out->EndFigure(D2D1_FIGURE_END_CLOSED);
        if (FAILED(out->Close())) return false;
    }

    // One cherry-blossom petal: a teardrop with a small notch at its tip, a faint vein, a darker base.
    auto petal = [&](UINT32 fill, UINT32 rim, UINT32 base) {
        color(fill);
        dc->FillGeometry(petalShape.Get(), brush.Get());
        color(rim);
        dc->DrawGeometry(petalShape.Get(), brush.Get(), 0.9f);
        color(rim, 0.6f);
        dc->DrawLine({8.0f, 12.6f}, {8.0f, 7.4f}, brush.Get(), 0.6f);
        disc(8.0f, 12.2f, 1.5f, 1.2f, base, 0.8f);
    };

    dc->SetTarget(g.flake.Get());
    dc->BeginDraw();
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    for (int cell = 0; cell < kCells; ++cell) {
        // Each picture is drawn as if it were the first cell, then slid into place.
        slide = D2D1::Matrix3x2F::Translation(static_cast<float>(cell) * kCell, 0.0f);
        dc->SetTransform(slide);
        switch (cell) {
            case 0:  // snow: a faint rim keeps flakes visible over white windows
                disc(8.0f, 8.0f, 7.47f, 7.47f, 0x7F9ECC, 0.35f);
                disc(8.0f, 8.0f, 5.73f, 5.73f, 0xFFFFFF, 0.92f);
                break;
            case 1:  // white-pink petal
                petal(0xFFF4F7, 0xF1BCCD, 0xF6A9C1);
                break;
            case 2:  // pink petal (cherry blossom)
                petal(0xFFC9DB, 0xF59AB8, 0xE8709B);
                break;
            case 3:  // deeper pink petal
                petal(0xFFB3CB, 0xEE86A9, 0xD9608B);
                break;
            case 4:  // pale peach petal
                petal(0xFFE3DA, 0xF2B6A4, 0xE99C8A);
                break;
            case 5:  // ginkgo leaf: deep golden yellow, a stem, a notch down the middle
                color(0xB58A00);
                dc->DrawLine({8.0f, 11.5f}, {8.0f, 15.2f}, brush.Get(), 1.2f);
                color(0xF2B705);
                dc->FillGeometry(fan.Get(), brush.Get());
                color(0xD99100);
                dc->DrawGeometry(fan.Get(), brush.Get(), 0.9f);
                dc->DrawLine({8.0f, 12.0f}, {8.0f, 5.2f}, brush.Get(), 0.8f);
                dc->DrawLine({8.0f, 12.0f}, {4.0f, 6.6f}, brush.Get(), 0.6f);
                dc->DrawLine({8.0f, 12.0f}, {12.0f, 6.6f}, brush.Get(), 0.6f);
                break;
            default:  // rain streak: a thin line, stronger towards its lower end
                for (int band = 0; band < 4; ++band) {
                    color(0xA9C1DE, 0.35f + 0.18f * static_cast<float>(band));
                    dc->FillRectangle(D2D1::RectF(6.0f, 4.0f * static_cast<float>(band), 10.0f,
                                                  4.0f * static_cast<float>(band + 1)), brush.Get());
                }
                break;
        }
    }
    dc->SetTransform(D2D1::Matrix3x2F::Identity());
    if (FAILED(dc->EndDraw())) return false;
    ComPtr<ID2D1DeviceContext3> batching;
    if (SUCCEEDED(dc.As(&batching))) batching->CreateSpriteBatch(g.sprites.ReleaseAndGetAddressOf());
    return true;
}

}  // namespace

bool Graphics::create() {
    pileShapes.clear();  // outlines belong to the old factory
    const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    auto make = [&](D3D_DRIVER_TYPE type) {
        return D3D11CreateDevice(nullptr, type, nullptr, flags, nullptr, 0, D3D11_SDK_VERSION,
                                 d3d.ReleaseAndGetAddressOf(), nullptr, nullptr);
    };
    if (FAILED(make(D3D_DRIVER_TYPE_HARDWARE)) && FAILED(make(D3D_DRIVER_TYPE_WARP))) return false;
    if (FAILED(d3d.As(&dxgi))) return false;
    ComPtr<IDXGIAdapter> adapter;
    if (FAILED(dxgi->GetAdapter(&adapter))) return false;
    if (FAILED(adapter->GetParent(IID_PPV_ARGS(factory.ReleaseAndGetAddressOf())))) return false;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                 d2dFactory.ReleaseAndGetAddressOf()))) return false;
    if (FAILED(d2dFactory->CreateDevice(dxgi.Get(), d2d.ReleaseAndGetAddressOf()))) return false;
    if (!makeFlakeSprite(*this)) return false;
    return SUCCEEDED(DCompositionCreateDevice(dxgi.Get(), IID_PPV_ARGS(comp.ReleaseAndGetAddressOf())));
}

void drawFlakes(Graphics& g, ID2D1DeviceContext* dc, const std::vector<Flake>& flakes, const Rect& view,
                const std::vector<Rect>& covers) {
    g.spots.clear();
    g.sources.clear();
    g.transforms.clear();
    for (const Flake& f : flakes) {
        const bool rain = f.kind == Kind::Rain;
        // Rain is a thin streak as long as its size; the rest are squares that may turn.
        const float w = rain ? 8.0f : 2.0f * (f.size + 0.8f);
        const float h = rain ? f.size : w;
        const float reach = rain ? h * 0.5f + 1.0f : (f.kind == Kind::Snow ? w * 0.5f : w * 0.71f);
        if (f.pos.x + reach < view.l || f.pos.x - reach > view.r || f.pos.y + reach < view.t ||
            f.pos.y - reach > view.b) continue;
        if (isCovered(f.pos, reach, covers)) continue;
        float angle = f.spin;
        // A streak lies along the way it falls (30 px/s sideways, see motionOf), so every drop leans alike.
        if (rain) angle = std::atan2(-30.0f, f.speed);
        const float c = std::cos(angle), s = std::sin(angle);
        const auto left = static_cast<UINT32>(static_cast<int>(f.kind) * static_cast<int>(kCell));
        g.spots.push_back({-w * 0.5f, -h * 0.5f, w * 0.5f, h * 0.5f});
        g.sources.push_back({left, 0, left + static_cast<UINT32>(kCell), static_cast<UINT32>(kCell)});
        g.transforms.push_back({c, s, -s, c, f.pos.x, f.pos.y});
    }
    if (g.spots.empty()) return;
    ComPtr<ID2D1DeviceContext3> batching;
    if (g.sprites && SUCCEEDED(dc->QueryInterface(IID_PPV_ARGS(&batching)))) {
        const auto count = static_cast<UINT32>(g.spots.size());
        g.sprites->Clear();
        if (SUCCEEDED(g.sprites->AddSprites(count, g.spots.data(), g.sources.data(), nullptr, g.transforms.data(),
                                            sizeof(D2D1_RECT_F), sizeof(D2D1_RECT_U), 0,
                                            sizeof(D2D1_MATRIX_3X2_F)))) {
            // Sprite batches must be drawn without antialiasing; the pictures have soft edges already.
            batching->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
            batching->DrawSpriteBatch(g.sprites.Get(), 0, count, g.flake.Get(),
                                      D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, D2D1_SPRITE_OPTIONS_NONE);
            batching->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            return;
        }
    }
    // Without batching: one bitmap draw each, turned and moved by the same matrices.
    D2D1_MATRIX_3X2_F before;
    dc->GetTransform(&before);
    for (size_t i = 0; i < g.spots.size(); ++i) {
        const D2D1_RECT_U& u = g.sources[i];
        const D2D1_RECT_F source{static_cast<float>(u.left), static_cast<float>(u.top), static_cast<float>(u.right),
                                 static_cast<float>(u.bottom)};
        dc->SetTransform(reinterpret_cast<const D2D1::Matrix3x2F&>(g.transforms[i]) * before);
        dc->DrawBitmap(g.flake.Get(), g.spots[i], 1.0f, D2D1_INTERPOLATION_MODE_LINEAR, &source);
    }
    dc->SetTransform(before);
}

namespace {

// The filled outline of one pile, or null when it holds no visible snow.
ComPtr<ID2D1PathGeometry> buildPile(ID2D1Factory1* factory, const Surface& s, const std::vector<float>& columns) {
    ComPtr<ID2D1PathGeometry> path;
    ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(&path)) || FAILED(path->Open(&sink))) return nullptr;
    sink->SetFillMode(D2D1_FILL_MODE_WINDING);
    for (const Segment& g : s.visible) {
        bool open = false;
        float lastX = g.l;
        auto close = [&] {
            if (!open) return;
            sink->AddLine({lastX, s.y});
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            open = false;
        };
        for (size_t i = 0; i < columns.size(); ++i) {
            const float x = s.left + (static_cast<float>(i) + 0.5f) * kColumnWidth;
            if (x < g.l || x >= g.r) continue;
            const float d = outlineDepth(columns[i]);
            if (d < 0.3f) {
                close();
                continue;
            }
            // Average with neighbours for a softer outline.
            const float before = i > 0 ? outlineDepth(columns[i - 1]) : 0.0f;
            const float after = i + 1 < columns.size() ? outlineDepth(columns[i + 1]) : 0.0f;
            const float top = s.y - (before + d * 2 + after) * 0.25f;
            if (!open) {
                sink->BeginFigure({std::max(g.l, x - kColumnWidth), s.y}, D2D1_FIGURE_BEGIN_FILLED);
                open = true;
            }
            sink->AddLine({x, top});
            lastX = std::min(g.r, x + kColumnWidth * 0.5f);
        }
        close();
    }
    if (FAILED(sink->Close())) return nullptr;
    return path;
}

}  // namespace

namespace {
struct Look { UINT32 fill, rim; float fillAlpha, rimAlpha; };
Look lookOf(Season season) {
    switch (season) {
        case Season::Spring: return {0xFFDCE8, 0xEE8FB0, 0.97f, 0.8f};  // petals
        case Season::Summer: return {0x8FBCEB, 0x5A8CCB, 0.7f, 0.85f};  // rain water
        case Season::Autumn: return {0xE6C35C, 0xB58A00, 0.97f, 0.8f};
        default: return {0xF5FAFF, 0x9EBAE0, 0.97f, 0.75f};            // snow
    }
}
}  // namespace

void drawPiles(Graphics& graphics, ID2D1DeviceContext* dc, const PileField& piles, Season season) {
    const Look look = lookOf(season);
    ComPtr<ID2D1SolidColorBrush> fill, rim;
    dc->CreateSolidColorBrush(D2D1::ColorF(look.fill, look.fillAlpha), &fill);
    dc->CreateSolidColorBrush(D2D1::ColorF(look.rim, look.rimAlpha), &rim);
    if (!fill || !rim) return;
    std::map<uint64_t, Graphics::PileShape> kept;
    for (const Surface& s : piles.surfaces()) {
        const std::vector<float>& columns = piles.columns(s.id);
        if (std::all_of(columns.begin(), columns.end(), [](float d) { return d < 0.3f; })) continue;
        const uint64_t key = outlineKey(s, columns);
        Graphics::PileShape shape;
        const auto old = graphics.pileShapes.find(s.id);
        if (old != graphics.pileShapes.end() && old->second.key == key) {
            shape = old->second;
        } else {
            shape.key = key;
            shape.path = buildPile(graphics.d2dFactory.Get(), s, columns);
        }
        if (shape.path) {
            dc->FillGeometry(shape.path.Get(), fill.Get());
            dc->DrawGeometry(shape.path.Get(), rim.Get(), 1.0f);
        }
        kept[s.id] = shape;
    }
    graphics.pileShapes = std::move(kept);  // piles that went away drop out here
}

void drawClumps(ID2D1DeviceContext* dc, const std::vector<Clump>& clumps, const std::vector<Rect>& covers,
                Season season) {
    ComPtr<ID2D1SolidColorBrush> white;
    dc->CreateSolidColorBrush(D2D1::ColorF(lookOf(season).fill, 0.95f), &white);
    if (!white) return;
    for (const Clump& c : clumps) {
        if (isCovered(c.pos, c.size, covers)) continue;
        dc->FillEllipse(D2D1::Ellipse({c.pos.x, c.pos.y}, c.size, c.size), white.Get());
    }
}

void drawPlow(ID2D1DeviceContext* dc, Vec2 at) {
    ComPtr<ID2D1SolidColorBrush> brush;
    dc->CreateSolidColorBrush(D2D1::ColorF(0xF28C28), &brush);
    if (!brush) return;
    auto box = [&](float l, float t, float r, float b, UINT32 color, float radius) {
        brush->SetColor(D2D1::ColorF(color));
        dc->FillRoundedRectangle(
            D2D1::RoundedRect({at.x + l, at.y + t, at.x + r, at.y + b}, radius, radius), brush.Get());
    };
    auto dot = [&](float x, float y, float radius, UINT32 color) {
        brush->SetColor(D2D1::ColorF(color));
        dc->FillEllipse(D2D1::Ellipse({at.x + x, at.y + y}, radius, radius), brush.Get());
    };
    dot(-22, -34, 14, 0xF5F9FF);                // snow in the bed
    box(-46, -34, 4, -12, 0xF28C28, 4);         // bed
    box(4, -50, 34, -12, 0xFFA938, 6);          // cab
    box(11, -44, 28, -30, 0xBFE3FF, 3);         // window
    box(14, -56, 24, -50, 0xFFD23F, 2);         // beacon
    box(36, -30, 46, -2, 0xD8DEE9, 3);          // blade
    box(30, -18, 38, -12, 0x555B66, 1);         // blade arm
    for (float x : {-30.0f, 18.0f}) {
        dot(x, -10, 10, 0x2E3138);
        dot(x, -10, 4, 0xB8BEC8);
    }
}

void drawBear(ID2D1DeviceContext* dc, Vec2 at, float stride) {
    ComPtr<ID2D1SolidColorBrush> brush;
    dc->CreateSolidColorBrush(D2D1::ColorF(0xFFFFFF), &brush);
    if (!brush) return;
    auto dot = [&](float x, float y, float rx, float ry, UINT32 color, float alpha = 1.0f) {
        brush->SetColor(D2D1::ColorF(color, alpha));
        dc->FillEllipse(D2D1::Ellipse({at.x + x, at.y + y}, rx, ry), brush.Get());
    };
    auto box = [&](float l, float t, float r, float b, UINT32 color, float radius) {
        brush->SetColor(D2D1::ColorF(color));
        dc->FillRoundedRectangle(
            D2D1::RoundedRect({at.x + l, at.y + t, at.x + r, at.y + b}, radius, radius), brush.Get());
    };
    auto line = [&](Vec2 a, Vec2 b, float width, UINT32 color) {
        brush->SetColor(D2D1::ColorF(color));
        dc->DrawLine({at.x + a.x, at.y + a.y}, {at.x + b.x, at.y + b.y}, brush.Get(), width);
        dot(a.x, a.y, width / 2, width / 2, color);
        dot(b.x, b.y, width / 2, width / 2, color);
    };
    const float swing = std::sin(stride);
    const float push = std::max(0.0f, std::cos(stride));  // the broom moves forward while this is above zero

    // The broom head sweeps back and forth on the floor ahead of the bear; both paws hold the handle.
    const Vec2 top{2, -58};
    const Vec2 head{44 + 9 * swing, -19};
    const Vec2 along{head.x - top.x, head.y - top.y};
    const Vec2 upperPaw{top.x + along.x * 0.34f, top.y + along.y * 0.34f};
    const Vec2 lowerPaw{top.x + along.x * 0.62f, top.y + along.y * 0.62f};

    dot(0, 0, 22, 3, 0xC9D6EA);                       // shadow on the floor
    line({-8, -56}, upperPaw, 15, 0xC3D2E8);           // far arm
    line({-8, -56}, upperPaw, 12.5f, 0xE4ECF8);
    dot(-12 + swing * 6, -9, 10, 9, 0xE4ECF8);        // far leg
    dot(12 - swing * 6, -9, 10, 9, 0xF5F9FF);         // near leg
    dot(0, -40, 31, 35, 0xDCE6F5);                    // body shade
    dot(-1, -41, 29.5f, 33.5f, 0xFAFCFF);             // body
    dot(5, -34, 18, 22, 0xF1F6FD);                    // belly
    // Scarf: a band round the neck and a tail that sways with the walk.
    box(-21, -70, 24, -61, 0xD8332F, 4.5f);
    box(-14 - swing * 2, -64, -4 - swing * 2, -42, 0xD8332F, 3);
    box(-14 - swing * 2, -58, -4 - swing * 2, -54, 0xFFFFFF, 1);
    box(-14 - swing * 2, -49, -4 - swing * 2, -45, 0xFFFFFF, 1);
    // Head.
    dot(-5, -93, 6.5f, 6.5f, 0xFAFCFF);               // ears
    dot(17, -93, 6.5f, 6.5f, 0xFAFCFF);
    dot(-5, -93, 3, 3, 0xC9D6EA);
    dot(17, -93, 3, 3, 0xC9D6EA);
    dot(6, -80, 17, 16, 0xFAFCFF);                    // head
    dot(16, -74.5f, 7.5f, 6, 0xE9F0FA);                // short muzzle
    dot(10, -83.5f, 2.8f, 3.1f, 0x2B2F38);              // plain round eyes, no sparkle
    dot(21, -83.5f, 2.8f, 3.1f, 0x2B2F38);
    dot(20.5f, -75.0f, 3.0f, 2.4f, 0x23262E);          // small round nose
    dot(19.8f, -75.9f, 0.8f, 0.6f, 0xFFFFFF, 0.8f);    // nose shine

    // Broom: wooden handle, then straw head tilted along the handle.
    line(top, head, 3.5f, 0x8A5A2B);
    D2D1_MATRIX_3X2_F before;
    dc->GetTransform(&before);
    const float degrees = std::atan2(along.y, along.x) * 57.29578f - 90.0f;
    dc->SetTransform(D2D1::Matrix3x2F::Rotation(degrees, {at.x + head.x, at.y + head.y}) * before);
    box(head.x - 5, head.y - 4, head.x + 5, head.y + 3, 0xA9772E, 2);  // binding
    for (int k = -2; k <= 2; ++k) {  // straw fans out from the binding along the handle
        const float f = static_cast<float>(k);
        line({head.x + f * 2.5f, head.y + 2}, {head.x + f * 6.5f, head.y + 17}, 3.4f, k % 2 ? 0xD8B55A : 0xC79A3D);
    }
    dc->SetTransform(before);

    // Near arm over the handle, with a paw on it.
    line({10, -56}, lowerPaw, 15, 0xC3D2E8);
    line({10, -56}, lowerPaw, 12.5f, 0xFAFCFF);
    dot(lowerPaw.x, lowerPaw.y, 6, 6, 0xFAFCFF);
    dot(upperPaw.x, upperPaw.y, 5.5f, 5.5f, 0xE4ECF8);

    // Snow flicked up by the broom on its forward stroke.
    if (push > 0.05f) {
        for (int i = 0; i < 3; ++i) {
            const float k = static_cast<float>(i);
            dot(head.x + 12 + k * 7 * push, head.y - 4 - k * 6 * push, 3.0f - k * 0.7f, 3.0f - k * 0.7f, 0xFFFFFF,
                0.9f * push);
        }
    }
}

void drawBalls(ID2D1DeviceContext* dc, const std::vector<Ball>& balls, const std::vector<Rect>& covers) {
    ComPtr<ID2D1SolidColorBrush> fill, rim, shade;
    dc->CreateSolidColorBrush(D2D1::ColorF(0.96f, 0.98f, 1.0f, 1.0f), &fill);
    dc->CreateSolidColorBrush(D2D1::ColorF(0.52f, 0.65f, 0.84f, 0.9f), &rim);
    dc->CreateSolidColorBrush(D2D1::ColorF(0.80f, 0.87f, 0.97f, 1.0f), &shade);
    if (!fill || !rim || !shade) return;
    for (const Ball& b : balls) {
        const float r = b.radius;
        if (isBehind({b.pos.x - r, b.pos.y - r, b.pos.x + r, b.pos.y + r}, covers)) continue;
        const auto body = D2D1::Ellipse({b.pos.x, b.pos.y}, r, r);
        dc->FillEllipse(body, shade.Get());
        dc->FillEllipse(D2D1::Ellipse({b.pos.x - r * 0.1f, b.pos.y - r * 0.12f}, r * 0.84f, r * 0.84f), fill.Get());
        dc->DrawEllipse(body, rim.Get(), 1.2f);
    }
}

void drawSnowmen(ID2D1DeviceContext* dc, const std::vector<Snowman>& snowmen, const std::vector<Rect>& covers) {
    ComPtr<ID2D1SolidColorBrush> brush;
    dc->CreateSolidColorBrush(D2D1::ColorF(0xFFFFFF), &brush);
    if (!brush) return;
    auto disc = [&](Vec2 at, float radius, UINT32 color) {
        brush->SetColor(D2D1::ColorF(color));
        dc->FillEllipse(D2D1::Ellipse({at.x, at.y}, radius, radius), brush.Get());
    };
    auto line = [&](Vec2 a, Vec2 b, float width, UINT32 color) {
        brush->SetColor(D2D1::ColorF(color));
        dc->DrawLine({a.x, a.y}, {b.x, b.y}, brush.Get(), width);
    };
    auto box = [&](float l, float t, float r, float b, UINT32 color, float radius) {
        brush->SetColor(D2D1::ColorF(color));
        dc->FillRoundedRectangle(D2D1::RoundedRect({l, t, r, b}, radius, radius), brush.Get());
    };
    auto snowball = [&](Vec2 at, float radius) {
        disc(at, radius + 1.2f, 0x85A6D6);
        disc(at, radius, 0xDDE8F8);
        disc({at.x - radius * 0.1f, at.y - radius * 0.12f}, radius * 0.84f, 0xF7FAFF);
    };
    // A scarecrow: a post with a crossbar, a shirt stuffed with straw and a burlap (or pumpkin) head.
    auto scarecrow = [&](const Snowman& m) {
        const float b = m.bodyR;
        const float h = m.headR;
        const int v = m.kind - kSnowmanKinds;
        const float time = m.age + static_cast<float>(m.id);
        // Like the snowmen it breathes, waves and dances.
        const bool dance = m.pose == Pose::Dance;
        const float sway = std::sin(time * (dance ? 5.0f : 1.6f)) * b * (dance ? 0.12f : 0.05f);
        const float hop = dance ? std::fabs(std::sin(time * 5.0f)) * b * 0.1f : 0.0f;
        const float lift = m.pose == Pose::Wave ? (0.6f + std::sin(time * 8.0f) * 0.4f) * b * 0.5f : 0.0f;
        const UINT32 shirts[] = {0xC0532F, 0x3F7CAC, 0xC94A4A, 0x6E8F4E, 0x8A5A9E};
        const UINT32 shirt = shirts[v % 5];
        const float x = m.base.x;
        const float fy = m.base.y - hop;
        const float armY = fy - b * 1.55f;
        auto straw = [&](float sx, float sy, float dx, float dy) {  // a small fan of straw
            for (int k = -1; k <= 1; ++k) {
                const float f = static_cast<float>(k);
                line({sx, sy}, {sx + dx + f * b * 0.12f, sy + dy}, std::max(1.5f, b * 0.05f), 0xE2C25A);
            }
        };
        line({x, fy}, {x, fy - b * 2.1f}, b * 0.16f, 0x7A5230);  // post
        line({x - b * 1.35f, armY + b * 0.1f + sway}, {x + b * 1.35f, armY + b * 0.1f - sway - lift}, b * 0.14f, 0x7A5230);
        line({x - b * 1.2f, armY + b * 0.08f + sway}, {x - b * 0.45f, armY + b * 0.02f}, b * 0.34f, shirt);  // sleeves
        line({x + b * 1.2f, armY + b * 0.08f - sway - lift * 0.9f}, {x + b * 0.45f, armY + b * 0.02f}, b * 0.34f, shirt);
        straw(x - b * 1.4f, armY + b * 0.1f + sway, -b * 0.3f, b * 0.12f);
        straw(x + b * 1.4f, armY + b * 0.1f - sway - lift, b * 0.3f, b * 0.12f);
        box(x - b * 0.62f, fy - b * 1.95f, x + b * 0.62f, fy - b * 0.85f, shirt, b * 0.12f);  // shirt
        if (v == 2) {  // checked
            for (int k = -1; k <= 1; ++k) {
                const float f = static_cast<float>(k);
                line({x + f * b * 0.4f, fy - b * 1.9f}, {x + f * b * 0.4f, fy - b * 0.9f}, b * 0.07f, 0x8E2F2F);
            }
            for (int k = 0; k < 3; ++k) {
                const float yy = fy - b * (1.7f - static_cast<float>(k) * 0.35f);
                line({x - b * 0.58f, yy}, {x + b * 0.58f, yy}, b * 0.07f, 0x8E2F2F);
            }
        }
        box(x + b * 0.1f, fy - b * 1.35f, x + b * 0.4f, fy - b * 1.08f, 0xE0C060, b * 0.04f);  // patch
        straw(x - b * 0.3f, fy - b * 0.85f, -b * 0.08f, b * 0.35f);
        straw(x + b * 0.3f, fy - b * 0.85f, b * 0.08f, b * 0.35f);
        const Vec2 hc{x + sway, fy - b * 2.0f - h * 0.55f};
        if (v == 4) {  // pumpkin
            disc(hc, h * 1.05f, 0xB85A14);
            disc(hc, h, 0xE8832A);
            for (float side : {-0.5f, 0.0f, 0.5f}) {
                line({hc.x + side * h, hc.y - h * 0.85f}, {hc.x + side * h * 1.1f, hc.y + h * 0.85f}, h * 0.06f, 0xC96A1C);
            }
            box(hc.x - h * 0.12f, hc.y - h * 1.35f, hc.x + h * 0.12f, hc.y - h * 0.9f, 0x3F7A3A, h * 0.05f);  // stem
            for (float side : {-1.0f, 1.0f}) {
                disc({hc.x + side * h * 0.38f, hc.y - h * 0.15f}, h * 0.17f, 0x3A220C);
            }
            for (int i = -2; i <= 2; ++i) {
                const float f = static_cast<float>(i);
                disc({hc.x + f * h * 0.18f, hc.y + h * (0.42f - f * f * 0.03f)}, h * 0.08f, 0x3A220C);
            }
            return;
        }
        disc(hc, h + 1.2f, 0x9B7A45);
        disc(hc, h, 0xD8B66F);  // burlap
        for (float side : {-1.0f, 1.0f}) {  // stitched crosses for eyes
            const Vec2 e{hc.x + side * h * 0.36f, hc.y - h * 0.12f};
            line({e.x - h * 0.13f, e.y - h * 0.13f}, {e.x + h * 0.13f, e.y + h * 0.13f}, h * 0.07f, 0x3A2A18);
            line({e.x - h * 0.13f, e.y + h * 0.13f}, {e.x + h * 0.13f, e.y - h * 0.13f}, h * 0.07f, 0x3A2A18);
        }
        disc({hc.x, hc.y + h * 0.12f}, h * 0.11f, 0xC0532F);  // nose
        line({hc.x - h * 0.4f, hc.y + h * 0.5f}, {hc.x + h * 0.4f, hc.y + h * 0.5f}, h * 0.06f, 0x3A2A18);  // mouth
        for (int i = -2; i <= 2; ++i) {
            const float f = static_cast<float>(i);
            line({hc.x + f * h * 0.17f, hc.y + h * 0.42f}, {hc.x + f * h * 0.17f, hc.y + h * 0.58f}, h * 0.05f,
                 0x3A2A18);
        }
        switch (v) {
            case 1:  // bandana
                box(hc.x - h * 0.9f, hc.y - h * 1.0f, hc.x + h * 0.9f, hc.y - h * 0.45f, 0xD8332F, h * 0.35f);
                disc({hc.x + h * 0.95f, hc.y - h * 0.6f}, h * 0.2f, 0xD8332F);
                for (int i = -2; i <= 2; ++i) disc({hc.x + static_cast<float>(i) * h * 0.3f, hc.y - h * 0.72f}, h * 0.06f, 0xFFFFFF);
                break;
            case 3:  // blue cap
                box(hc.x - h * 0.85f, hc.y - h * 1.25f, hc.x + h * 0.85f, hc.y - h * 0.5f, 0x2F6FD6, h * 0.42f);
                box(hc.x - h * 0.1f, hc.y - h * 0.66f, hc.x + h * 1.3f, hc.y - h * 0.5f, 0x1F4F9E, h * 0.08f);
                break;
            default:  // straw hat
                box(hc.x - h * 1.2f, hc.y - h * 0.8f, hc.x + h * 1.2f, hc.y - h * 0.58f, v == 2 ? 0xBE933C : 0xD8B24A, h * 0.1f);
                box(hc.x - h * 0.62f, hc.y - h * 1.35f, hc.x + h * 0.62f, hc.y - h * 0.65f, v == 2 ? 0xC9A044 : 0xE6C35C, h * 0.2f);
                box(hc.x - h * 0.62f, hc.y - h * 0.85f, hc.x + h * 0.62f, hc.y - h * 0.68f, 0xB5382F, 0);
                break;
        }
    };
    for (const Snowman& m : snowmen) {
        if (isBehind(snowmanRect(m), covers)) continue;
        if (m.kind >= kSnowmanKinds) {
            scarecrow(m);
            continue;
        }
        const float b = m.bodyR;
        const float h = m.headR;
        const float time = m.age + static_cast<float>(m.id);
        const bool dance = m.pose == Pose::Dance;
        const float sway = dance ? std::sin(time * 5.0f) * b * 0.12f : 0.0f;
        const float hop = dance ? std::fabs(std::sin(time * 5.0f)) * b * 0.1f : 0.0f;
        const float breath = m.pose == Pose::Breathe ? std::sin(time * 2.0f) * h * 0.05f : 0.0f;
        const Vec2 body{m.base.x, m.base.y - b - hop};
        const Vec2 head{m.base.x + sway, body.y - b - h * 0.65f + breath};
        const int parts = m.parts();

        if (parts >= 1) {  // arms, drawn behind the body
            for (float side : {-1.0f, 1.0f}) {
                float lift = 0.15f;
                if (m.pose == Pose::Wave && side > 0) lift = 0.75f + std::sin(time * 8.0f) * 0.3f;
                if (dance) lift = 0.5f + std::sin(time * 5.0f) * 0.4f * side;
                const Vec2 from{body.x + side * b * 0.8f, body.y - b * 0.25f};
                const Vec2 to{from.x + side * b * 0.75f, from.y - b * 0.75f * lift};
                const Vec2 mid{from.x + (to.x - from.x) * 0.65f, from.y + (to.y - from.y) * 0.65f};
                line(from, to, std::max(2.0f, b * 0.08f), 0x6B4A2F);
                line(mid, {mid.x + side * b * 0.08f, mid.y - b * 0.28f}, std::max(1.5f, b * 0.05f), 0x6B4A2F);
            }
        }
        snowball(body, b);
        disc({body.x, body.y - b * 0.35f}, b * 0.07f, 0x2E3138);
        disc({body.x, body.y + b * 0.05f}, b * 0.07f, 0x2E3138);
        snowball(head, h);

        if (m.kind == 1 || m.kind == 3) {  // scarf
            const UINT32 color = m.kind == 1 ? 0x2F9E56 : 0xE2574C;
            box(head.x - h * 0.75f, head.y + h * 0.7f, head.x + h * 0.75f, head.y + h * 1.0f, color, h * 0.14f);
            box(head.x + h * 0.25f, head.y + h * 0.85f, head.x + h * 0.55f, head.y + h * 1.6f, color, h * 0.1f);
        }
        if (parts >= 2) {  // eyes and mouth
            for (float side : {-1.0f, 1.0f}) {
                const Vec2 eye{head.x + side * h * 0.34f, head.y - h * 0.2f};
                if (m.kind == 2) {
                    line({eye.x - h * 0.13f, eye.y}, {eye.x + h * 0.13f, eye.y}, std::max(1.5f, h * 0.08f), 0x2E3138);
                } else {
                    disc(eye, h * 0.1f, 0x2E3138);
                }
            }
            if (m.kind == 4) {
                disc({head.x, head.y + h * 0.48f}, h * 0.13f, 0x2E3138);
            } else {
                for (int i = -2; i <= 2; ++i) {
                    const float x = static_cast<float>(i);
                    disc({head.x + x * h * 0.17f, head.y + h * (0.55f - x * x * 0.05f)}, h * 0.055f, 0x2E3138);
                }
            }
        }
        if (parts >= 3) {  // carrot nose
            for (int i = 0; i < 6; ++i) {
                const float t = static_cast<float>(i) / 5.0f;
                disc({head.x + t * h * 0.65f, head.y + h * (0.08f + t * 0.06f)}, h * (0.13f - t * 0.09f), 0xF28C28);
            }
        }
        if (parts >= 4) {  // hat
            const float top = head.y - h * 0.72f;
            switch (m.kind) {
                case 0:  // red cap with a pompom
                    box(head.x - h * 0.65f, top - h * 0.55f, head.x + h * 0.65f, top + h * 0.12f, 0xD93A3A, h * 0.3f);
                    disc({head.x, top - h * 0.65f}, h * 0.18f, 0xFFFFFF);
                    break;
                case 1:  // green ear warmers
                    box(head.x - h * 0.8f, top - h * 0.05f, head.x + h * 0.8f, top + h * 0.2f, 0x2F9E56, h * 0.12f);
                    disc({head.x - h * 0.85f, top + h * 0.35f}, h * 0.2f, 0x23784A);
                    disc({head.x + h * 0.85f, top + h * 0.35f}, h * 0.2f, 0x23784A);
                    break;
                case 2:  // bucket
                    box(head.x - h * 0.55f, top - h * 0.7f, head.x + h * 0.55f, top + h * 0.1f, 0x9AA4B2, h * 0.08f);
                    box(head.x - h * 0.75f, top, head.x + h * 0.75f, top + h * 0.18f, 0x7C8696, h * 0.06f);
                    break;
                case 3:  // blue knit hat
                    box(head.x - h * 0.68f, top - h * 0.5f, head.x + h * 0.68f, top + h * 0.15f, 0x2F6FD6, h * 0.34f);
                    box(head.x - h * 0.72f, top - h * 0.02f, head.x + h * 0.72f, top + h * 0.18f, 0x1F4F9E, h * 0.08f);
                    break;
                default:  // top hat
                    box(head.x - h * 0.5f, top - h * 0.85f, head.x + h * 0.5f, top + h * 0.1f, 0x23252B, h * 0.06f);
                    box(head.x - h * 0.5f, top - h * 0.2f, head.x + h * 0.5f, top, 0xB43A4A, 0);
                    box(head.x - h * 0.85f, top, head.x + h * 0.85f, top + h * 0.16f, 0x23252B, h * 0.06f);
                    break;
            }
        }
    }
}

namespace {
// A small broom-carrying sweeper that hops along: a rabbit (white, long ears) or a squirrel (brown, big tail).
void drawSweeper(ID2D1DeviceContext* dc, Vec2 at, float stride, bool squirrel) {
    ComPtr<ID2D1SolidColorBrush> brush;
    dc->CreateSolidColorBrush(D2D1::ColorF(0xFFFFFF), &brush);
    if (!brush) return;
    auto dot = [&](float x, float y, float rx, float ry, UINT32 color, float alpha = 1.0f) {
        brush->SetColor(D2D1::ColorF(color, alpha));
        dc->FillEllipse(D2D1::Ellipse({at.x + x, at.y + y}, rx, ry), brush.Get());
    };
    auto line = [&](Vec2 a, Vec2 b, float width, UINT32 color) {
        brush->SetColor(D2D1::ColorF(color));
        dc->DrawLine({at.x + a.x, at.y + a.y}, {at.x + b.x, at.y + b.y}, brush.Get(), width);
        dot(a.x, a.y, width / 2, width / 2, color);
        dot(b.x, b.y, width / 2, width / 2, color);
    };
    auto box = [&](float l, float t, float r, float b, UINT32 color, float radius) {
        brush->SetColor(D2D1::ColorF(color));
        dc->FillRoundedRectangle(
            D2D1::RoundedRect({at.x + l, at.y + t, at.x + r, at.y + b}, radius, radius), brush.Get());
    };
    const float swing = std::sin(stride);
    const float push = std::max(0.0f, std::cos(stride));
    const float hop = -std::fabs(std::sin(stride * 0.5f)) * 9.0f;  // the whole rabbit bounces

    const Vec2 top{2, -33 + hop};
    const Vec2 head{36 + 8 * swing, -12};
    const Vec2 along{head.x - top.x, head.y - top.y};
    const Vec2 upperPaw{top.x + along.x * 0.34f, top.y + along.y * 0.34f};
    const Vec2 lowerPaw{top.x + along.x * 0.62f, top.y + along.y * 0.62f};

    dot(0, 0, 17, 2.5f, 0xD9CFE0, 0.7f);                 // shadow
    line({-4, -30 + hop}, upperPaw, 8, 0xE6DEE4);          // far arm
    dot(-11 + swing * 4, -4 + hop * 0.4f, 9, 5, 0xEDE5EA);  // feet
    dot(10 - swing * 4, -4 + hop * 0.4f, 9, 5, 0xFFFFFF);
    if (squirrel) {
        const float wag = std::sin(stride) * 2.0f;
        dot(-26, -40 + hop, 16, 33, 0x8F5A2E);           // big bushy tail curling over the back
        dot(-26 + wag, -44 + hop, 12.5f, 28, 0xB8773F);
        dot(-22 + wag, -64 + hop, 7, 10, 0xE8C79A);      // pale tip
        dot(0, -22 + hop, 16, 18, 0xA8683A);             // body
        dot(5, -19 + hop, 9, 12, 0xF0DDBF);              // belly
        dot(5, -44 + hop, 12, 11, 0xB8773F);             // head
        dot(1, -54 + hop, 3.5f, 6, 0xA8683A);            // ears with small tufts
        dot(12, -54 + hop, 3.5f, 6, 0xB8773F);
        dot(12, -47 + hop, 2.2f, 2.7f, 0x2B2F38);        // eye
        dot(14, -40 + hop, 5.5f, 4, 0xF0DDBF);           // muzzle
        dot(18.5f, -42 + hop, 2.2f, 1.8f, 0x3A2A18);     // nose
    } else {
        dot(-18, -20 + hop, 6.5f, 6.5f, 0xFFFFFF);       // tail
        dot(0, -22 + hop, 17, 19, 0xF1EAEE);             // body
        dot(5, -19 + hop, 10, 13, 0xFFFFFF);             // belly
        // Ears lean back; the near one has a pink inside.
        dot(-2, -66 + hop, 4.8f, 14, 0xE9E1E7);
        dot(-2, -66 + hop, 2.2f, 10, 0xF4B6C6);
        dot(8, -68 + hop, 5, 14.5f, 0xFAF6F8);
        dot(8, -68 + hop, 2.4f, 10.5f, 0xF6B8C8);
        dot(7, -46 + hop, 13, 12, 0xFAF6F8);             // head
        dot(13, -48.5f + hop, 2.2f, 2.7f, 0x2B2F38);     // eye
        dot(15, -42 + hop, 4, 2.6f, 0xF9C9D6, 0.8f);     // cheek
        dot(19.5f, -44 + hop, 2.4f, 1.9f, 0xEE8AA2);     // nose
    }

    // Broom.
    line(top, head, 3, 0x8A5A2B);
    D2D1_MATRIX_3X2_F before;
    dc->GetTransform(&before);
    const float degrees = std::atan2(along.y, along.x) * 57.29578f - 90.0f;
    dc->SetTransform(D2D1::Matrix3x2F::Rotation(degrees, {at.x + head.x, at.y + head.y}) * before);
    box(head.x - 4.5f, head.y - 3.5f, head.x + 4.5f, head.y + 3, 0xA9772E, 2);
    for (int k = -2; k <= 2; ++k) {
        const float f = static_cast<float>(k);
        line({head.x + f * 2.2f, head.y + 2}, {head.x + f * 5.8f, head.y + 14}, 3, k % 2 ? 0xD8B55A : 0xC79A3D);
    }
    dc->SetTransform(before);

    line({6, -30 + hop}, lowerPaw, 8, 0xFAF6F8);  // near arm over the handle
    dot(lowerPaw.x, lowerPaw.y, 4.5f, 4.5f, 0xFFFFFF);
    dot(upperPaw.x, upperPaw.y, 4, 4, 0xEDE5EA);

    // Petals flicked up by the forward stroke.
    if (push > 0.05f) {
        for (int i = 0; i < 3; ++i) {
            const float f = static_cast<float>(i);
            dot(head.x + 4 + f * 6, head.y - 6 - f * 4 - push * 4, 2.2f, 1.6f, squirrel ? 0xE6B93C : 0xFFC9DB, 0.9f * push);
        }
    }
}

}  // namespace

void drawRabbit(ID2D1DeviceContext* dc, Vec2 at, float stride) { drawSweeper(dc, at, stride, false); }
void drawSquirrel(ID2D1DeviceContext* dc, Vec2 at, float stride) { drawSweeper(dc, at, stride, true); }

void drawPlowButton(ID2D1DeviceContext* dc, const Rect& at) {
    // Just the truck, a little smaller than the one that drives past.
    const Vec2 truck{(at.l + at.r) * 0.5f, at.b - 2.0f};
    D2D1_MATRIX_3X2_F before;
    dc->GetTransform(&before);
    dc->SetTransform(D2D1::Matrix3x2F::Scale(0.7f, 0.7f, {truck.x, truck.y}) *
                     *D2D1::Matrix3x2F::ReinterpretBaseType(&before));
    drawPlow(dc, truck);
    dc->SetTransform(before);
}

}  // namespace snow
