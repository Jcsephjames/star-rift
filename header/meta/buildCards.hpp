#pragma once
#include "riftEquipment.hpp"
#include "runModifiers.hpp"
#include <optional>

namespace riftBuild {
// A build card is a one-time unlock. Some join the ordinary draft pool,
// while those tied to a piece of gear use its upgrade slots.
struct Card {
    DraftCard draft;
    bool RunModifiers::*owned;
    std::optional<riftGear::Kind> item;
    const char* amount;
    const char* detail;
    const char* limit;
};

inline constexpr Card cards[] = {
    {{UPGRADE_MOMENTUM, "Momentum", "Melee damage per ram", UpgradeRarity::RARE},
     &RunModifiers::momentum, {}, "+15%", "Stack up to +75% melee damage", "Resets after 5s without a ram"},
    {{UPGRADE_VAMPIRIC_BLADES, "Vampiric Blades", "Hull per blade kill", UpgradeRarity::EPIC},
     &RunModifiers::vampiricBlades, riftGear::Kind::Blades, "+2 HP", "Orbital Blades", "Destroy ships to repair your hull"},
    {{UPGRADE_CHAIN_REACTION, "Chain Reaction", "Secondary blast damage", UpgradeRarity::EPIC},
     &RunModifiers::chainReaction, riftGear::Kind::Bomb, "50%", "Bomb kills trigger smaller blasts", "Each ship can set off another"},
    {{UPGRADE_SALVAGED_PAYLOAD, "Salvaged Payload", "Bomb refunded", UpgradeRarity::RARE},
     &RunModifiers::salvagedPayload, riftGear::Kind::Bomb, "+1", "Kill 3 or more ships with one bomb", "Chain reactions count toward 3"},
    {{UPGRADE_REDLINE, "Redline", "All damage dealt", UpgradeRarity::EPIC},
     &RunModifiers::redline, {}, "+35%", "While your hull is below 30%", "Lasers, melee and bombs"},
    {{UPGRADE_ADRENALINE, "Adrenaline", "Boost per ship kill", UpgradeRarity::RARE},
     &RunModifiers::adrenaline, {}, "+15", "Restores boost even during a stall", "Limited by your boost capacity"},
    {{UPGRADE_RELENTLESS, "Relentless", "Fire rate per ship kill", UpgradeRarity::EPIC},
     &RunModifiers::relentless, {}, "+5%", "Stack up to +50% fire rate", "Resets when your hull takes damage"},
};

inline const Card* find(int id) {
    if (id < UPGRADE_MOMENTUM) return nullptr;
    for (const auto& card : cards) if (card.draft.upgradeId == id) return &card;
    return nullptr;
}
bool eligible(const Card& card);
}
