#pragma once
#include <raylib.h>

namespace arcade3d {
// Draw a single drop inside an existing overhead pass. Size is the pickup
// radius in world units, shared with the original scrap sprite.
void drawScrap(Vector2 centre, float size, float rotationDegrees,
               float ageSeconds, float alpha, int amount);
}
