#include "capturedTech.hpp"
#include "classicRift.hpp"
#include "audio.hpp"
#include "bombs.hpp"
#include "enemies.hpp"
#include "factionPassives.hpp"
#include "game.hpp"
#include "globals.hpp"
#include "playtestLog.hpp"
#include "runModifiers.hpp"

namespace riftGear {
Capture capture;
namespace {
struct Reward {
    int wave;
    const RiftCaptain* leader;
    Kind item;
    const char* description;
};
constexpr Reward rewards[] = {
    {RIFT_BOSS_WAVE, &captainWard, Kind::Cloak, "Break enemy targeting and phase through incoming lasers."},
    {RIFT_BOSS_WAVE, &captainRusk, Kind::Siege, "Block lasers from the front, then release a charged shockwave."},
    {RIFT_BOSS_WAVE, &captainVex, Kind::Swarm, "Gather nearby scrap for 25% extra scrap and temporary shields."},
    {RIFT_ADMIRAL_WAVE, &captainKeel, Kind::Relay, "Arc lightning through up to three ships every 0.6 seconds."},
    {RIFT_ADMIRAL_WAVE, &captainHolt, Kind::Drive, "Fire 50% faster and deal double ram damage."},
    {RIFT_ADMIRAL_WAVE, &captainAsh, Kind::Siphon, "Drain a nearby ship to repair up to 2 hull HP every 0.5 seconds."},
};
bool pending = false;
bool captainClaimed = false, admiralClaimed = false;

void finish() {
    capture = {};
    game.cardDraftOpen = false;
    // A pickup on the kill frame can also have earned a normal draft.
    CheckCardDraftTrigger();
}

void dealSalvage() {
    capture.page = CapturePage::Salvage;
    capture.selection = 0;
    capture.openedAt = GetTime();
    capture.rewardCount = DealEquipmentUpgrades(capture.rewards.data());
    for (int i = 0; i < capture.rewardCount; ++i) {
        const auto& card = capture.rewards[i];
        LogPlaytestEvent("salvage_offered", GetUpgradeRarityName(card.rarity), card.title, card.upgradeId);
    }
}

void replace(int index) {
    auto& slot = rack.slots[index];
    if (contains(slot,Kind::Bomb)) {
        RemoveBombBay();
        // These modifiers all come from Bomb Bay cards, including Siege Payload's speed cost.
        runMods.blastTakenMult = runMods.blastDamageMult = runMods.speedPenaltyMult = 1;
        runMods.chainReaction = runMods.salvagedPayload = false;
    }
    if (contains(slot,Kind::Blades)) runMods.vampiricBlades = false;
    LogPlaytestEvent("equipment_replaced", name(slot), name(capture.item), slot.rank);
    // Only the binding and level transfer. Do not copy an active field or recharge timer.
    slot = {capture.item, slot.rank, captureBinding(index)};
    player.ship.boostTimer = std::min(player.ship.boostTimer,GetEffectiveBoostCapacity());
    RecordRunUpgrade(id(capture.item), UpgradeRarity::LEGENDARY);
}
}

const char* captureDescription(Kind type) {
    if (type == Kind::Phase) return "Pass through ships and rocks. Guns pause by default. Take heavy damage if Phase ends inside a hull or rock.";
    for (const auto& reward : rewards) if (reward.item == type) return reward.description;
    return "";
}

void resetCaptures() {
    capture = {};
    pending = captainClaimed = admiralClaimed = false;
}

bool captureOpen() { return capture.leader && !pending; }

void openPendingCapture() {
    if (!pending || IsCardDraftOpen() || game.gameOver) return;
    pending = false;
    capture.openedAt = GetTime();
    game.cardDraftOpen = true;
    PlaySfx(SfxId::LEGENDARY_DRAFT_OPEN);
}

void offerCapture(int wave, const RiftCaptain& leader) {
    const bool sample = wave == RIFT_WING_WAVE;
    if (classicRiftFight || game.gameOver || game.endlessMode || capture.leader) return;
    if (sample) {
        if (rack.prototype.type || player.life <= 0 || !factionPassives::active(ShipAllegiance::OUTCASTS)) return;
    } else if (!rack.enabled) return;
    for (const auto& reward : rewards) {
        if (reward.wave != (sample ? RIFT_BOSS_WAVE : wave) || reward.leader != &leader) continue;
        if (sample) {
            rack.prototype.type = reward.item;
            LogPlaytestEvent("prototype_captured",leader.callsign,name(reward.item),wave);
            return;
        }
        const bool admiral = wave == RIFT_ADMIRAL_WAVE;
        bool& claimed = admiral ? admiralClaimed : captainClaimed;
        if (claimed) return;
        claimed = true;
        capture = {&leader, reward.item, wave, admiral ? 2 : 1};
        pending = true;
        LogPlaytestEvent("equipment_captured", leader.name, name(reward.item), wave);
        openPendingCapture();
        return;
    }
}

int captureRank() {
    return capture.page == CapturePage::Replace ? rack.slots[capture.selection].rank
                                                : 1 + int(UpgradeRarity::LEGENDARY);
}

int captureBinding(int index) {
    if (index >= 0 && index < rack.count && rack.slots[index].button >= 0)
        return rack.slots[index].button;
    return nextBinding();
}

bool phaseOffered() {
    return capture.wave == RIFT_ADMIRAL_WAVE && !level(Kind::Phase);
}

void backCapture() {
    if (!captureOpen() || capture.page != CapturePage::Replace) return;
    if (capture.item == Kind::Phase) {
        for (const auto& reward : rewards)
            if (reward.wave == capture.wave && reward.leader == capture.leader) capture.item = reward.item;
    }
    capture.page = CapturePage::Offer;
    capture.selection = 0;
}

void chooseCapture(int index) {
    if (!captureOpen() || index < 0) return;
    switch (capture.page) {
        case CapturePage::Offer:
            if (phaseOffered() && index == (rack.count ? 2 : 1)) {
                capture.item = Kind::Phase;
                index = 0;
            }
            if (index == 1 && rack.count) {
                dealSalvage();
            } else if (index == 0 && rack.count == slotCount) {
                capture.page = CapturePage::Replace;
                capture.selection = 0;
            } else if (index == 0) {
                ApplyRunUpgrade(id(capture.item), UpgradeRarity::LEGENDARY);
                LogPlaytestEvent("equipment_installed", capture.leader->name, name(capture.item), captureRank());
                finish();
            } else return;
            break;
        case CapturePage::Replace:
            if (index >= rack.count) return;
            replace(index);
            finish();
            break;
        case CapturePage::Salvage: {
            if (index >= capture.rewardCount) return;
            const auto& card = capture.rewards[index];
            ApplyRunUpgrade(card.upgradeId, card.rarity);
            LogPlaytestEvent("salvage_chosen", GetUpgradeRarityName(card.rarity), card.title, card.upgradeId);
            // Rebuild eligibility after the pick, including one-time unlocks and caps.
            if (--capture.upgrades) dealSalvage();
            else finish();
            break;
        }
    }
    PlaySfx(SfxId::UPGRADE_SELECT);
}
}
