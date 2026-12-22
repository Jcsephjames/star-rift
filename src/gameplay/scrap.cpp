#include "scrap.hpp"
#include "arcadeModels.hpp"
#include "arcadePickups.hpp"
#include "arcadeScrap.hpp"
#include "arcadeSolids.hpp"
#include "playtestLog.hpp"
#include "audio.hpp"
#include "globals.hpp"
#include "player.hpp"
#include "arenaHull.hpp"
#include "raiderHunt.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "factionPassives.hpp"
#include "cardDraft.hpp"
#include "runModifiers.hpp"
#include "fusions/salvageBay.hpp"
#include "riftDrones.hpp"
#include "textures.hpp"
#include <raymath.h>
#include <cmath>

static ScrapPickup scrapPickups[MAX_SCRAP_PICKUPS] = { 0 };

const ScrapPickup* NearestScrapPickup(Vector2 position, float range, const ScrapPickup* exclude) {
    return arena::nearestPickup(scrapPickups,position,range,exclude);
}

// A salvage drone takes the raw drop. Only a fleet collection earns bonuses,
// fills the draft meter or changes the campaign hold.
int TakeLooseScrap(const ScrapPickup* pickup) {
    for (auto& drop : scrapPickups) {
        if (&drop!=pickup || !drop.active || drop.lifetime<=0) continue;
        drop.active=false;
        return drop.amount;
    }
    return 0;
}

static void ResetScrapEmbers(ScrapPickup* scrap) {
    for (int i = 0; i < EMBERS_PER_SCRAP; i++) {
        scrap->embers[i] = { false };
    }
}

static void EmitScrapEmber(ScrapPickup* scrap) {
    ScrapEmber* ember = nullptr;
    for (int i = 0; i < EMBERS_PER_SCRAP; i++) {
        if (!scrap->embers[i].active) {
            ember = &scrap->embers[i];
            break;
        }
    }
    if (!ember) return;

    float angle = DEG2RAD * (scrap->rotation + (float)GetRandomValue(-40, 40));
    float speed = (float)GetRandomValue(20, 55);
    ember->active = true;
    ember->position = scrap->position;
    ember->velocity = {
        cosf(angle) * speed + scrap->velocity.x * 0.15f,
        sinf(angle) * speed + scrap->velocity.y * 0.15f
    };
    ember->maxLifetime = 0.25f + (float)GetRandomValue(0, 20) / 100.0f;
    ember->lifetime = ember->maxLifetime;
}

int GetAsteroidScrapDrop(AsteroidSize size) {
    switch (size) {
        case SMALL: return 5;
        case MEDIUM: return 11;
        case LARGE: return 23;
    }
    return 3;
}

static void BankScrap(int collected, const ScrapPickup* pickup) {
    if (collected <= 0) return;
    currentRun.totalScrap += collected;
    if (enemiesOn && !asteroidsMode) currentRun.draftScrap += collected;
    if (campaign::raiderHuntActive()) campaign::raiderFlight().scrap += collected;
    if (pickup)
        LogPlaytestEvent("scrap_pickup", pickup->sourceKind, pickup->sourceName.c_str(), collected, pickup->amount);
    CheckCardDraftTrigger();
}

void AddScrap(int amount) {
    if (amount > 0) BankScrap(GetBonusScrap(amount), nullptr);
}

