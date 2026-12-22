#pragma once
#include "campaignDraw.hpp"
#include "campaignFaction.hpp"
#include "ship.hpp"

namespace campaign {
enum class Emblem { Cross, Stacks, Claws };

// Every campaign screen uses this identity and palette, including previews.
struct FactionStyle {
    const char *name, *shortName, *headquarters, *fleet;
    Color accent, uniform, trim, metal;
    Emblem emblem;
    int deck;
};
inline constexpr FactionStyle factionStyles[] = {
    {"The Relay", "RELAY", "RELAY HQ", "Rescue fleet",
     mint, {31,75,81,255}, {77,129,131,255}, {34,58,64,255}, Emblem::Cross, 0},
    {"The Foundry", "FOUNDRY", "FOUNDRY HQ", "Industrial fleet",
     amber, {64,62,67,255}, {129,112,89,255}, {72,53,43,255}, Emblem::Stacks, 1},
    {"The Outcasts", "OUTCASTS", "BREAKERS' YARD", "Salvage fleet",
     {255,117,151,255}, {77,42,51,255}, {173,95,102,255}, {80,56,60,255}, Emblem::Claws, 2}
};
static_assert(std::size(factionStyles)==factionCount);
constexpr const FactionStyle& styleFor(Faction faction) {
    return factionStyles[static_cast<int>(faction)];
}
inline void drawClaws(float x, float y, float size, Color colour) {
    for (int i=-1; i<=1; ++i)
        DrawRectanglePro({x+i*size*.42f,y,size*.23f,size},{size*.115f,size*.5f},23,colour);
}
inline const ::Ship& shipFor(const CampaignCraft& craft) {
    return *GetShipForType(craft.id);
}
}
