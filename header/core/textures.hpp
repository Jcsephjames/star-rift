#pragma once
#include "raylib.h"

// Texture Variables
extern Texture2D falcon;
extern Texture2D xWing;
extern Texture2D yWing;
extern Texture2D tieFighter;
extern Texture2D deathFighter;
extern Texture2D starWarsFighterOne;
extern Texture2D shlasher;
extern Texture2D outcastShrike, outcastMagpie, outcastJackdaw, outcastRook;
extern Texture2D lifelineTexture;
// Shared with the standalone deck previews. Only flightCrew::load/unload owns these.
inline Texture2D wingIanPortrait, wingNellPortrait, wingKrailPortrait, wingHarkerPortrait;
inline Texture2D wingMoxPortrait, wingDacePortrait;
inline Texture2D captainRuskPortrait, captainWardPortrait, captainVexPortrait;
inline Texture2D admiralHoltPortrait, admiralKeelPortrait, admiralAshPortrait;
inline Texture2D pipPortrait, vossPortrait;
extern Texture2D tieBomber;
extern Texture2D shiptwo;
extern Texture2D deathStar;
extern Texture2D furnaceExposed;
extern Texture2D lastLightTexture;

extern Texture2D starRift;
extern Texture2D settings;


enum class ShipStyle { Modern, Steampunk, Retro, Classic };
enum class RepairTier { Green, Blue, Purple, Gold, Count };
extern ShipStyle shipStyle;
// The model view uses Modern's exact gameplay masks, hardpoints and effects.
// Keep it out of ShipStyle, which also indexes the four sprite atlases.
#ifdef STAR_RIFT_VITA
// Keep the known handheld frame budget by default. Opt in from Ship style.
inline constexpr bool defaultArcadeModels = false;
#else
inline constexpr bool defaultArcadeModels = true;
#endif
inline bool arcadeModels = defaultArcadeModels;
inline bool ArcadeModelsEnabled() {
    return arcadeModels && shipStyle == ShipStyle::Modern;
}
inline bool UsesFleetEffects(ShipStyle style = shipStyle) {
    return style == ShipStyle::Modern || style == ShipStyle::Steampunk;
}
Texture2D StyledShipTexture(Texture2D base, ShipStyle style = shipStyle);
Texture2D StyledBombTexture(ShipStyle style = shipStyle, bool hostile = false);
Texture2D StyledDecoyTexture(ShipStyle style = shipStyle);
Texture2D StyledBombPickupTexture(ShipStyle style = shipStyle);
Texture2D StyledScrapTexture();
Texture2D StyledRepairTexture(RepairTier tier);
Texture2D StyledTitleTexture();
Texture2D StyledDraftCardTexture(int upgradeId);
void DrawCenteredSprite(Texture2D texture, Vector2 position, float extent, float rotation, Color tint);

extern Texture2D playerBoltTexture;
extern Texture2D enemyBoltTexture;

void LoadAllTextures();
void UnloadAllTextures();
