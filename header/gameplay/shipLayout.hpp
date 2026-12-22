#pragma once
#include "flightModel.hpp"
#include "shipHullArt.hpp"

namespace flight::hull {
// Each hull carries one size across player, escort and enemy roles.
inline constexpr float fighterSize = 60.f;
inline constexpr float caravanSize = 66.f;
inline constexpr float maxRadius = caravanSize * .707107f; // Half the largest mobile sprite diagonal.

constexpr float fit(const art::Hull& sprite, float limit = fighterSize) {
    const int extent = std::max(sprite.width, sprite.height);
    return extent ? limit / extent : 0.f;
}

constexpr int solidPixels(const art::Hull& sprite) {
    int pixels = 0;
    for (int i = 0; i < sprite.count; ++i) pixels += sprite.blocks[i].w * sprite.blocks[i].h;
    return pixels;
}

inline constexpr float foundryAreaLimit = 1450.f;

constexpr float foundryFit(const art::Hull& sprite) {
    const auto pixels = solidPixels(sprite);
    float lower = 0.f, upper = fit(sprite);
    if (pixels * upper * upper <= foundryAreaLimit) return upper;
    // Bake the occupied area cap without a runtime square root.
    for (int i = 0; i < 16; ++i) {
        const float middle = (lower + upper)*.5f;
        if (pixels * middle * middle <= foundryAreaLimit) lower = middle;
        else upper = middle;
    }
    return lower;
}

// Extra lasers share a muzzle on the nearest solid pixel at the nose.
// Move it off centre if a stock barrel already occupies it.
struct Expansion {
    Vector2 mount;
};
constexpr Expansion standardExpansion(const art::Hull& sprite, const Vector2* mounts, int barrels) {
    if (!sprite.count) return {};
    const float centre=sprite.width*.5f;
    float x=centre;
    for (int i=0;i<barrels;++i)
        if (mounts[i].x>centre-1 && mounts[i].x<centre+1)
            x+=std::max(2.f,sprite.width*.07f);
    Vector2 nose{};
    float best=float(sprite.width);
    for (int i=0;i<sprite.count;++i) {
        const auto& block=sprite.blocks[i];
        const float column=std::clamp(x,block.x+.5f,block.x+block.w-.5f);
        const float distance=column>x ? column-x : x-column;
        if (distance<best || (distance==best && block.y+.5f<nose.y)) {
            best=distance;
            nose={column,block.y+.5f};
        }
    }
    return {nose};
}

struct Layout {
    const art::Hull& sprite;
    Vector2 mounts[3];
    int barrels=2;

