#pragma once
#ifndef CARD_DRAFT_HPP
#define CARD_DRAFT_HPP

#include <raylib.h>

#define CARD_DRAFT_COUNT 4
#define SCRAP_PER_DRAFT 100
#define SCRAP_MILESTONE_STEP 10

enum class UpgradeRarity {
    COMMON,
    RARE,
    EPIC,
    LEGENDARY
};

struct DraftCard {
    int upgradeId;
    const char* title;
    const char* description;
    UpgradeRarity rarity;
};

Color GetUpgradeRarityColor(UpgradeRarity rarity);
const char* GetUpgradeRarityName(UpgradeRarity rarity);
const char* GetUpgradeTitle(int upgradeId);
inline constexpr int UPGRADE_BRAKE_BARRAGE = 32;
inline constexpr int UPGRADE_RANGE_OPTICS = 33;
inline constexpr int UPGRADE_RANGE_LENS = 34;
inline constexpr int UPGRADE_RANGE_ARRAY = 35;
inline constexpr int UPGRADE_RANGE_HORIZON = 36;
inline constexpr int UPGRADE_BOMB_RACK = 37;
inline constexpr int UPGRADE_BOMB_BAY = 38;
inline constexpr int UPGRADE_BLAST_LINING = 39;
inline constexpr int UPGRADE_BLAST_SHIELDING = 40;
inline constexpr int UPGRADE_COMPOSITE_PLATING = 41;
inline constexpr int UPGRADE_ADAPTIVE_ARMOUR = 42;
inline constexpr int UPGRADE_SIEGE_PAYLOAD = 43;

void DrawUpgradeIcon(int upgradeId, Vector2 center, float size, Color color);

void InitCardDraft();
void ResetCardDraftMilestone();
bool IsCardDraftOpen();
bool IsLegendaryDraftOpen();
int GetNextDraftScrapTarget();
void CheckCardDraftTrigger();
void UpdateCardDraft();
void DrawCardDraft();
void DrawActiveBuildSummary(int x, int y);

#endif
