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
#include "core/season.h"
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
    ComPtr<ID2D1Bitmap1> flake;       // atlas of everything that falls, drawn once and stamped many times
    ComPtr<ID2D1SpriteBatch> sprites;  // null where Direct2D cannot batch
    std::vector<D2D1_RECT_F> spots;
    std::vector<D2D1_RECT_U> sources;  // where each spot's picture is on the atlas
    std::vector<D2D1_MATRIX_3X2_F> transforms;  // turn + move of each spot
    // Outline of each pile, rebuilt only when its look changes (key from outlineKey).
    struct PileShape { uint64_t key = 0; ComPtr<ID2D1PathGeometry> path; };
    std::map<uint64_t, PileShape> pileShapes;
    bool create();
};

// Only the flakes inside view and clear of the covering windows are drawn.
void drawFlakes(Graphics& graphics, ID2D1DeviceContext* dc, const std::vector<Flake>& flakes, const Rect& view,
                const std::vector<Rect>& covers);
// What lies on the ground takes its colour from the season: snow, petals or rain water.
void drawPiles(Graphics& graphics, ID2D1DeviceContext* dc, const PileField& piles, Season season);
void drawClumps(ID2D1DeviceContext* dc, const std::vector<Clump>& clumps, const std::vector<Rect>& covers,
                Season season);
// at is the bottom centre of the truck.
void drawPlow(ID2D1DeviceContext* dc, Vec2 at);
// at is where the bear's feet touch the floor, centred; stride drives the swing of arms and legs.
void drawBear(ID2D1DeviceContext* dc, Vec2 at, float stride);
void drawRabbit(ID2D1DeviceContext* dc, Vec2 at, float stride);
void drawSquirrel(ID2D1DeviceContext* dc, Vec2 at, float stride);
void drawBalls(ID2D1DeviceContext* dc, const std::vector<Ball>& balls, const std::vector<Rect>& covers);
void drawSnowmen(ID2D1DeviceContext* dc, const std::vector<Snowman>& snowmen,
                 const std::vector<Rect>& covers = {});
void drawPlowButton(ID2D1DeviceContext* dc, const Rect& at);

}  // namespace snow
