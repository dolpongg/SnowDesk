#include "win/festive.h"

#include <cmath>
#include <initializer_list>

#include "core/windows_model.h"

namespace snow {
namespace {

bool overlap(const Rect& a, const Rect& b) { return a.l < b.r && a.r > b.l && a.t < b.b && a.b > b.t; }

// Simple coloured shapes, placed with a transform that is undone at the end.
class Painter {
public:
    explicit Painter(ID2D1DeviceContext* dc) : dc_(dc) {
        dc->GetTransform(&base_);
        dc->CreateSolidColorBrush(D2D1::ColorF(0xFFFFFF), &brush_);
    }
    ~Painter() { dc_->SetTransform(base_); }
    Painter(const Painter&) = delete;
    Painter& operator=(const Painter&) = delete;
    explicit operator bool() const { return brush_ != nullptr; }

    void place(const D2D1::Matrix3x2F& m) const {
        dc_->SetTransform(m * *D2D1::Matrix3x2F::ReinterpretBaseType(&base_));
    }
    void oval(float x, float y, float rx, float ry, UINT32 color, float alpha = 1.0f) const {
        brush_->SetColor(D2D1::ColorF(color, alpha));
        dc_->FillEllipse(D2D1::Ellipse({x, y}, rx, ry), brush_.Get());
    }
    void box(float l, float t, float r, float b, UINT32 color, float radius) const {
        brush_->SetColor(D2D1::ColorF(color));
        dc_->FillRoundedRectangle(D2D1::RoundedRect({l, t, r, b}, radius, radius), brush_.Get());
    }
    void line(Vec2 a, Vec2 b, float width, UINT32 color) const {
        brush_->SetColor(D2D1::ColorF(color));
        dc_->DrawLine({a.x, a.y}, {b.x, b.y}, brush_.Get(), width);
    }
    // A line with round ends.
    void limb(Vec2 a, Vec2 b, float width, UINT32 color) const {
        line(a, b, width, color);
        oval(a.x, a.y, width / 2, width / 2, color);
        oval(b.x, b.y, width / 2, width / 2, color);
    }
    void shape(std::initializer_list<Vec2> points, UINT32 color, UINT32 rim = 0) const {
        ComPtr<ID2D1Factory> factory;
        dc_->GetFactory(&factory);
        ComPtr<ID2D1PathGeometry> path;
        ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(factory->CreatePathGeometry(&path)) || FAILED(path->Open(&sink))) return;
        const Vec2* p = points.begin();
        sink->BeginFigure({p->x, p->y}, D2D1_FIGURE_BEGIN_FILLED);
        while (++p != points.end()) sink->AddLine({p->x, p->y});
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if (FAILED(sink->Close())) return;
        brush_->SetColor(D2D1::ColorF(color));
        dc_->FillGeometry(path.Get(), brush_.Get());
        if (!rim) return;
        brush_->SetColor(D2D1::ColorF(rim));
        dc_->DrawGeometry(path.Get(), brush_.Get(), 1.0f);
    }

private:
    ID2D1DeviceContext* dc_;
    D2D1_MATRIX_3X2_F base_;
    ComPtr<ID2D1SolidColorBrush> brush_;
};

constexpr UINT32 kInk = 0x2B2E36;

void crane(const Painter& paint, float wing) {
    constexpr UINT32 kRim = 0xA9B7CC;  // keeps the white visible over white pages
    // Shoulder, wrist and tip; the black feathers are along the back edge.
    auto spread = [&](float x, float up, UINT32 white) {
        const float w = -40.0f * up - 3.0f;
        const float t = -80.0f * up - 2.0f;
        paint.shape({{x - 17, -2}, {x - 30, w * 0.8f}, {x - 34, t * 0.9f}, {x - 17, t}, {x, w}, {x - 4, -2}}, kInk);
        paint.shape({{x - 14, -2}, {x - 22, w * 0.85f}, {x - 15, t * 0.86f}, {x + 7, w}, {x + 13, -3}}, white, kRim);
    };
    paint.line({-20, 1}, {-60, 7}, 2.0f, 0x4A4E57);
    paint.line({-20, 3}, {-59, 10}, 2.0f, 0x4A4E57);
    spread(8, wing * 0.9f + 0.06f, 0xDCE4F0);
    paint.oval(-22, -1, 11, 5.5f, kInk);
    paint.oval(0, 0, 24, 8.6f, kRim);
    paint.oval(0, 0, 23, 7.7f, 0xFFFFFF);
    paint.limb({19, -2}, {33, -9}, 6.5f, 0xFFFFFF);
    paint.limb({28, -7}, {47, -11}, 5, kInk);
    paint.oval(50, -12, 5, 4.4f, 0xFFFFFF);
    paint.line({53, -12}, {63, -10}, 2.4f, 0x9A8F5A);
    paint.oval(50.5f, -15, 3.8f, 2.2f, 0xE0312F);
    paint.oval(52, -12, 1.0f, 1.0f, kInk);
    spread(4, wing, 0xFFFFFF);
}

// One child facing right, feet at (x, 0). step swings the legs and the broom.
void child(const Painter& paint, float x, bool girl, float step) {
    const float swing = std::sin(step);
    const float y = -std::fabs(std::cos(step)) * 1.5f;  // a little bounce
    auto p = [&](float px, float py) { return Vec2{x + px, y + py}; };
    constexpr UINT32 kSkin = 0xFFDDBF, kSkinDark = 0xF2C39E, kHair = 0x2A2320;
    // Shoes stay on the ground.
    paint.oval(x - 4 + swing * 4, -2.5f, 5, 2.7f, girl ? 0xE88FA8 : 0x3F6FB5);
    paint.oval(x + 5 - swing * 4, -2.5f, 5, 2.7f, girl ? 0xE88FA8 : 0x3F6FB5);
    if (girl) {  // the long plait with its ribbon, behind her
        paint.limb(p(-10, -40), p(-14 - swing, -25), 4.5f, kHair);
        paint.shape({p(-14 - swing, -26), p(-19 - swing, -15), p(-10 - swing, -16)}, 0xE0312F);
        paint.shape({p(-6, -29), p(7, -29), p(14, -4), p(-13, -4)}, 0xD8344A);  // red skirt
        paint.shape({p(-1, -29), p(2, -29), p(4, -4), p(-3, -4)}, 0xC22840);
        paint.box(x - 13, y - 7, x + 14, y - 3.5f, 0xF2C14E, 1.5f);
        paint.box(x - 8, y - 34, x + 8, y - 24, 0xFFE27A, 4);  // yellow jacket
    } else {
        paint.limb(p(-3, -15), p(-4 + swing * 4, -6), 9, 0xB9C9E8);  // baggy trousers
        paint.limb(p(3, -15), p(5 - swing * 4, -6), 9, 0xCBD8F2);
        paint.box(x - 9, y - 34, x + 9, y - 14, 0x8FD0E8, 5);  // pale blue jacket
        paint.box(x - 9, y - 33, x + 9, y - 17, 0x2F4FA3, 4);  // blue vest
        paint.line(p(4, -32), p(4, -18), 1.6f, 0xF2C14E);
    }
    // The broom, held in both hands.
    const Vec2 top = p(7, -36);
    const Vec2 foot{x + 25 + swing * 7, -9};
    paint.line({top.x, top.y}, {foot.x, foot.y}, 2.6f, 0xA9773F);
    paint.shape({{foot.x - 3.5f, foot.y - 2}, {foot.x + 3.5f, foot.y - 2}, {foot.x + 10 + swing * 2, 0}, {foot.x - 7 + swing * 2, 0}},
                0xD9AE5F);
    paint.line({foot.x - 3.5f, foot.y - 1}, {foot.x + 3.5f, foot.y - 1}, 2.4f, 0xD93A3A);
    const Vec2 hand{top.x + (foot.x - top.x) * 0.38f, top.y + (foot.y - top.y) * 0.38f};
    if (girl) {  // rainbow-striped sleeve
        constexpr UINT32 kStripes[] = {0xE0312F, 0xF2C14E, 0x3FA35B, 0x3B7DDB, 0xF7F7F7};
        const Vec2 from = p(1, -30);
        for (int i = 0; i < 5; ++i) {
            const float a = static_cast<float>(i) / 5.0f, b = static_cast<float>(i + 1) / 5.0f;
            paint.line({from.x + (hand.x - from.x) * a, from.y + (hand.y - from.y) * a},
                       {from.x + (hand.x - from.x) * b, from.y + (hand.y - from.y) * b}, 7, kStripes[i]);
        }
        paint.line(p(3, -33), p(6, -22), 1.8f, 0xE0312F);  // the ribbon of the jacket
    } else {
        paint.limb(p(0, -29), hand, 6.5f, 0x8FD0E8);
    }
    paint.oval(hand.x, hand.y, 3, 3, kSkin);
    // Head.
    const Vec2 head = p(1, -46);
    if (girl) {
        paint.oval(head.x - 1, head.y - 1, 12.5f, 12.5f, kHair);
        paint.oval(head.x + 2, head.y + 2, 10.5f, 9.8f, kSkin);
        paint.shape({{head.x - 9, head.y - 3}, {head.x + 3, head.y - 11}, {head.x + 12, head.y - 3}, {head.x + 5, head.y - 5}}, kHair);
        paint.oval(head.x - 6, head.y - 9, 3, 2.6f, 0xE0312F);
    } else {
        // A black hood with a gold band.
        paint.shape({{head.x - 12, head.y - 2}, {head.x - 16, head.y + 14}, {head.x - 5, head.y + 12}}, kInk);
        paint.oval(head.x - 1, head.y - 1, 13, 13, kInk);
        paint.oval(head.x + 2.5f, head.y + 2, 10, 9.6f, kSkin);
        paint.shape({{head.x - 10, head.y - 4}, {head.x + 1, head.y - 13}, {head.x + 12, head.y - 5}, {head.x + 3, head.y - 6}}, kInk);
        paint.line({head.x - 7, head.y - 6.5f}, {head.x + 11, head.y - 6}, 2, 0xF2C14E);
    }
    paint.oval(head.x + 3, head.y + 2, 1.4f, 1.8f, kInk);
    paint.oval(head.x + 9, head.y + 2, 1.4f, 1.8f, kInk);
    paint.oval(head.x, head.y + 5.5f, 2.2f, 1.5f, 0xF79C94);
    paint.oval(head.x + 11, head.y + 5.5f, 1.6f, 1.4f, 0xF79C94);
    paint.oval(head.x + 6, head.y + 6.5f, 1.8f, 1.2f, 0xC9524A);
    paint.oval(head.x + 6.5f, head.y + 4.2f, 0.9f, 0.7f, kSkinDark);
    // Snow flying off the broom.
    for (int i = 0; i < 4; ++i) {
        const float n = static_cast<float>(i);
        const float fly = std::fmod(step * 0.32f + n * 0.25f, 1.0f);
        const float r = 2.8f * (1.0f - fly) + 0.6f;
        const Vec2 at{foot.x + 8 + fly * 13, -3 - std::sin(fly * 3.14159f) * (6 + n * 2)};
        paint.oval(at.x, at.y, r + 0.7f, r + 0.7f, 0xA9BBD8);
        paint.oval(at.x, at.y, r, r, 0xF7FAFF);
    }
}

void present(ID2D1DeviceContext* dc, const Painter& paint, const Gift& g) {
    struct Colours { UINT32 paper, ribbon; };
    constexpr Colours kPapers[] = {{0xE23B3B, 0xFFE08A}, {0x2F9E56, 0xFFFFFF}, {0x3B7DDB, 0xFFE08A}, {0xF2B632, 0xD93A3A}};
    const Colours c = kPapers[g.kind % 4];
    const float size = g.landed >= 0 ? g.scale() : 1.0f;
    const float swing = g.landed >= 0 ? 0.0f : std::sin(g.pos.y * 0.03f + static_cast<float>(g.kind)) * 8.0f;
    paint.place(D2D1::Matrix3x2F::Scale(size, size) * D2D1::Matrix3x2F::Rotation(swing, {0, -60}) *
                D2D1::Matrix3x2F::Translation(g.pos.x, g.pos.y));
    if (g.landed < 0) {
        for (float x : {-16.0f, 0.0f, 16.0f}) {
            paint.line({x, -47}, {0, -24}, 1.0f, 0x8A94A6);
        }
        dc->PushAxisAlignedClip({-20, -66, 20, -46}, D2D1_ANTIALIAS_MODE_ALIASED);
        paint.oval(0, -46, 19, 18, 0xE2574C);
        paint.oval(0, -46, 11, 18, 0xFFFFFF);
        paint.oval(0, -46, 4, 18, 0xE2574C);
        dc->PopAxisAlignedClip();
    }
    paint.box(-12, -20, 12, 0, c.paper, 2);
    paint.box(-2.5f, -20, 2.5f, 0, c.ribbon, 0);
    paint.box(-14, -24, 14, -17, c.paper, 2);
    paint.box(-2.5f, -24, 2.5f, -17, c.ribbon, 0);
    paint.oval(-5, -26, 5, 3, c.ribbon);
    paint.oval(5, -26, 5, 3, c.ribbon);
}

void paintSanta(ID2D1DeviceContext* dc, const Santa& santa) {
    const Painter paint(dc);
    if (!paint) return;
    const Vec2 at = santa.pos();
    const float t = santa.time();
    // Drawn facing right and mirrored for the way back.
    paint.place(D2D1::Matrix3x2F::Scale(santa.facing(), 1.0f) * D2D1::Matrix3x2F::Translation(at.x, at.y));
    for (int i = 0; i < 6; ++i) {  // stardust behind them
        const float n = static_cast<float>(i);
        const float twinkle = 0.55f + 0.45f * std::sin(t * 9.0f + n * 2.3f);
        paint.oval(-46 - n * 7, 4 + std::sin(t * 4.0f + n * 1.7f) * 12, 2.6f - n * 0.25f, 2.6f - n * 0.25f, 0xFFD23F, twinkle);
    }
    const float stride = std::sin(t * 9.0f);
    auto leg = [&](float x, float swing, UINT32 color) {
        const Vec2 knee{x + swing * 9, 20};
        const Vec2 hoof{x + swing * 17, 33 - std::fabs(swing) * 4};
        paint.limb({x, 8}, knee, 7, color);
        paint.limb(knee, hoof, 5, color);
        paint.oval(hoof.x, hoof.y + 1, 4, 3, 0x3A2A20);
    };
    leg(24, -stride, 0x7A4C28);  // far legs
    leg(-22, stride, 0x7A4C28);
    // The sack of presents.
    paint.box(-46, -62, -32, -48, 0x2F9E56, 2);
    paint.box(-40.5f, -62, -37.5f, -48, 0xFFE08A, 0);
    paint.box(-31, -58, -20, -46, 0x3B7DDB, 2);
    paint.oval(-33, -32, 19, 21, 0xB98A4E);
    paint.oval(-35, -34, 15, 17, 0xCDA066);
    paint.limb({-43, -49}, {-22, -48}, 4, 0x8A6234);
    // Rudolph.
    paint.oval(-38, -5, 6, 5, 0xF3E6D6);
    paint.oval(0, 0, 38, 17, 0x9A6233);
    paint.oval(0, 7, 28, 8, 0xB98352);
    paint.limb({28, -4}, {43, -28}, 15, 0x9A6233);
    paint.limb({41, -43}, {33, -63}, 3.5f, 0x6B4A2F);
    paint.limb({37, -53}, {28, -55}, 3, 0x6B4A2F);
    paint.limb({49, -44}, {52, -65}, 3.5f, 0x6B4A2F);
    paint.limb({51, -55}, {60, -60}, 3, 0x6B4A2F);
    paint.limb({40, -39}, {31, -42}, 6, 0x7A4C28);
    paint.oval(50, -35, 15, 11, 0x9A6233);
    paint.oval(61, -31, 10, 7.5f, 0xC99767);
    paint.oval(53, -39, 2.3f, 2.8f, 0x23252B);
    paint.oval(53.7f, -40, 0.8f, 0.9f, 0xFFFFFF);
    const float glow = 0.22f + 0.10f * std::sin(t * 5.0f);
    paint.oval(69, -34, 10, 10, 0xFF3B30, glow);
    paint.oval(69, -34, 5.5f, 5.5f, 0xFF2D2D);
    paint.oval(67.5f, -36, 1.6f, 1.4f, 0xFFC9C4);
    paint.limb({29, -13}, {42, -7}, 4, 0xD93A3A);
    paint.oval(37, -5, 4, 4, 0xFFD23F);
    leg(17, stride, 0x9A6233);  // near legs
    leg(-28, -stride, 0x9A6233);
    // Santa.
    paint.oval(-5, -30, 17, 20, 0xD93A3A);
    paint.limb({-4, -16}, {11, 0}, 11, 0xC22F2F);
    paint.limb({12, 5}, {19, 8}, 8, 0x2E3138);
    paint.box(6, -4, 18, 2, 0xFFFFFF, 3);
    paint.box(-21, -25, 11, -20, 0x2E3138, 2);
    paint.box(-1, -27, 7, -18, 0xFFD23F, 1.5f);
    // The reins, then the arm that holds them.
    paint.line({23, -31}, {57, -28}, 1.8f, 0xD93A3A);
    paint.limb({-2, -39}, {17, -32}, 9, 0xC22F2F);
    paint.oval(18, -32, 4, 5.5f, 0xFFFFFF);
    paint.oval(23, -31, 4.5f, 4.5f, 0x2F9E56);
    paint.oval(0, -57, 12, 12, 0xFFD9B8);
    paint.oval(1, -48, 12, 10, 0xDDE3EC);
    paint.oval(2, -49, 11, 9, 0xFFFFFF);
    paint.oval(-9, -55, 4.5f, 7, 0xFFFFFF);
    paint.oval(6, -54, 6, 2.8f, 0xF1F4F9);
    paint.oval(9, -57, 3, 2.6f, 0xF0A58C);
    paint.oval(4, -60.5f, 1.5f, 1.9f, 0x23252B);
    const float flap = std::sin(t * 7.0f) * 2.5f;
    paint.limb({-1, -71}, {-3, -76}, 17, 0xD93A3A);
    paint.limb({-5, -79}, {-13, -83 + flap * 0.4f}, 10, 0xD93A3A);
    paint.limb({-13, -83 + flap * 0.4f}, {-21, -80 + flap}, 6, 0xD93A3A);
    paint.oval(-24, -78 + flap, 4.8f, 4.8f, 0xFFFFFF);
    paint.box(-13, -71, 12, -64, 0xFFFFFF, 3.5f);
}

// Clears the covered areas again where something was just drawn, as if it had passed behind the windows.
void wipeCovered(ID2D1DeviceContext* dc, const std::vector<Rect>& places, const std::vector<Rect>& covers) {
    for (const Rect& w : covers) {
        bool touched = false;
        for (const Rect& place : places) touched = touched || overlap(place, w);
        if (!touched) continue;
        dc->PushAxisAlignedClip({w.l, w.t, w.r, w.b}, D2D1_ANTIALIAS_MODE_ALIASED);
        dc->Clear(D2D1::ColorF(0, 0, 0, 0));
        dc->PopAxisAlignedClip();
    }
}

}  // namespace

