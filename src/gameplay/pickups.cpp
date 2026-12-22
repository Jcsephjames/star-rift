#include "playtestLog.hpp"
#include "pickups.hpp"
#include "arcadeModels.hpp"
#include "arcadePickups.hpp"
#include "arcadeSolids.hpp"
#include "effects.hpp"
#include "globals.hpp"
#include "audio.hpp"
#include "player.hpp"
#include "arenaHull.hpp"
#include "bombs.hpp"
#include "raiderHunt.hpp"
#include "raiderWings.hpp"
#include "riftCombat.hpp"
#include "runModifiers.hpp"
#include "textures.hpp"
#include <raymath.h>
#include <cmath>

static HealthPickup pickups[MAX_PICKUPS] = { 0 };

arena::Collector arena::collector(Pickup type, const flight::hull::Pose& lead,
                                  Vector2 pos, float radius, float spriteRadius) {
    Collector best;
    float closest = 0;
    auto consider = [&](const campaign::ShipSystems& systems, campaign::Escort* wing,
                        const flight::hull::Pose& pose) {
        if (type == Pickup::Repair && (wing ? wing->ship.hp >= wing->ship.maxHp :
            player.life >= player.maxHealth && !runMods.fieldSurgeon)) return;
        if (type == Pickup::Bomb && (wing ? wing->rack.ammo >= wing->rack.capacity :
            GetBombAmmo() >= GetBombCapacity())) return;
        const auto point = nearest(pos,pose.centre);
        const float distance = Vector2DistanceSqr(pose.centre,point);
        if (best.systems && distance >= closest) return;
        if (!flight::hull::collects(pose,point,std::max(radius,systems.tractorReach()),spriteRadius)) return;
        closest = distance;
        best = {&systems,wing};
    };
    if (player.life > 0) consider(player.systems(),nullptr,lead);
    if (campaign::raiderHuntActive()) for (auto& wing : campaign::raiderFlight().wings)
        if (wing.ship.hp > 0) consider(wing.ship.systems,&wing,campaign::raiderWingPose(wing));
    return best;
}

const HealthPickup* NearestRepairPickup(Vector2 position, float range) {
    return arena::nearestPickup(pickups,position,range);
}

static RepairTier PickupTier(float healthValue) {
    if (healthValue >= 50.0f) return RepairTier::Gold;
    if (healthValue >= 15.0f) return RepairTier::Purple;
    if (healthValue >= 10.0f) return RepairTier::Blue;
    return RepairTier::Green;
}

static void ResetPickupSparks(HealthPickup* pickup) {
    for (int i = 0; i < SPARKS_PER_PICKUP; i++) {
        pickup->sparks[i] = { false };
    }
}

static void EmitSpark(HealthPickup* pickup) {
    PickupSpark* spark = nullptr;
    for (int i = 0; i < SPARKS_PER_PICKUP; i++) {
        if (!pickup->sparks[i].active) {
            spark = &pickup->sparks[i];
            break;
        }
    }
    if (!spark) return;

    float angle = DEG2RAD * (float)GetRandomValue(0, 360);
    float speed = (float)GetRandomValue(36, 90);
    spark->active = true;
    spark->position = pickup->position;
    spark->velocity = { cosf(angle) * speed, sinf(angle) * speed };
    spark->maxLifetime = 0.35f + (float)GetRandomValue(0, 15) / 100.0f;
    spark->lifetime = spark->maxLifetime;
}

void InitPickups() {
    for (int i = 0; i < MAX_PICKUPS; i++) {
        pickups[i] = { false };
    }
}

void SpawnHealthPickup(Vector2 position, float healthValue, Vector2 driftVelocity) {
    for (int i = 0; i < MAX_PICKUPS; i++) {
        if (pickups[i].active) continue;

        pickups[i] = {
            .active = true,
            .position = position,
            .velocity = driftVelocity,
            .healthValue = healthValue,
            .lifetime = campaign::raiderHuntActive() ? rift::repairLifetime : rift::arcadeRepairLifetime,
            .sparkTimer = 0.0f
        };
        ResetPickupSparks(&pickups[i]);
        return;
    }
}

static void CollectRepair(HealthPickup& pickup) {
    pickup.active = false;
    const float healAmount = GetEffectiveHealthPickupAmount(pickup.healthValue);
    const float before = player.life;
    player.life = fminf(before + healAmount, player.maxHealth);
    const float healed = player.life - before;
    if (healed > 0.0f) SpawnHealingText(pickup.position, healed);
    const float shield = GrantOverhealShield(healAmount - healed);
    LogPlaytestEvent("healing_pickup", "health", "", healed, healAmount, shield);
    PlaySfx(SfxId::HEALTH_PICKUP);
}

void CollectDroneRepair(const HealthPickup* pickup) {
    if (player.life >= player.maxHealth) return;
    for (auto& drop : pickups) {
        if (&drop == pickup && drop.active && drop.lifetime > 0) {
            CollectRepair(drop);
            return;
        }
    }
}

