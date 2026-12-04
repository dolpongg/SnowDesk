#pragma once
#include <vector>

#include "core/pile.h"

namespace snow {

// How long to wait before asking the shell for desktop icons again.
unsigned iconQueryDelayMs(unsigned lastQueryMs);

// Whether anything on this screen can be seen: bare desktop in the work area, snow lying on a
// visible surface, or one of the things (snowman, ball, plow, falling lump) drawn there.
// A bare desktop counts only while something is falling (flakes, petals, leaves or rain).
bool screenNeedsDrawing(const Screen& screen, const std::vector<Rect>& covers, const PileField& piles,
                        const std::vector<Rect>& things, bool somethingFalls = true);

// Where a floor line is hidden (by a maximized window), what falls would drop on through the taskbar
// to the screen edge. These strips, from the floor line down, are to be kept clear of falling things.
std::vector<Rect> hiddenFloorStrips(const PileField& piles, const std::vector<Screen>& screens);

// Rounds a rectangle outward to a grid, so a thing that moves a few pixels keeps the same shape.
Rect snapOut(const Rect& r, float grid);

// Whether the clickable shape may be changed again, given the time since the last change.
// Every change makes the shell recompose the screen, so they are spaced out.
bool inputReshapeDue(unsigned sinceLastMs);

struct FrameState {
    bool resting;     // locked, asleep, monitors off, or nothing to show
    bool onBattery;
    bool fastMotion;  // a ball or a plow is moving
    int screens = 1;  // monitors being drawn; each one costs a full-screen redraw
};

// Frames per second to draw.
int frameRate(const FrameState& state);

}  // namespace snow
