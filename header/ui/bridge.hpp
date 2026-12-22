#pragma once
#include "campaignProfile.hpp"

class FlightDeck;
namespace campaign {
inline constexpr int missionsStation=0, fleetStation=1, researchStation=2,
                     marketStation=3, commanderStation=4, stationCount=5;
inline constexpr Rectangle raiderHuntButton{1136,208,270,84};
class StarRift;
class Bridge {
    Texture2D sky{};
    RenderTexture2D portraits[playableFactionCount][pilotCount]{};
public:
    // Render once at startup, outside the game's main render target.
    void loadPilotPortraits();
    Texture2D pilotPortrait(Faction faction,int pilot) const;
    void drawSky(const StarRift& rift);
    void draw(FlightDeck& deck, const Profile& p, bool portrait, int console, const StarRift& rift,
              int pilot = -1);
    void unload();
};
void drawBridgeControls(const Profile& p,int station,int slot);
int bridgeAt(Vector2 point);
}
