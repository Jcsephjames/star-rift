#include <stdio.h>
#include <algorithm>
#include <array>
#include "textures.hpp"
#include "flightCrew.hpp"
#include "asteroids.hpp"
#include "salvageRush.hpp"
#include "cardDraft.hpp"

// global textures
Texture2D falcon;
Texture2D xWing;
Texture2D yWing;
Texture2D tieFighter;
Texture2D deathFighter;
Texture2D starWarsFighterOne;
Texture2D shlasher;
Texture2D lifelineTexture;
Texture2D outcastShrike, outcastMagpie, outcastJackdaw, outcastRook;
Texture2D tieBomber;
Texture2D shiptwo;
Texture2D deathStar;
Texture2D furnaceExposed;
Texture2D lastLightTexture;

Texture2D starRift;
Texture2D settings;
Texture2D playerBoltTexture;
Texture2D enemyBoltTexture;
ShipStyle shipStyle = ShipStyle::Modern;
static Texture2D modernBomb, modernEnemyBomb, modernBombPickup;
static Texture2D decoys[4];
static Texture2D retroBomb, classicBomb;
static Texture2D steampunkBomb, steampunkBombPickup, steampunkScrap, steampunkTitle;
static Texture2D repairCanisters[static_cast<int>(RepairTier::Count)];

static struct DraftTexturePair {
    int upgradeId;
    const char* retroPath;
    const char* classicPath;
    Texture2D retro;
    Texture2D classic;
} draftTextures[] = {
    {0, "texture/cards/retro-full-repair.png", "texture/cards/classic-full-repair.png"},
    {UPGRADE_BLAST_LINING, "texture/cards/retro-blast-lining.png", "texture/cards/classic-blast-lining.png"},
    {UPGRADE_COMPOSITE_PLATING, "texture/cards/retro-composite-plating.png", "texture/cards/classic-composite-plating.png"},
    {UPGRADE_RANGE_OPTICS, "texture/cards/retro-range-optics.png", "texture/cards/classic-range-optics.png"},
    {1, "texture/cards/retro-focused-optics.png", "texture/cards/classic-focused-optics.png"},
    {2, "texture/cards/retro-kinetic-ram.png", "texture/cards/classic-kinetic-ram.png"},
    {3, "texture/cards/retro-hull-padding.png", "texture/cards/classic-hull-padding.png"},
    {4, "texture/cards/retro-deflector-coating.png", "texture/cards/classic-deflector-coating.png"},
    {5, "texture/cards/retro-quick-trigger.png", "texture/cards/classic-quick-trigger.png"},
    {6, "texture/cards/retro-thruster-wash.png", "texture/cards/classic-thruster-wash.png"},
    {7, "texture/cards/retro-scrap-sifter.png", "texture/cards/classic-scrap-sifter.png"},
    {8, "texture/cards/retro-magnetic-rig.png", "texture/cards/classic-magnetic-rig.png"},
    {9, "texture/cards/retro-reinforced-frame.png", "texture/cards/classic-reinforced-frame.png"},
    {10, "texture/cards/retro-tailshot-gyro.png", "texture/cards/classic-tailshot-gyro.png"},
    {11, "texture/cards/retro-extended-tanks.png", "texture/cards/classic-extended-tanks.png"},
    {12, "texture/cards/retro-medkit-tuning.png", "texture/cards/classic-medkit-tuning.png"},
    {UPGRADE_BLAST_SHIELDING, "texture/cards/retro-blast-shielding.png", "texture/cards/classic-blast-shielding.png"},
    {UPGRADE_ADAPTIVE_ARMOUR, "texture/cards/retro-adaptive-armour.png", "texture/cards/classic-adaptive-armour.png"},
    {13, "texture/cards/retro-mirror-plating.png", "texture/cards/classic-mirror-plating.png"},
    {15, "texture/cards/retro-rapid-cycle.png", "texture/cards/classic-rapid-cycle.png"},
    {16, "texture/cards/retro-field-surgeon.png", "texture/cards/classic-field-surgeon.png"},
    {17, "texture/cards/retro-reinforced-ram.png", "texture/cards/classic-reinforced-ram.png"},
    {19, "texture/cards/retro-salvage-tuning.png", "texture/cards/classic-salvage-tuning.png"},
    {20, "texture/cards/retro-boost-recovery.png", "texture/cards/classic-boost-recovery.png"},
    {UPGRADE_RANGE_LENS, "texture/cards/retro-longshot-lens.png", "texture/cards/classic-longshot-lens.png"},
    {UPGRADE_BOMB_RACK, "texture/cards/retro-spare-bomb-rack.png", "texture/cards/classic-spare-bomb-rack.png"},
    {UPGRADE_BRAKE_BARRAGE, "texture/cards/retro-brake-barrage.png", "texture/cards/classic-brake-barrage.png"},
    {18, "texture/cards/retro-rear-gunner.png", "texture/cards/classic-rear-gunner.png"},
    {UPGRADE_RANGE_ARRAY, "texture/cards/retro-sniper-array.png", "texture/cards/classic-sniper-array.png"},
    {UPGRADE_BOMB_BAY, "texture/cards/retro-expanded-bomb-bay.png", "texture/cards/classic-expanded-bomb-bay.png"},
    {21, "texture/cards/retro-reflect-matrix.png", "texture/cards/classic-reflect-matrix.png"},
    {22, "texture/cards/retro-overdrive-package.png", "texture/cards/classic-overdrive-package.png"},
    {23, "texture/cards/retro-scrap-hoarder.png", "texture/cards/classic-scrap-hoarder.png"},
    {24, "texture/cards/retro-bulkhead-upgrade.png", "texture/cards/classic-bulkhead-upgrade.png"},
    {25, "texture/cards/retro-ramming-speed.png", "texture/cards/classic-ramming-speed.png"},
    {26, "texture/cards/retro-siege-lasers.png", "texture/cards/classic-siege-lasers.png"},
    {UPGRADE_SIEGE_PAYLOAD, "texture/cards/retro-siege-payload.png", "texture/cards/classic-siege-payload.png"},
    {UPGRADE_RANGE_HORIZON, "texture/cards/retro-horizon-emitter.png", "texture/cards/classic-horizon-emitter.png"},
    {27, "texture/cards/retro-juggernaut-protocol.png", "texture/cards/classic-juggernaut-protocol.png"},
    {28, "texture/cards/retro-scrap-magnate.png", "texture/cards/classic-scrap-magnate.png"},
    {29, "texture/cards/retro-fortress-hull.png", "texture/cards/classic-fortress-hull.png"},
    {30, "texture/cards/retro-mirror-fortress.png", "texture/cards/classic-mirror-fortress.png"},
    {31, "texture/cards/retro-storm-turret.png", "texture/cards/classic-storm-turret.png"},
};

