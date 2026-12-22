#pragma once

enum class ShipAllegiance;

namespace flagshipCinematic {
inline constexpr float burstAt = 1.15f;
inline constexpr float duration = 3.4f;

// Draw over the live starfield and carrier wreck, in game coordinates.
void draw(ShipAllegiance defeated, float seconds);
}