void drawSanta(ID2D1DeviceContext* dc, const Santa& santa, const Rect& view, const std::vector<Rect>& covers) {
    if (!santa.flying()) return;
    const Rect place = santaRect(santa.pos());
    if (!overlap(place, view)) return;
    paintSanta(dc, santa);
    wipeCovered(dc, {place}, covers);
}

void drawGifts(ID2D1DeviceContext* dc, const Santa& santa, const Rect& view, const std::vector<Rect>& covers) {
    if (santa.gifts().empty()) return;
    const Painter paint(dc);
    if (!paint) return;
    for (const Gift& g : santa.gifts()) {
        constexpr float kSwing = 10.0f;  // room for swinging to and fro
        const Rect r = giftRect(g);
        const Rect place{r.l - kSwing, r.t - kSwing, r.r + kSwing, r.b + kSwing};
        if (!overlap(place, view)) continue;
        // The snow is already there, so nothing may be wiped: only the parts outside the windows are drawn.
        for (const Rect& part : uncovered(place, covers)) {
            paint.place(D2D1::Matrix3x2F::Identity());
            dc->PushAxisAlignedClip({part.l, part.t, part.r, part.b}, D2D1_ANTIALIAS_MODE_ALIASED);
            present(dc, paint, g);
            dc->PopAxisAlignedClip();
        }
    }
}

