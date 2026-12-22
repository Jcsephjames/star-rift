#pragma once
#include <raylib.h>

namespace riftGear { struct Rack; }
namespace cosmox { struct Paint; }

namespace arcade3d {
// Draw in the same orthographic pass and GLB transform as the hull. A null
// rack still has the ship's stock guns and engines. Thrust and recoil are 0..1.
void drawFittings(int shipId, Matrix placement, const riftGear::Rack* equipment,
                  float time, float thrust, float recoil, Color tint, Color exhaust,
                  const cosmox::Paint* look=nullptr);
}
