#pragma once
#include <raylib.h>

namespace campaign {
inline constexpr int mineContract = 3;
enum class Control { Neutral, Friendly, Rival };

namespace mine {
// The 1920px rig is centred on the hub, including its three docking rings.
inline constexpr Vector2 hub{1900,1300};
inline constexpr Vector2 sites[]{{1100,1300},{2300,740},{2300,1860}};
inline constexpr float radius = 124, shipmentSeconds = 12, takeoverSeconds = 1.5f;
inline constexpr int shipments = 5, reward = 500;

struct State {
    Control owner[3]{};
    Control lastShipment = Control::Neutral;
    bool contested[3]{};
    float takeover[3]{};
    float untilShipment = shipmentSeconds;
    int rivalScore = 0, wave = 0;
};
}
}
