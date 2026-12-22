#pragma once
#include "campaignProfile.hpp"

namespace campaign {
inline constexpr Rectangle equipmentShopButton{540,17,315,48};
class MarketMenu {
public:
    // Return true only when a confirmed trade needs saving.
    bool update(Profile& profile, int vertical, bool click, Vector2 mouse);
    void draw(const Profile& profile) const;
private:
    int selected = 0;
    Trade side = Trade::Buy;
    int lots = 1, lastLots = 0;
};
}