static int CreditScrap(const ScrapPickup& scrap, int amount) {
    const bool salvage = factionPassives::active(ShipAllegiance::OUTCASTS);
    const int total = GetBonusScrap(salvage ? amount * 1.15f : amount);
    // Check the hull at collection, before Salvage Bay can repair it.
    if (total > 0) TryPlayingDead(scrap.position);
    if (salvage && total > 0) {
        // A timed item only starts cooling after its effect ends. Include
        // independent clocks such as the repair unit in a fused Salvage Bay.
        riftGear::Component* longest = nullptr;
        auto consider = [&](riftGear::Component& part) {
            if (part.left <= 0 && part.recharge > 0 && (!longest || part.recharge > longest->recharge))
                longest = &part;
        };
        for (int i=0;i<riftGear::rack.count;++i) {
            auto& slot = riftGear::rack.slots[i];
            consider(slot);
            // Only Repair Drones still run an independent partner cooldown.
            if (slot.fusion == riftGear::Fusion::SalvageBay) consider(slot.partner);
        }
        if (longest) longest->recharge = std::max(0.f,longest->recharge-.5f);
    }
    if (riftGear::active(riftGear::Kind::Swarm)) GrantPickupShield(2.f);
    // Pilot and drone collections arrive here exactly once. Draft rewards
    // and uncollected scrap taken by enemy drones do not repair the player.
    const float restored = riftGear::salvageBay::collect({riftGear::rack},total,player.life,player.maxHealth);
    if (restored > 0) {
        riftGear::rack.stats[int(riftGear::Kind::Scrap)].restored += restored;
        riftGear::flashRepairDrones();
        SpawnFloatingText(player.position,TextFormat("Salvage +%.3g HP",restored),{105,255,159,255});
        LogPlaytestEvent("healing","equipment",riftGear::name(riftGear::Fusion::SalvageBay),restored);
    }
    BankScrap(total, &scrap);
    SpawnFloatingText(scrap.position, TextFormat("+%d Scrap", total), {210, 170, 110, 255});
    PlaySfx(SfxId::SCRAP_PICKUP);
    return total;
}

int CollectDroneScrap(const ScrapPickup* pickup) {
    const int amount = TakeLooseScrap(pickup);
    return amount ? CreditScrap(*pickup, player.systems().scrapYield(amount)) : 0;
}

void InitScrapPickups() {
    for (int i = 0; i < MAX_SCRAP_PICKUPS; i++) {
        scrapPickups[i] = { false };
    }
}

void SpawnScrapPickup(Vector2 position, int amount, Vector2 driftVelocity, const char* sourceKind, const char* sourceName) {
    if (amount <= 0) return;

    for (int i = 0; i < MAX_SCRAP_PICKUPS; i++) {
        if (scrapPickups[i].active) continue;

        scrapPickups[i] = {
            .active = true,
            .position = position,
            .velocity = driftVelocity,
            .amount = amount,
            .sourceKind = sourceKind,
            .sourceName = sourceName,
            .lifetime = rift::scrapLifetime,
            .rotation = (float)GetRandomValue(0, 360),
            .spinSpeed = (float)GetRandomValue(-90, 90),
            .emberTimer = 0.0f
        };
        ResetScrapEmbers(&scrapPickups[i]);
        return;
    }
}

void DrawScrapIcon(Vector2 center, float size, float rotation, float alpha, int amount) {
    const Texture2D offcuts = StyledScrapTexture();
    if (offcuts.id) {
        DrawCenteredSprite(offcuts, center, size * 2.2f, rotation, Fade(WHITE, alpha));
        return;
    }
    float rad = rotation * DEG2RAD;
    Color hull = { 165, 175, 190, (unsigned char)(255 * alpha) };
    Color edge = { 210, 130, 70, (unsigned char)(255 * alpha) };
    if (amount >= 15) {
        hull = { 190, 185, 160, (unsigned char)(255 * alpha) };
        edge = { 255, 210, 90, (unsigned char)(255 * alpha) };
    }

    Vector2 local[5] = {
        { 0.0f, -size },
        { size * 0.85f, -size * 0.15f },
        { size * 0.55f, size * 0.95f },
        { -size * 0.55f, size * 0.95f },
        { -size * 0.85f, -size * 0.15f }
    };

    Vector2 points[5];
    for (int i = 0; i < 5; i++) {
        float x = local[i].x;
        float y = local[i].y;
        points[i].x = center.x + x * cosf(rad) - y * sinf(rad);
        points[i].y = center.y + x * sinf(rad) + y * cosf(rad);
    }

    for (int i = 0; i < 5; i++) {
        int next = (i + 1) % 5;
        DrawLineEx(points[i], points[next], 2.0f, edge);
    }
    DrawLineEx(points[0], points[2], 1.0f, Fade(hull, alpha * 0.5f));
    DrawLineEx(points[1], points[3], 1.0f, Fade(hull, alpha * 0.5f));
    DrawCircleV(center, 2.0f, Fade(edge, alpha * 0.85f));
}