void UpdatePickups(float deltaTime) {
    const auto body = player.pose();
    for (int i = 0; i < MAX_PICKUPS; i++) {
        HealthPickup* pickup = &pickups[i];
        if (!pickup->active) continue;

        pickup->lifetime -= deltaTime;
        pickup->position.x += pickup->velocity.x * deltaTime;
        pickup->position.y += pickup->velocity.y * deltaTime;
        pickup->velocity = Vector2Scale(pickup->velocity, 0.985f);

        pickup->sparkTimer += deltaTime;
        if (pickup->sparkTimer >= 0.07f) {
            pickup->sparkTimer = 0.0f;
            EmitSpark(pickup);
        }

        for (int s = 0; s < SPARKS_PER_PICKUP; s++) {
            PickupSpark* spark = &pickup->sparks[s];
            if (!spark->active) continue;

            spark->lifetime -= deltaTime;
            if (spark->lifetime <= 0.0f) {
                spark->active = false;
                continue;
            }

            spark->position.x += spark->velocity.x * deltaTime;
            spark->position.y += spark->velocity.y * deltaTime;
            spark->velocity = Vector2Scale(spark->velocity, 0.92f);
        }

        if (pickup->lifetime <= 0.0f) {
            pickup->active = false;
            continue;
        }

        float baseRadius = rift::repairRadius(pickup->healthValue);
        float collectRadius = GetEffectivePickupRadius(baseRadius);
        const auto target = arena::collector(arena::Pickup::Repair,body,
            pickup->position,collectRadius,10.f*COMBAT_SIZE_SCALE);
        if (!target.systems) continue;
        if (target.wing) {
            auto& ship = target.wing->ship;
            const int healed = std::min(ship.maxHp - ship.hp, int(pickup->healthValue));
            ship.hp += healed;
            SpawnHealingText(ship.pos, float(healed));
            PlaySfx(SfxId::HEALTH_PICKUP);
            pickup->active = false;
            continue;
        }
        CollectRepair(*pickup);
    }
}

static Color RepairColor(RepairTier tier) {
    constexpr Color colors[] = {
        {80, 255, 140, 255}, {80, 180, 255, 255}, {180, 80, 255, 255}, {255, 215, 80, 255}
    };
    return colors[static_cast<int>(tier)];
}

static float RepairSize(float healthValue) {
    return 7.0f + fminf(healthValue * 0.05f, 6.0f);
}

void DrawRepairPickup(Vector2 center, float healthValue, float lifetime) {
    const RepairTier tier = PickupTier(healthValue);
    const Color color = RepairColor(tier);
    const Texture2D canister = StyledRepairTexture(tier);
    const float alpha = fminf(lifetime / 2.0f, 1.0f);
    const float size = RepairSize(healthValue);

    if (canister.id) {
        const float bob = 1.25f * sinf(float(GetTime()) * 4.0f + center.x * 0.04f);
        DrawCenteredSprite(canister, {center.x, center.y + bob}, (12.0f + size) * COMBAT_SIZE_SCALE, 0.0f, Fade(WHITE, alpha));
        return;
    }

    const float extent = size * COMBAT_SIZE_SCALE;
    const Vector2 points[] = {
        { center.x, center.y - extent },
        { center.x + extent, center.y },
        { center.x, center.y + extent },
        { center.x - extent, center.y }
    };
    for (int i = 0; i < 4; ++i)
        DrawLineEx(points[i], points[(i + 1) % 4], 2.5f, Fade(color, alpha));
    DrawCircleV(center, 3.0f, Fade(color, alpha * 0.9f));
}

void DrawPickups() {
    const bool models=arcade3d::enabled();
    struct Pod { Vector2 centre; float extent,remaining; Color color; };
    Pod pods[MAX_PICKUPS];
    int count=0;
    for (const auto& pickup : pickups) {
        if (!pickup.active) continue;
        const auto centre=models ? arcade3d::dropCentre(pickup.position,arena::Pickup::Repair) : pickup.position;
        const auto tier=PickupTier(pickup.healthValue);
        const auto color=RepairColor(tier);
        const bool square=models || StyledRepairTexture(tier).id;
        const float alpha=std::min(1.f,pickup.lifetime*.5f);
        for (const auto& spark:pickup.sparks) {
            if (!spark.active) continue;
            const float strength=(spark.lifetime/spark.maxLifetime)*alpha;
            auto draw=[&](Vector2 p) {
                if (square) DrawRectangle(int(p.x),int(p.y),2,2,Fade(color,strength*.65f));
                else DrawCircleV(p,2.4f+spark.lifetime*3.f,Fade(color,strength*.75f));
            };
            if (models) arcade3d::pickupCopies(spark.position+(centre-pickup.position),2.f,draw);
            else draw(spark.position);
        }
        if (models) pods[count++]={centre,(12+RepairSize(pickup.healthValue))*COMBAT_SIZE_SCALE,pickup.lifetime,color};
        else DrawRepairPickup(centre,pickup.healthValue,pickup.lifetime);
    }
    if (!count) return;
    const arcade3d::Overhead camera(-250);
    for (int i=0;i<count;++i) {
        const auto& pod=pods[i];
        arcade3d::pickupCopies(pod.centre,pod.extent*.75f,[&](Vector2 p) {
            arcade3d::drawRepairCanister(p,pod.extent,pod.color,pod.remaining);
        });
    }
}
