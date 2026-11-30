#include <stdio.h>
#include "textures.hpp"
#include "cardDraft.hpp"

// global textures
Texture2D falcon;
Texture2D xWing;
Texture2D yWing;
Texture2D tieFighter;
Texture2D deathFighter;
Texture2D starWarsFighterOne;
Texture2D shlasher;
Texture2D tieBomber;
Texture2D shiptwo;
Texture2D deathStar;

Texture2D starRift;
Texture2D collections;
Texture2D settings;
Texture2D selection;
Texture2D playerBoltTexture;
Texture2D enemyBoltTexture;
ShipStyle shipStyle = ShipStyle::Retro;
static Texture2D retroBomb, classicBomb;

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
};

Texture2D StyledDraftCardTexture(int upgradeId) {
    for (const auto& entry : draftTextures) {
        if (entry.upgradeId == upgradeId) {
            return shipStyle == ShipStyle::Retro ? entry.retro : entry.classic;
        }
    }
    return {};
}

Texture2D StyledBombTexture() {
    const bool retro = shipStyle == ShipStyle::Retro;
    const auto preferred = retro ? retroBomb : classicBomb;
    return preferred.id ? preferred : (retro ? classicBomb : retroBomb);
}

static struct ShipTexturePair {
    Texture2D* base;
    const char* retroPath;
    const char* classicPath;
    Texture2D alternative;
    bool baseIsRetro;
} fleet[] = {
    {&xWing, nullptr, "texture/xWing-classic.png", {}, true},
    {&yWing, "texture/retro/YWing.png", nullptr, {}, false},
    {&tieFighter, "texture/retro/tieFighter.png", nullptr, {}, false},
    {&tieBomber, "texture/retro/TIE Bomber.png", nullptr, {}, false},
    {&starWarsFighterOne, "texture/retro/starFighterShipOne.png", nullptr, {}, false},
    {&shiptwo, "texture/retro/SHIPTWO.png", nullptr, {}, false},
    {&deathFighter, "texture/retro/DarthFighter.png", nullptr, {}, false},
    {&shlasher, "texture/retro/Shlasher.png", nullptr, {}, false},
    {&falcon, "texture/retro/falcon.png", nullptr, {}, false},
    {&deathStar, nullptr, "texture/deathStar-classic.png", {}, true},
};

Texture2D StyledShipTexture(Texture2D base) {
    if (!base.id) return base;
    for (const auto& entry : fleet) {
        if (entry.base->id != base.id) continue;
        const bool wantRetro = shipStyle == ShipStyle::Retro;
        if (wantRetro != entry.baseIsRetro && entry.alternative.id) return entry.alternative;
        break;
    }
    return base;
}

void LoadAllTextures() {
    for (auto& entry : draftTextures) {
        entry.retro = LoadTexture(entry.retroPath);
        entry.classic = LoadTexture(entry.classicPath);
        if (entry.retro.id) SetTextureFilter(entry.retro, TEXTURE_FILTER_POINT);
        if (entry.classic.id) SetTextureFilter(entry.classic, TEXTURE_FILTER_BILINEAR);
    }

    falcon = LoadTexture("texture/falcon.png");
    xWing = LoadTexture("texture/xWing.png");
    yWing = LoadTexture("texture/YWing.png");
    tieFighter = LoadTexture("texture/tieFighter.png");
    deathFighter = LoadTexture("texture/DarthFighter.png");
    starWarsFighterOne = LoadTexture("texture/starFighterShipOne.png");
    shlasher = LoadTexture("texture/Shlasher.png");
    tieBomber = LoadTexture("texture/TIE Bomber.png");
    shiptwo = LoadTexture("texture/SHIPTWO.png");
    deathStar = LoadTexture("texture/deathStar.png");

    for (auto& entry : fleet) {
        entry.alternative = LoadTexture(entry.baseIsRetro ? entry.classicPath : entry.retroPath);
    }

    retroBomb = LoadTexture("texture/retro/bomb.png");
    classicBomb = LoadTexture("texture/bomb-classic.png");
    if (retroBomb.id) SetTextureFilter(retroBomb, TEXTURE_FILTER_POINT);
    if (classicBomb.id) SetTextureFilter(classicBomb, TEXTURE_FILTER_BILINEAR);
    playerBoltTexture = LoadTexture("texture/laser-player.png");
    enemyBoltTexture = LoadTexture("texture/laser-enemy.png");
    starRift = LoadTexture("texture/StarRift.png");
    collections = LoadTexture("texture/Collections300.png");
    settings = LoadTexture("texture/Settings300.png");
    selection = LoadTexture("texture/Selection300.png");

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
    printf("Collections: %d x %d\n", collections.width, collections.height);
    printf("Settings: %d x %d\n", settings.width, settings.height);
    printf("Selection: %d x %d\n", selection.width, selection.height);
#endif
}

void UnloadAllTextures() {
    for (auto& entry : draftTextures) {
        if (entry.retro.id) UnloadTexture(entry.retro);
        if (entry.classic.id) UnloadTexture(entry.classic);
        entry.retro = {};
        entry.classic = {};
    }

    for (auto& entry : fleet) {
        if (entry.alternative.id) UnloadTexture(entry.alternative);
        entry.alternative = {};
    }
    UnloadTexture(falcon);
    UnloadTexture(xWing);
    UnloadTexture(yWing);
    UnloadTexture(tieFighter);
    UnloadTexture(deathFighter);
    UnloadTexture(starWarsFighterOne);
    UnloadTexture(shlasher);
    UnloadTexture(tieBomber);
    UnloadTexture(shiptwo);
    UnloadTexture(deathStar);

    if (retroBomb.id) UnloadTexture(retroBomb);
    if (classicBomb.id) UnloadTexture(classicBomb);
    retroBomb = {};
    classicBomb = {};
    if (playerBoltTexture.id) UnloadTexture(playerBoltTexture);
    if (enemyBoltTexture.id) UnloadTexture(enemyBoltTexture);
    UnloadTexture(starRift);
    UnloadTexture(collections);
    UnloadTexture(settings);
    UnloadTexture(selection);
#ifdef DEV_BUILD
    printf("All textures unloaded successfully.\n");
#endif
}