    // Bake the capped dimensions once for each sprite and role.
    float combatScale = fit(sprite);
    Expansion expansion=standardExpansion(sprite,mounts,barrels);
    constexpr int guns() const { return barrels; }
};

// Source pixel centres from the top left, nose up. Order is port, starboard,
// then centre. Rivet Sickle only uses its mount for special effects like reflection.
inline constexpr Layout modern[] = {
    {art::kestrel,      {{10.5,10.5},{21.5,10.5}}},
    {art::boilerLance,  {{ 7.5,21.5},{23.5,21.5}}},
    {art::sootMoth,     {{ 3.5,  .5},{22.5,  .5}},2,foundryFit(art::sootMoth)},
    {art::cinderHauler, {{ 7.5, 9.5},{23.5, 9.5}},2,foundryFit(art::cinderHauler)},
    {art::starFighter,  {{13.5,  .5}},1},
    {art::quickDraft,   {{12.5,17.5},{19.5,17.5}}},
    {art::blackDraft,   {{ 9.5,16.5},{17.5,16.5},{13.5,1.5}},3,foundryFit(art::blackDraft)},
    {art::rivetSickle,  {{17.5, 3.5}},1,foundryFit(art::rivetSickle)},
    {art::ironCaravan,  {{38.5, 9.5}},1,fit(art::ironCaravan,caravanSize)},
    {art::shrike,       {{16.5,14.5},{25.5,14.5}}},
    {art::magpie,       {{21.5, 3.5},{38.5, 3.5}}},
    {art::jackdaw,      {{17.5, 4.5},{36.5, 4.5}}},
    {art::rook,         {{11.5,15.5},{45.5,15.5}}},
    {art::lifeline,     {{9.5,10.5},{34.5,10.5}}},
    {art::furnace,      {{63.5,96.5},{128.5,96.5},{95.5,90.5}},3},
    {art::lastLight,    {{44.5, 5.5},{111.5, 5.5}}},
};

inline constexpr Layout steampunk[] = {
    {art::kestrelSteampunk,      {{11.5,11.5},{20.5,11.5}}},
    {art::boilerLanceSteampunk,  {{ 7.5,22.5},{24.5,22.5}}},
    {art::sootMothSteampunk,     {{ 4.5,10.5},{22.5,10.5}},2,foundryFit(art::sootMothSteampunk)},
    {art::cinderHaulerSteampunk, {{ 8.5, 5.5},{22.5, 5.5}},2,foundryFit(art::cinderHaulerSteampunk)},
    {art::starFighterSteampunk,  {{13.5,  .5}},1},
    {art::quickDraftSteampunk,   {{13.5,13.5},{18.5,13.5}}},
    {art::blackDraftSteampunk,   {{ 7.5, 8.5},{19.5, 8.5},{13.5,.5}},3,foundryFit(art::blackDraftSteampunk)},
    {art::rivetSickleSteampunk,  {{17.5,13.5}},1,foundryFit(art::rivetSickleSteampunk)},
    {art::ironCaravanSteampunk,  {{34.5, 3.5}},1,fit(art::ironCaravanSteampunk,caravanSize)},
};

// Retro and Classic share silhouettes except for the Kestrel and Furnace.
inline constexpr Layout retro[] = {
    {art::kestrelRetro,      {{ 2.5, 4.5},{29.5, 4.5}}},
    {art::boilerLanceRetro,  {{ 3.5,15.5},{28.5,15.5}}},
    {art::sootMothRetro,     {{ 3.5,  .5},{24.5,  .5}},2,foundryFit(art::sootMothRetro)},
    {art::cinderHaulerRetro, {{ 4.5, 8.5},{27.5, 8.5}},2,foundryFit(art::cinderHaulerRetro)},
    {art::starFighterRetro,  {{14.5, 7.5}},1},
    {art::quickDraftRetro,   {{11.5, 9.5},{20.5, 9.5}}},
    {art::blackDraftRetro,   {{ 3.5,  .5},{24.5,  .5},{13.5,7.5}},3,foundryFit(art::blackDraftRetro)},
    {art::rivetSickleRetro,  {{17.5, 7.5}},1,foundryFit(art::rivetSickleRetro)},
    {art::ironCaravanRetro,  {{32.5,  .5}},1,fit(art::ironCaravanRetro,caravanSize)},
};
inline constexpr Layout classicKestrel{art::kestrelClassic,{{1.5,4.5},{30.5,4.5}}};
inline constexpr Layout retroFurnace{art::furnaceRetro,{{16.5,32.5},{46.5,36.5},{25.5,19.5}},3};
inline constexpr Layout classicFurnace{art::furnaceClassic,{{16.5,30.5},{47.5,30.5},{21.5,26.5}},3};
inline constexpr Layout openFurnace{art::furnaceOpen,{{75.5,99.5},{116.5,99.5},{95.5,75.5}},3};
inline constexpr Layout empty{art::empty,{},0};

static_assert(std::size(modern)==std::size(art::variants));
static_assert(std::size(steampunk)==std::size(retro));

inline constexpr const Layout& layout(int id,ShipStyle style=ShipStyle::Modern,bool exposed=false) {
    if (id<0 || id>=int(std::size(modern)) || int(style)<0 || int(style)>=4) return empty;
    if (id==art::furnaceId) {
        if (style==ShipStyle::Retro) return retroFurnace;
        if (style==ShipStyle::Classic) return classicFurnace;
        if (exposed) return openFurnace;
    }
    if (id>=int(std::size(steampunk)) || style==ShipStyle::Modern) return modern[id];
    if (style==ShipStyle::Steampunk) return steampunk[id];
    if (id==0 && style==ShipStyle::Classic) return classicKestrel;
    return retro[id];
}
} // namespace flight::hull
