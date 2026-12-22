#pragma once
#include "campaignFaction.hpp"
#include "runHistory.hpp"
#include "shipHullArt.hpp"
#include <array>

namespace deckWrecks {
// Boss records are keyed by the refit's name. Several use the same hull as
// a playable ship, and Gilt Talon and Rook Prime even share a model.
struct Boss { const char* name; int hull; };
inline constexpr Boss tiers[][3] = {
    {{"Furnace",flight::art::furnaceId},{"Last Light",flight::art::lastLightId},{"Rook Prime",campaign::rook.id}},
    {{"Iron Edict",campaign::cinderHauler.id},{"Daybreak",campaign::boilerLance.id},{"Gilt Talon",campaign::rook.id}},
    {{"Rivet Sickle",7},{"Iron Caravan",8},{"Jackdaw Ace",campaign::jackdaw.id}}
};

inline int mostRecent(const Boss (&tier)[3]) {
    // The most recent credited kill stays in sight on the return flight.
    for(int i=0; const auto* run=GetRiftRunHistoryEntry(i); ++i)
        for(const auto& result:run->bossHistory.bosses)
            if(result.defeated>0)
                for(const auto& boss:tier) if(result.name==boss.name)return boss.hull;

    // Career records outlive the ten-flight log.
    int hull=-1,best=0;
    for(const auto& boss:tier) {
        const auto* record=GetRiftBossRecord(boss.name);
        if(record && record->defeated>best) {
            best=record->defeated;
            hull=boss.hull;
        }
    }
    return hull;
}
inline std::array<int,3> selection() {
    return {mostRecent(tiers[0]),mostRecent(tiers[1]),mostRecent(tiers[2])};
}
} // namespace deckWrecks
