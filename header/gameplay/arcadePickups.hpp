#pragma once
#include <raylib.h>

namespace arena { enum class Pickup; }

namespace arcade3d {
Vector2 dropCentre(Vector2 position,arena::Pickup type);

// Draw one collectible inside an Overhead pass. The remaining lifetime
// drives both the idle motion and the fade, including during a draft.
void drawRepairCanister(Vector2 centre,float extent,Color tier,float remaining);
void drawBombRefill(Vector2 centre,float remaining);
}
