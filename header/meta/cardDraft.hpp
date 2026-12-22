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
// 44–69 are saved equipment and equipment-upgrade IDs.
inline constexpr int UPGRADE_MOMENTUM = 70;
inline constexpr int UPGRADE_VAMPIRIC_BLADES = 71;
inline constexpr int UPGRADE_CHAIN_REACTION = 72;
inline constexpr int UPGRADE_SALVAGED_PAYLOAD = 73;
inline constexpr int UPGRADE_REDLINE = 74;
inline constexpr int UPGRADE_ADRENALINE = 75;
inline constexpr int UPGRADE_RELENTLESS = 76;

void DrawUpgradeIcon(int upgradeId, Vector2 center, float size, Color color);
namespace riftGear { struct Slot; }
void DrawEquipmentSlotIcon(const riftGear::Slot& slot, Vector2 center, float size, Color color);

int DealEquipmentUpgrades(DraftCard* cards);
void DrawDraftCard(const DraftCard& card, Rectangle r, bool selected);
void InitCardDraft();
void ResetCardDraftMilestone();
bool IsCardDraftOpen();
bool IsLegendaryDraftOpen();
int GetNextDraftScrapTarget();
// Cumulative Arcade target, looking past the card currently being chosen.
int GetNextUpgradeTotal();
void CheckCardDraftTrigger();
void OpenAcademyFusionDraft();
void UpdateCardDraft();
void DrawCardDraft();

#endif
