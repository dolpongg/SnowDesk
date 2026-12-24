#include "win/renderer.h"

#include <algorithm>
#include <cmath>

#include "core/windows_model.h"
#include "win/festive.h"

namespace snow {
namespace {

constexpr float kSpriteSize = 12.0f;
constexpr float kSolidDepth = 6.0f;  // piles this deep are drawn at full strength
constexpr float kRimWidth = 1.0f;
constexpr int kSettledDraws = 30;  // about a second without a change

// Draws the flake picture and sets up batching.
bool makeFlakeSprite(Graphics& g) {
    ComPtr<ID2D1DeviceContext> dc;
    if (FAILED(g.d2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc))) return false;
    const auto props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
    const auto size = D2D1::SizeU(static_cast<UINT32>(kSpriteSize), static_cast<UINT32>(kSpriteSize));
    if (FAILED(dc->CreateBitmap(size, nullptr, 0, props, g.flake.ReleaseAndGetAddressOf()))) return false;
    ComPtr<ID2D1SolidColorBrush> shade, white;
    dc->CreateSolidColorBrush(D2D1::ColorF(0.50f, 0.62f, 0.80f, 0.35f), &shade);
    dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.92f), &white);
    if (!shade || !white) return false;
    const D2D1_POINT_2F middle{kSpriteSize / 2, kSpriteSize / 2};
    dc->SetTarget(g.flake.Get());
    dc->BeginDraw();
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    // A faint rim keeps flakes visible over white windows.
    dc->FillEllipse(D2D1::Ellipse(middle, 5.6f, 5.6f), shade.Get());
    dc->FillEllipse(D2D1::Ellipse(middle, 4.3f, 4.3f), white.Get());
    if (FAILED(dc->EndDraw())) return false;
    ComPtr<ID2D1DeviceContext3> batching;
    if (SUCCEEDED(dc.As(&batching))) batching->CreateSpriteBatch(g.sprites.ReleaseAndGetAddressOf());
    return true;
}

}  // namespace

bool Graphics::create() {
    pileShapes.clear();  // they belong to the old device
    // So little is drawn that the driver's own worker threads cost more than they save: a third of all the CPU time.
    const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS;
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
    for (const Flake& f : flakes) {
        const float half = f.size + 0.8f;
        if (f.pos.x + half < view.l || f.pos.x - half > view.r || f.pos.y + half < view.t ||
            f.pos.y - half > view.b) continue;
        if (isCovered(f.pos, half, covers)) continue;
        g.spots.push_back({f.pos.x - half, f.pos.y - half, f.pos.x + half, f.pos.y + half});
    }
    if (g.spots.empty()) return;
    ComPtr<ID2D1DeviceContext3> batching;
    if (g.sprites && SUCCEEDED(dc->QueryInterface(IID_PPV_ARGS(&batching)))) {
        const auto count = static_cast<UINT32>(g.spots.size());
        g.sprites->Clear();
        if (SUCCEEDED(g.sprites->AddSprites(count, g.spots.data(), nullptr, nullptr, nullptr,
                                            sizeof(D2D1_RECT_F), 0, 0, 0))) {
            // Sprite batches must be drawn without antialiasing; the picture has soft edges already.
            batching->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
            batching->DrawSpriteBatch(g.sprites.Get(), 0, count, g.flake.Get(),
                                      D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, D2D1_SPRITE_OPTIONS_NONE);
            batching->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            return;
        }
    }
    for (const D2D1_RECT_F& at : g.spots) dc->DrawBitmap(g.flake.Get(), at);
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
            // Left open so the rim is not drawn where the snow meets the window; the fill still closes it.
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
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

void drawPiles(Graphics& graphics, ID2D1DeviceContext* dc, const PileField& piles, const Rect& view) {
    ComPtr<ID2D1SolidColorBrush> fill, rim;
    dc->CreateSolidColorBrush(D2D1::ColorF(0.96f, 0.98f, 1.0f, 0.97f), &fill);
    dc->CreateSolidColorBrush(D2D1::ColorF(0.62f, 0.73f, 0.88f, 0.75f), &rim);
    if (!fill || !rim) return;
    ComPtr<ID2D1DeviceContext1> realizing;
    dc->QueryInterface(IID_PPV_ARGS(&realizing));
    const std::vector<Surface>& surfaces = piles.surfaces();
    // Piles that went away.
    std::erase_if(graphics.pileShapes, [&](const auto& kept) {
        return std::none_of(surfaces.begin(), surfaces.end(), [&](const Surface& s) { return s.id == kept.first; });
    });
    for (const Surface& s : surfaces) {
        if (s.right <= view.l || s.left >= view.r || s.y <= view.t || s.y - s.maxDepth - 1.0f >= view.b) continue;
        const std::vector<float>& columns = piles.columns(s.id);
        const float deepest = columns.empty() ? 0.0f : *std::max_element(columns.begin(), columns.end());
        if (deepest < 0.3f) continue;
        // Thin snow fades in, or it looks like a stray line along the window edge.
        const float strength = std::min(1.0f, deepest / kSolidDepth);
        fill->SetOpacity(strength);
        rim->SetOpacity(strength * strength);
        const uint64_t key = outlineKey(s, columns);
        Graphics::PileShape& shape = graphics.pileShapes[s.id];
        if (shape.key != key) {
            shape = {};
            shape.key = key;
            shape.path = buildPile(graphics.d2dFactory.Get(), s, columns);
        }
        if (shape.path && realizing && shape.draws < kSettledDraws && ++shape.draws == kSettledDraws) {
            // Straight lines only, so the tolerance does not matter.
            constexpr float kTolerance = D2D1_DEFAULT_FLATTENING_TOLERANCE;
            realizing->CreateFilledGeometryRealization(shape.path.Get(), kTolerance, &shape.fill);
            realizing->CreateStrokedGeometryRealization(shape.path.Get(), kTolerance, kRimWidth, nullptr, &shape.rim);
        }
        if (!shape.path) continue;
        if (shape.fill && shape.rim) {
            realizing->DrawGeometryRealization(shape.fill.Get(), fill.Get());
            realizing->DrawGeometryRealization(shape.rim.Get(), rim.Get());
        } else {
            dc->FillGeometry(shape.path.Get(), fill.Get());
            dc->DrawGeometry(shape.path.Get(), rim.Get(), kRimWidth);
        }
    }
}

void drawClumps(ID2D1DeviceContext* dc, const std::vector<Clump>& clumps, const std::vector<Rect>& covers) {
    ComPtr<ID2D1SolidColorBrush> white;
    dc->CreateSolidColorBrush(D2D1::ColorF(0.96f, 0.98f, 1.0f, 0.95f), &white);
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
    for (const Snowman& m : snowmen) {
        if (isBehind(snowmanRect(m), covers)) continue;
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

void drawPlowButton(ID2D1DeviceContext* dc, const Rect& at, bool kids) {
    // Just the truck, a little smaller than the one that drives past.
    const Vec2 truck{(at.l + at.r) * 0.5f, at.b - 2.0f};
    D2D1_MATRIX_3X2_F before;
    dc->GetTransform(&before);
    dc->SetTransform(D2D1::Matrix3x2F::Scale(0.7f, 0.7f, {truck.x, truck.y}) *
                     *D2D1::Matrix3x2F::ReinterpretBaseType(&before));
    if (kids) {
        drawSweepers(dc, truck);
    } else {
        drawPlow(dc, truck);
    }
    dc->SetTransform(before);
}

}  // namespace snow
