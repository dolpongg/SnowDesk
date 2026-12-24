#pragma once
#include "win/renderer.h"

#include "core/new_year.h"
#include "core/santa.h"

namespace snow {

// Things that only come on certain days. Each is drawn only where it reaches into view.
// Draw Santa and the cranes before everything else: whatever lies in the covered areas is wiped, so they pass behind the windows.
void drawSanta(ID2D1DeviceContext* dc, const Santa& santa, const Rect& view, const std::vector<Rect>& covers);
// Presents come after the snow, in front of it but still behind the windows.
void drawGifts(ID2D1DeviceContext* dc, const Santa& santa, const Rect& view, const std::vector<Rect>& covers);
void drawCranes(ID2D1DeviceContext* dc, const Cranes& cranes, const Rect& view, const std::vector<Rect>& covers);
void drawMoney(ID2D1DeviceContext* dc, const MoneyFall& money, const Rect& view, const std::vector<Rect>& covers);
// Two children in hanbok with brooms; at is the bottom centre between them, x also moves their legs.
void drawSweepers(ID2D1DeviceContext* dc, Vec2 at);

}  // namespace snow
