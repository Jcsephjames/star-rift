#pragma once
#include <raylib.h>

struct Enemy;
namespace cosmox { struct Paint; }
namespace flight::hull { struct Pose; }

namespace arcade3d {
// Called in the same top-down 3D pass as the hangar hulls.
void drawKeel(int id, Matrix placement, Color tint, const cosmox::Paint* look=nullptr);
void drawBossFittings(const Enemy& ship, const flight::hull::Pose& body, Matrix placement, float time);
void drawFreighter(const Enemy& ship, const flight::hull::Pose& body, float time);
}
