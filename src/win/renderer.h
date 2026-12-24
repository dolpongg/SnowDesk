#pragma once
#include <d2d1_3.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include <map>
#include <vector>

#include "core/pile.h"
#include "core/play.h"
#include "core/snowfall.h"
#include "core/snowman.h"

namespace snow {

using Microsoft::WRL::ComPtr;

// Devices shared by every overlay.
struct Graphics {
    ComPtr<ID3D11Device> d3d;
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIFactory2> factory;
    ComPtr<ID2D1Factory1> d2dFactory;
    ComPtr<ID2D1Device> d2d;
    ComPtr<IDCompositionDevice> comp;
    ComPtr<ID2D1Bitmap1> flake;       // one flake, drawn once and stamped many times
    ComPtr<ID2D1SpriteBatch> sprites;  // null where Direct2D cannot batch
    std::vector<D2D1_RECT_F> spots;
    // Each pile, rebuilt only when its look changes (key from outlineKey). The realizations are the
    // finished triangles kept on the GPU, which spare working the outline out every frame. Making them
    // costs several frames' worth, so only a pile that has stopped changing gets them.
    struct PileShape {
        uint64_t key = 0;
        ComPtr<ID2D1PathGeometry> path;
        int draws = 0;  // since it last changed
        ComPtr<ID2D1GeometryRealization> fill, rim;
    };
    std::map<uint64_t, PileShape> pileShapes;
    bool create();
};

// Only the flakes inside view and clear of the covering windows are drawn.
void drawFlakes(Graphics& graphics, ID2D1DeviceContext* dc, const std::vector<Flake>& flakes, const Rect& view,
                const std::vector<Rect>& covers);
// Only the piles that reach into view are drawn.
void drawPiles(Graphics& graphics, ID2D1DeviceContext* dc, const PileField& piles, const Rect& view);
void drawClumps(ID2D1DeviceContext* dc, const std::vector<Clump>& clumps, const std::vector<Rect>& covers);
// at is the bottom centre of the truck.
void drawPlow(ID2D1DeviceContext* dc, Vec2 at);
void drawBalls(ID2D1DeviceContext* dc, const std::vector<Ball>& balls, const std::vector<Rect>& covers);
void drawSnowmen(ID2D1DeviceContext* dc, const std::vector<Snowman>& snowmen,
                 const std::vector<Rect>& covers = {});
// kids: the children with brooms stand there in place of the truck.
void drawPlowButton(ID2D1DeviceContext* dc, const Rect& at, bool kids = false);

}  // namespace snow