#if defined(STAR_RIFT_VITA) || defined(__vita__)
// A draft displays four cards. Keep those hot without accumulating two full
// decks of decoded artwork in GPU memory over multiple runs.
static void TouchDraftTexture(Texture2D& texture) {
    static std::array<Texture2D*, CARD_DRAFT_COUNT> recent{};
    auto slot = std::find(recent.begin(), recent.end(), &texture);
    if (slot == recent.end()) {
        slot = recent.end() - 1;
        Texture2D* evicted = recent.back();
        if (evicted && evicted->id) {
            UnloadTexture(*evicted);
            *evicted = {};
        }
    }
    std::move_backward(recent.begin(), slot, slot + 1);
    recent.front() = &texture;
}
#endif

Texture2D StyledDraftCardTexture(int upgradeId) {
    for (auto& entry : draftTextures) {
        if (entry.upgradeId == upgradeId) {
            const bool retro = shipStyle != ShipStyle::Classic;
            auto& texture = retro ? entry.retro : entry.classic;
#if defined(STAR_RIFT_VITA) || defined(__vita__)
            TouchDraftTexture(texture);
#endif
            if (!texture.id) {
                const char* path = retro ? entry.retroPath : entry.classicPath;
                if (FileExists(path)) {
                    texture = LoadTexture(path);
                    if (texture.id) SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
                }
            }
            return texture;
        }
    }
    return {};
}

Texture2D StyledDecoyTexture(ShipStyle style) {
    const auto sprite = decoys[static_cast<int>(style)];
    return sprite.id ? sprite : decoys[static_cast<int>(ShipStyle::Modern)];
}