void drawCranes(ID2D1DeviceContext* dc, const Cranes& cranes, const Rect& view, const std::vector<Rect>& covers) {
    std::vector<Rect> places;
    {
        const Painter paint(dc);
        if (!paint) return;
        for (const Crane& c : cranes.all()) {
            const Rect place = craneRect(c);
            if (!overlap(place, view)) continue;
            places.push_back(place);
            // Drawn facing right and mirrored for the way back.
            paint.place(D2D1::Matrix3x2F::Scale(cranes.facing() * c.size, c.size) *
                        D2D1::Matrix3x2F::Translation(c.pos.x, c.pos.y));
            crane(paint, c.wing);
        }
    }
    wipeCovered(dc, places, covers);
}

void drawMoney(ID2D1DeviceContext* dc, const MoneyFall& money, const Rect& view, const std::vector<Rect>& covers) {
    if (money.all().empty()) return;
    const Painter paint(dc);
    if (!paint) return;
    for (const Money& m : money.all()) {
        constexpr float kRoom = 14.0f;
        if (!overlap({m.pos.x - kRoom, m.pos.y - kRoom, m.pos.x + kRoom, m.pos.y + kRoom}, view)) continue;
        if (isCovered(m.pos, kRoom, covers)) continue;
        // Turning over as it falls: squeezed one way, never quite to a line.
        const float turn = 0.35f + 0.65f * std::fabs(std::cos(m.phase * (m.coin ? 1.3f : 0.8f)));
        const auto to = D2D1::Matrix3x2F::Translation(m.pos.x, m.pos.y);
        if (m.coin) {  // an old brass coin with a square hole
            paint.place(D2D1::Matrix3x2F::Scale(turn, 1.0f) * D2D1::Matrix3x2F::Rotation(std::sin(m.phase) * 15.0f) * to);
            paint.oval(0, 0, 8.5f, 8.5f, 0x9C6B1E);
            paint.oval(0, 0, 7.4f, 7.4f, 0xE8B642);
            paint.oval(0, 0, 5.6f, 5.6f, 0xCF9A2E);
            paint.box(-2.4f, -2.4f, 2.4f, 2.4f, 0x7A5216, 0.4f);
        } else {
            paint.place(D2D1::Matrix3x2F::Scale(1.0f, turn) * D2D1::Matrix3x2F::Rotation(std::sin(m.phase) * 28.0f) * to);
            paint.box(-12, -6.5f, 12, 6.5f, 0x3E8E62, 1.2f);
            paint.box(-11, -5.5f, 11, 5.5f, 0xA9DDB9, 0.8f);
            paint.box(-9.5f, -4.2f, -4, 4.2f, 0xD9F2DF, 0.6f);
            paint.oval(4, 0, 3.6f, 3.9f, 0x5DB081);
            paint.oval(4, 0, 2.0f, 2.3f, 0xD9F2DF);
        }
    }
}

void drawSweepers(ID2D1DeviceContext* dc, Vec2 at) {
    const Painter paint(dc);
    if (!paint) return;
    paint.place(D2D1::Matrix3x2F::Translation(at.x, at.y));
    // Offset so they do not sweep in step.
    child(paint, -42, true, at.x * 0.07f + 1.8f);
    child(paint, 8, false, at.x * 0.07f);
}

}  // namespace snow
