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
extern Texture2D tieBomber;
extern Texture2D shiptwo;
extern Texture2D deathStar;
extern Texture2D furnaceExposed;

extern Texture2D starRift;
extern Texture2D collections;
extern Texture2D settings;
extern Texture2D selection;


enum class ShipStyle { Steampunk, Retro, Classic };
enum class RepairTier { Green, Blue, Purple, Gold, Count };
extern ShipStyle shipStyle;
Texture2D StyledShipTexture(Texture2D base);
Texture2D StyledBombTexture();
Texture2D StyledBombPickupTexture();
Texture2D StyledScrapTexture();
Texture2D StyledRepairTexture(RepairTier tier);
Texture2D StyledTitleTexture();
Texture2D StyledDraftCardTexture(int upgradeId);
void DrawCenteredSprite(Texture2D texture, Vector2 position, float extent, float rotation, Color tint);

extern Texture2D playerBoltTexture;
extern Texture2D enemyBoltTexture;

void LoadAllTextures();
void UnloadAllTextures();