Texture2D StyledBombTexture(ShipStyle style, bool hostile) {
    if (style == ShipStyle::Modern) {
        if (hostile && modernEnemyBomb.id) return modernEnemyBomb;
        if (modernBomb.id) return modernBomb;
    }
    if (style == ShipStyle::Steampunk && steampunkBomb.id) return steampunkBomb;
    const bool retro = style != ShipStyle::Classic;
    const auto preferred = retro ? retroBomb : classicBomb;
    return preferred.id ? preferred : (retro ? classicBomb : retroBomb);
}

Texture2D StyledBombPickupTexture(ShipStyle style) {
    if (style == ShipStyle::Modern) return modernBombPickup;
    return style == ShipStyle::Steampunk ? steampunkBombPickup : Texture2D{};
}

Texture2D StyledScrapTexture() {
    return UsesFleetEffects() ? steampunkScrap : Texture2D{};
}

Texture2D StyledRepairTexture(RepairTier tier) {
    const int index = static_cast<int>(tier);
    if (!UsesFleetEffects() || index < 0 || index >= static_cast<int>(RepairTier::Count)) return {};
    return repairCanisters[index];
}

Texture2D StyledTitleTexture() {
    return UsesFleetEffects() && steampunkTitle.id ? steampunkTitle : starRift;
}

void DrawCenteredSprite(Texture2D texture, Vector2 position, float extent, float rotation, Color tint) {
    if (!texture.id) return;
    const float scale = extent / std::max(texture.width, texture.height);
    const Rectangle source = {0, 0, float(texture.width), float(texture.height)};
    const Rectangle dest = {position.x, position.y, source.width * scale, source.height * scale};
    DrawTexturePro(texture, source, dest, {dest.width * 0.5f, dest.height * 0.5f}, rotation, tint);
}

