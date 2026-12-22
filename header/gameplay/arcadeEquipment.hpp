#pragma once
#include "equipment.hpp"
#include "shipSelection.hpp"

namespace arcade {
// Read and preserve pre-draft loadouts for saves shared with older builds.
using campaign::Module;
inline constexpr Module equipment[]{Module::Drones, Module::Laser, Module::Shield,
                                    Module::Tractor, Module::Salvage};
inline std::array<campaign::Loadout, MAX_SHIPS> loadouts{};

constexpr int reactorCapacity(int type) {
    for (const auto& roster : campaign::rosters)
        for (const auto* craft : roster.craft)
            if (craft && craft->id == type) return craft->baseReactor();
    // Arcade-only ships use the standard 100 HP (medium) hull.
    return campaign::CampaignCraft::reactorFor(campaign::CampaignCraft::Class::Medium);
}

inline bool validLoadout(int type, const campaign::Loadout& fit) {
    if (type < 0 || type >= MAX_SHIPS || !fit.valid(reactorCapacity(type))) return false;
    for (const auto m : fit.slots)
        if (m != Module::None && std::find(std::begin(equipment), std::end(equipment), m) == std::end(equipment))
            return false;
    return true;
}
}