void UpdateScrapPickups(float deltaTime) {
    const auto body = player.pose();
    // Keep the original 60 Hz drag at every refresh rate. Fast meteor and
    // freighter drops may cross a seam while still carrying momentum.
    const float drag = std::pow(.988f,60.f*deltaTime);
    for (int i = 0; i < MAX_SCRAP_PICKUPS; i++) {
        ScrapPickup* scrap = &scrapPickups[i];
        if (!scrap->active) continue;

        scrap->lifetime -= deltaTime;
        scrap->position.x += scrap->velocity.x * deltaTime;
        scrap->position.y += scrap->velocity.y * deltaTime;
        scrap->position = WrapPosition(scrap->position,gameWidth,gameHeight);
        scrap->velocity = Vector2Scale(scrap->velocity,drag);
        scrap->rotation += scrap->spinSpeed * deltaTime;
        if (scrap->rotation >= 360.0f) scrap->rotation -= 360.0f;
        else if (scrap->rotation < 0.0f) scrap->rotation += 360.0f;

        scrap->emberTimer += deltaTime;
        if (scrap->emberTimer >= 0.09f) {
            scrap->emberTimer = 0.0f;
            EmitScrapEmber(scrap);
        }

        for (int e = 0; e < EMBERS_PER_SCRAP; e++) {
            ScrapEmber* ember = &scrap->embers[e];
            if (!ember->active) continue;

            ember->lifetime -= deltaTime;
            if (ember->lifetime <= 0.0f) {
                ember->active = false;
                continue;
            }

            ember->position.x += ember->velocity.x * deltaTime;
            ember->position.y += ember->velocity.y * deltaTime;
            ember->velocity = Vector2Scale(ember->velocity, 0.9f);
        }

        if (scrap->lifetime <= 0.0f) {
            scrap->active = false;
            continue;
        }

        float baseRadius = 28.0f + fminf((float)scrap->amount * 0.6f, 12.0f);
        float collectRadius = GetEffectivePickupRadius(baseRadius);
        const auto target = arena::collector(arena::Pickup::Scrap,body,
            scrap->position,collectRadius,10.f*COMBAT_SIZE_SCALE);
        if (!target.systems) continue;
        scrap->active = false;
        CreditScrap(*scrap, target.systems->scrapYield(scrap->amount));
    }
}