static void LoadRepairCanisters() {
    Image green = LoadImage("texture/steampunk/repair-canister.png");
    if (!green.data) return;
    ImageFormat(&green, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    repairCanisters[static_cast<int>(RepairTier::Green)] = LoadTextureFromImage(green);

    constexpr Color hues[] = {{61, 163, 255, 255}, {169, 70, 255, 255}, {255, 185, 33, 255}};
    for (int i = 0; i < 3; ++i) {
        Image image = ImageCopy(green);
        if (!image.data) continue;
        auto* pixels = static_cast<Color*>(image.data);
        for (int pixel = 0; pixel < image.width * image.height; ++pixel) {
            Color& color = pixels[pixel];
            if (color.a == 0 || color.g <= std::max(color.r, color.b) + 9) continue;
            // Tint the green coolant while keeping the copper and iron casing intact.
            const int neutral = std::min(color.r, color.b);
            const int chroma = color.g - neutral;
            color.r = neutral + chroma * hues[i].r / 255;
            color.g = neutral + chroma * hues[i].g / 255;
            color.b = neutral + chroma * hues[i].b / 255;
        }
        repairCanisters[i + 1] = LoadTextureFromImage(image);
        UnloadImage(image);
    }
    UnloadImage(green);
}

static struct ShipTextures {
    Texture2D* base;
    const char* retroPath;
    const char* classicPath;
    const char* modernPath;
    const char* steampunkPath;
    Texture2D alternative;
    Texture2D steampunk;
    bool baseIsRetro;
    Texture2D modern{};
} fleet[] = {
    {&xWing, nullptr, "texture/xWing-classic.png", "texture/factions/cinder-kestrel.png", "texture/steampunk/cinder-kestrel.png", {}, {}, true},
    {&yWing, "texture/retro/YWing.png", nullptr, "texture/factions/boiler-lance.png", "texture/steampunk/boiler-lance.png", {}, {}, false},
    {&tieFighter, "texture/retro/tieFighter.png", nullptr, "texture/factions/soot-moth.png", "texture/steampunk/soot-moth.png", {}, {}, false},
    {&tieBomber, "texture/retro/TIE Bomber.png", nullptr, "texture/factions/cinder-hauler.png", "texture/steampunk/cinder-hauler.png", {}, {}, false},
    {&starWarsFighterOne, "texture/retro/starFighterShipOne.png", nullptr, "texture/factions/star-fighter.png", "texture/steampunk/star-fighter.png", {}, {}, false},
    {&shiptwo, "texture/retro/SHIPTWO.png", nullptr, "texture/factions/quick-draft.png", "texture/steampunk/quick-draft.png", {}, {}, false},
    {&deathFighter, "texture/retro/DarthFighter.png", nullptr, "texture/factions/black-draft.png", "texture/steampunk/black-draft.png", {}, {}, false},
    {&shlasher, "texture/retro/Shlasher.png", nullptr, "texture/factions/rivet-sickle.png", "texture/steampunk/rivet-sickle.png", {}, {}, false},
    {&falcon, "texture/retro/falcon.png", nullptr, "texture/factions/iron-caravan.png", "texture/steampunk/iron-caravan.png", {}, {}, false},
    {&deathStar, nullptr, "texture/deathStar-classic.png", nullptr, "texture/steampunk/furnace-closed.png", {}, {}, true},
};

Texture2D StyledShipTexture(Texture2D base, ShipStyle style) {
    if (!base.id) return base;
    for (const auto& entry : fleet) {
        if (entry.base->id != base.id) continue;
        if (style == ShipStyle::Modern && entry.modern.id) return entry.modern;
        if (UsesFleetEffects(style)) {
            if (entry.steampunk.id) return entry.steampunk;
        }
        const bool wantRetro = style != ShipStyle::Classic;
        if (wantRetro != entry.baseIsRetro && entry.alternative.id) return entry.alternative;
        break;
    }
    return base;
}

void LoadAllTextures() {
    falcon = LoadTexture("texture/falcon.png");
    xWing = LoadTexture("texture/xWing.png");
    yWing = LoadTexture("texture/YWing.png");
    tieFighter = LoadTexture("texture/tieFighter.png");
    deathFighter = LoadTexture("texture/DarthFighter.png");
    starWarsFighterOne = LoadTexture("texture/starFighterShipOne.png");
    shlasher = LoadTexture("texture/Shlasher.png");
    lifelineTexture = LoadTexture("texture/factions/lifeline.png");
    outcastShrike = LoadTexture("texture/factions/outcast-shrike.png");
    outcastMagpie = LoadTexture("texture/factions/outcast-magpie.png");
    outcastJackdaw = LoadTexture("texture/factions/outcast-jackdaw.png");
    outcastRook = LoadTexture("texture/factions/outcast-rook.png");
    flightCrew::load();
    tieBomber = LoadTexture("texture/TIE Bomber.png");
    shiptwo = LoadTexture("texture/SHIPTWO.png");
    deathStar = LoadTexture("texture/deathStar.png");

    for (auto& entry : fleet) {
        entry.alternative = LoadTexture(entry.baseIsRetro ? entry.classicPath : entry.retroPath);
        if (entry.modernPath) entry.modern = LoadTexture(entry.modernPath);
        entry.steampunk = LoadTexture(entry.steampunkPath);
    }
    lastLightTexture = LoadTexture("texture/factions/last-light.png");
    furnaceExposed = LoadTexture("texture/steampunk/furnace-exposed.png");
    LoadAsteroidTextures();
    salvageRush::load();

    modernBomb = LoadTexture("texture/factions/bomb.png");
    decoys[static_cast<int>(ShipStyle::Modern)] = LoadTexture("texture/factions/decoy.png");
    decoys[static_cast<int>(ShipStyle::Steampunk)] = LoadTexture("texture/steampunk/decoy.png");
    decoys[static_cast<int>(ShipStyle::Retro)] = LoadTexture("texture/retro/decoy.png");
    decoys[static_cast<int>(ShipStyle::Classic)] = LoadTexture("texture/decoy-classic.png");
    for (auto sprite : decoys)
        if (sprite.id) SetTextureFilter(sprite,TEXTURE_FILTER_POINT);
    modernEnemyBomb = LoadTexture("texture/factions/bomb-enemy.png");
    modernBombPickup = LoadTexture("texture/factions/bomb-pickup.png");
    retroBomb = LoadTexture("texture/retro/bomb.png");
    classicBomb = LoadTexture("texture/bomb-classic.png");
    steampunkBomb = LoadTexture("texture/steampunk/bomb.png");
    steampunkBombPickup = LoadTexture("texture/steampunk/bomb-pickup.png");
    steampunkScrap = LoadTexture("texture/steampunk/scrap.png");
    steampunkTitle = LoadTexture("texture/steampunk/star-rift-logo.png");
    LoadRepairCanisters();
    for (Texture2D texture : {modernBomb, modernEnemyBomb, modernBombPickup})
        if (texture.id) SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
    if (retroBomb.id) SetTextureFilter(retroBomb, TEXTURE_FILTER_POINT);
    if (classicBomb.id) SetTextureFilter(classicBomb, TEXTURE_FILTER_BILINEAR);
    playerBoltTexture = LoadTexture("texture/laser-player.png");
    enemyBoltTexture = LoadTexture("texture/laser-enemy.png");
    starRift = LoadTexture("texture/StarRift.png");
    settings = LoadTexture("texture/Settings300.png");

#ifdef DEV_BUILD
    printf("Falcon: %d x %d\n", falcon.width, falcon.height);
    printf("XWing: %d x %d\n", xWing.width, xWing.height);
    printf("YWing: %d x %d\n", yWing.width, yWing.height);
    printf("TieFighter: %d x %d\n", tieFighter.width, tieFighter.height);
    printf("DeathFighter: %d x %d\n", deathFighter.width, deathFighter.height);
    printf("StarWarsFighterOne: %d x %d\n", starWarsFighterOne.width, starWarsFighterOne.height);
    printf("Shlasher: %d x %d\n", shlasher.width, shlasher.height);
    printf("TieBomber: %d x %d\n", tieBomber.width, tieBomber.height);
    printf("ShipTwo: %d x %d\n", shiptwo.width, shiptwo.height);
    printf("DeathStar: %d x %d\n", deathStar.width, deathStar.height);

    printf("StarRift: %d x %d\n", starRift.width, starRift.height);
    printf("Settings: %d x %d\n", settings.width, settings.height);
#endif
}

void UnloadAllTextures() {
    salvageRush::unload();
    UnloadAsteroidTextures();
    for (Texture2D& texture : repairCanisters) {
        if (texture.id) UnloadTexture(texture);
        texture = {};
    }
    for (auto& sprite : decoys) {
        if (sprite.id) UnloadTexture(sprite);
        sprite = {};
    }
    for (Texture2D* texture : {&modernBomb, &modernEnemyBomb, &modernBombPickup,
                               &steampunkBomb, &steampunkBombPickup,
                               &steampunkScrap, &steampunkTitle}) {
        if (texture->id) UnloadTexture(*texture);
        *texture = {};
    }
    for (auto& entry : draftTextures) {
        if (entry.retro.id) UnloadTexture(entry.retro);
        if (entry.classic.id) UnloadTexture(entry.classic);
        entry.retro = {};
        entry.classic = {};
    }

    for (auto& entry : fleet) {
        if (entry.alternative.id) UnloadTexture(entry.alternative);
        if (entry.modern.id) UnloadTexture(entry.modern);
        entry.modern = {};
        if (entry.steampunk.id) UnloadTexture(entry.steampunk);
        entry.alternative = {};
        entry.steampunk = {};
    }
    if (furnaceExposed.id) UnloadTexture(furnaceExposed);
    furnaceExposed = {};
    UnloadTexture(falcon);
    UnloadTexture(xWing);
    UnloadTexture(yWing);
    UnloadTexture(tieFighter);
    UnloadTexture(deathFighter);
    UnloadTexture(starWarsFighterOne);
    UnloadTexture(shlasher);
    UnloadTexture(outcastShrike);
    UnloadTexture(lifelineTexture);
    UnloadTexture(outcastMagpie);
    UnloadTexture(outcastJackdaw);
    UnloadTexture(outcastRook);
    flightCrew::unload();
    UnloadTexture(tieBomber);
    UnloadTexture(shiptwo);
    UnloadTexture(deathStar);
    UnloadTexture(lastLightTexture);

    if (retroBomb.id) UnloadTexture(retroBomb);
    if (classicBomb.id) UnloadTexture(classicBomb);
    retroBomb = {};
    classicBomb = {};
    if (playerBoltTexture.id) UnloadTexture(playerBoltTexture);
    if (enemyBoltTexture.id) UnloadTexture(enemyBoltTexture);
    UnloadTexture(starRift);
    UnloadTexture(settings);
#ifdef DEV_BUILD
    printf("All textures unloaded successfully.\n");
#endif
}
