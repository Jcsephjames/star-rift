#pragma once

#include <raylib.h>

class FlightDeck;

namespace arcadeFlyby {
inline constexpr float duration = 3.4f;
void select(FlightDeck& deck, int ship);
void unload();
void drawLaunch(float elapsed);
void drawShip(Vector2 centre, float height, float elapsed, bool victory);
// Draw within the caller's UI coordinates.
void drawCelebration(Vector2 centre, float scale, float elapsed);
}