void DrawFalseWreck(flight::View view) {
    const auto& wreck = runMods.playingDead;
    if (!wreck.active() || player.life <= 0) return;
    const Texture2D art = StyledShipTexture(player.ship.texture);
    if (!art.id) return;
    const float age = float(wreck.age);
    const float fade = std::min(1.f,4.f * (float(PlayingDead::duration) - age));
    const float angle = wreck.heading + 12.f + 21.f * age;
    const flight::hull::Pose hull{player.ship.type,wreck.position,flight::forward(angle)};
    const auto draw = [&](const flight::hull::Pose& body) {
        if (!view.visible(body.centre,64)) return;
        // Split the Shrike at the wing roots. The wreck tumbles in place
        // while the wings and offcuts drift away from the broken fuselage.
        const float third = art.width / 3.f, height = float(art.height);
        const float flicker = .78f + .13f*std::sin(21*age) + .07f*std::sin(33*age);
        if (!arcade3d::drawWreck(player.ship.type,body,age,fade*flicker)) {
            for (int side : {-1,0,1}) {
                const float split = side * (1.5f + age*2.f);
                const auto p = body.world(third*(1.5f+side)+split, height*.7f+std::abs(split)*.45f);
                const Rectangle src{third*(1+side),0,third,height};
                const Rectangle dst{p.x,p.y,third*body.scale,height*body.scale};
                DrawTexturePro(art,src,dst,{dst.width*.5f,dst.height*.7f},angle+side*(9+12*age),
                               Fade({240,171,151,255},fade*flicker));
            }
        }
        for (int i=0; i<12; ++i) {
            const float a = i*2.4f;
            const float distance = 8.f + (i%4)*5.f + age*(10.f+i%6);
            const auto p = Vector2Add(body.centre,Vector2Scale({std::cos(a),std::sin(a)},distance));
            const Color colour = i%3 ? Color{167,147,134,255} : Color{255,155,63,255};
            DrawRectanglePro({p.x,p.y,3.f+i%3,2.f},{2,1},angle+i*46+age*91,Fade(colour,fade*flicker));
        }
        const auto core = body.world(third*1.5f,height*.65f);
        DrawCircleV(core,8*flicker,Fade(ORANGE,.35f*fade));
        DrawCircleV(core,3*flicker,Fade(GOLD,fade));
    };
    draw(hull);
    arena::wrappedCopies(hull,draw,64);
}

void DrawScrapPickups() {
    const Texture2D offcuts = StyledScrapTexture();
    const bool models=arcade3d::enabled();
    struct Drop { const ScrapPickup* pickup; Vector2 centre; float size,alpha; };
    Drop drops[MAX_SCRAP_PICKUPS];
    int count=0;
    for (int i = 0; i < MAX_SCRAP_PICKUPS; i++) {
        ScrapPickup* scrap = &scrapPickups[i];
        if (!scrap->active) continue;

        float alpha = fminf(scrap->lifetime / 2.0f, 1.0f);
        const float size = (5.0f + fminf((float)scrap->amount * 0.15f, 5.0f)) * COMBAT_SIZE_SCALE;
        const auto centre=models ? arcade3d::dropCentre(scrap->position,arena::Pickup::Scrap) : scrap->position;
        const auto offset=Vector2Subtract(centre,scrap->position);

        for (int e = 0; e < EMBERS_PER_SCRAP; e++) {
            ScrapEmber* ember = &scrap->embers[e];
            if (!ember->active) continue;

            float emberAlpha = (ember->lifetime / ember->maxLifetime) * alpha;
            if (models || offcuts.id) {
                auto spark=[&](Vector2 p) {
                    DrawRectangle(int(p.x),int(p.y),2,2,Fade({255,160,80,255},emberAlpha*.7f));
                };
                if (models) arcade3d::pickupCopies(Vector2Add(ember->position,offset),2.f,spark);
                else spark(ember->position);
                continue;
            }
            DrawCircleV(
                ember->position,
                1.5f + ember->lifetime * 2.0f,
                Fade((Color){ 255, 160, 60, 255 }, emberAlpha * 0.8f)
            );
        }

        if (models) drops[count++]={scrap,centre,size,alpha};
        else DrawScrapIcon(scrap->position, size, scrap->rotation, alpha, scrap->amount);
    }
    // Draw all the metalwork in one depth-tested pass behind aircraft.
    if (!count) return;
    const arcade3d::Overhead camera(-285);
    for (int i=0;i<count;++i) {
        const auto& drop=drops[i];
        const auto& scrap=*drop.pickup;
        arcade3d::pickupCopies(drop.centre,1.5f*drop.size,[&](Vector2 position) {
            arcade3d::drawScrap(position,drop.size,scrap.rotation,rift::scrapLifetime-scrap.lifetime,
                                drop.alpha,scrap.amount);
        });
    }
}
