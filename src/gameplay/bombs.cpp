#include "playtestLog.hpp"
#include "bombs.hpp"
#include "classicRift.hpp"
#include "arcadeModels.hpp"
#include "arcadePickups.hpp"
#include "arcadeSolids.hpp"
#include "factionPassives.hpp"
#include "arenaHull.hpp"
#include "raiderHunt.hpp"
#include "raiderWings.hpp"
#include "vexDrones.hpp"
#include "campaignFaction.hpp"
#include "arcadeText.hpp"
#include "textures.hpp"
#include "arcadeInput.hpp"
#include "asteroids.hpp"
#include "audio.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "game.hpp"
#include "globals.hpp"
#include "player.hpp"
#include "fusions/trojanBeacon.hpp"
#include "runModifiers.hpp"
#include <rlgl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

void bomb::BlastKills::record() {
    if (++count == 3) currentRun.combat.demolition(currentRun.score);
}

namespace {
using flight::hull::intersects;
using bomb::BlastCoverage;
using bomb::blastRadius;
using bomb::triggerRadius;
using bomb::targetDamage;
using bomb::selfDamage;
bomb::Rack rack;
// Charges outlive their pilot, even when a new ship reuses its enemy slot.
bomb::Field hostileBombs;
constexpr Color gold = BOMB_GOLD;
constexpr float pickupFadeTime = 2.0f;
constexpr float bombWarningMargin = 32.f * COMBAT_SIZE_SCALE;
float timeSinceBombTick = 1.f;
struct BombPickup { Vector2 position; float remaining = bomb::pickupLifetime; };
std::vector<BombPickup> pickups;

bool NearBombBlast(Vector2 centre) {
    return bomb::Within(centre, player.position, blastRadius + player.radius + bombWarningMargin);
}

void UpdateEnemyBombTick(float deltaTime) {
    timeSinceBombTick = std::min(1.f, timeSinceBombTick + deltaTime);
    float interval = 1.f;
    for (const auto& charge : hostileBombs.active) {
        if (!NearBombBlast(arena::nearest(charge.position, player.position))) continue;
        const float progress = std::clamp(float(charge.age / bomb::fuse), 0.f, 1.f);
        interval = std::min(interval, 0.42f - 0.29f * progress);
    }
    if (interval < 1.f && timeSinceBombTick >= interval) {
        PlaySfx(SfxId::ENEMY_BOMB_TICK);
        timeSinceBombTick = 0.f;
    }
}

bool Contact(Vector2 position) {
    if (campaign::raiderHuntActive() && campaign::vex::touchesDrone(position,triggerRadius)) return true;
    if (enemiesOn) for (const auto& enemy : enemies)
        if (enemy.active && intersects(enemy.pose(),arena::nearest(position,enemy.position,enemy.wraps()),triggerRadius))
            return true;
    if (asteroidsOn) for (const auto& asteroid : asteroids)
        if (asteroid.active && AsteroidOverlapsCircle(asteroid, position, triggerRadius)) return true;
    return false;
}

enum class BlastSource { Player, Beacon, Escort, Enemy };

void BlastTargets(Vector2 position, float outgoingDamage, BlastSource source) {
    const bool hostile = source == BlastSource::Enemy;
    const bool pilot = source == BlastSource::Player || source == BlastSource::Beacon;
    if (!hostile && campaign::raiderHuntActive())
        campaign::vex::blastDrones(position,blastRadius,outgoingDamage);
    // Snapshot the targets so fragments created by a blast aren't hit by that same blast.
    std::vector<std::pair<int, float>> rocks;
    if (asteroidsOn) for (int i = 0; i < MAX_ASTEROIDS; ++i) {
        auto& rock = asteroids[i];
        if (!rock.active || (hostile && rock.kind!=AsteroidKind::Core) ||
            !AsteroidOverlapsCircle(rock, position, blastRadius)) continue;
        if (rock.kind==AsteroidKind::Core) {
            DetonateGraveyardCore(rock,pilot);
            continue;
        }
        const auto centre = campaign::raiderHuntActive()
                          ? arena::nearest(rock.position,position) : rock.position;
        const float coverage = BlastCoverage(position, centre, rock.radius);
        if (coverage > 0.0f) rocks.emplace_back(i, coverage <= 0.5f ? outgoingDamage * 0.5f : outgoingDamage);
    }
    for (const auto& [index, damage] : rocks) DamageAsteroidWithBomb(index, damage);
    if (!enemiesOn) return;

    // Finish the initial hit before resolving any chain. Each destroyed ship
    // becomes inactive immediately, so it can only enter this queue once.
    std::array<Vector2, MAX_ENEMIES> destroyed;
    int kills = 0;
    auto blastShips = [&](Vector2 centre, float radius, float power) {
        bomb::BlastKills blast;
        for (auto& enemy : enemies) {
            if (!enemy.active) continue;
            const auto point = arena::nearest(centre,enemy.position,enemy.wraps());
            const float damage = power * flight::hull::coverage(enemy.pose(),point,radius);
            if (damage <= 0) continue;
            DamageEnemyWithBomb(enemy,damage,hostile);
            if (!enemy.active) {
                destroyed[kills++] = enemy.position;
                if (pilot) {
                    blast.record();
                    if (riftGear::rack.enabled)
                        ++riftGear::rack.stats[int(riftGear::Kind::Bomb)].kills;
                }
            }
        }
    };
    blastShips(position,blastRadius,outgoingDamage);
    if (!pilot) return;

    if (runMods.chainReaction) {
        constexpr float radius = blastRadius * .65f;
        for (int i = 0; i < kills; ++i) {
            SpawnBombDetonation(destroyed[i],radius,false);
            blastShips(destroyed[i],radius,outgoingDamage * .5f);
        }
    }
    // The whole chain belongs to one charge, including for ammo refunds.
    if (source == BlastSource::Player && runMods.salvagedPayload && kills >= 3 && rack.ammo < rack.capacity) {
        ++rack.ammo;
        SpawnFloatingText(player.position,"+1 BOMB",gold);
        LogPlaytestEvent("bomb_refund","Salvaged Payload","",rack.ammo,kills);
    }
}

bool Detonate(Vector2 position, bool hostile, unsigned sourceSpawnId = 0, const char* sourceName = "") {
    SpawnBombDetonation(position, blastRadius, hostile);
    PlaytestContact location{position.x, position.y, 0, 0, -1};
    location.enemyId = sourceSpawnId;
    LogPlaytestEvent("bomb_detonated", hostile ? "enemy" : "player", "", blastRadius, 0, 0, 0, &location);
    const float base = hostile ? targetDamage * GetRiftEnemyDamageMultiplier() : selfDamage;
    if (hostile && campaign::raiderHuntActive())
        campaign::damageRaiderWings(position,blastRadius,int(targetDamage));
    const float playerCoverage = flight::hull::coverage(player.pose(),arena::nearest(position,player.position),blastRadius);
    const float playerDamage = GetEffectiveBlastDamageTaken(base * playerCoverage)
                             * factionPassives::armourAgainstAttack(sourceSpawnId);
    if (player.life > 0 && playerDamage > 0.f) {
        ApplyLoggedDamage(hostile ? "enemy_bomb" : "own_bomb", hostile ? sourceName : "Player bomb",
                          base, playerDamage, playerCoverage, {}, sourceSpawnId);
        TriggerPlayerHitShake(playerDamage);
    }
    // Friendly fire uses the same base damage for either fleet. Run upgrades
    // only strengthen the player's charges.
    BlastTargets(position,hostile ? selfDamage : GetEffectiveOutgoingBlastDamage(targetDamage),
                 hostile ? BlastSource::Enemy : BlastSource::Player);
    return !game.gameOver;
}
}

void DetonateTrojanBeacon() {
    const auto payload = riftGear::trojanBeacon::detonate(riftGear::Owner{riftGear::rack},
                                                          rack.capacity,runMods.salvagedPayload);
    if (!payload) return;
    SpawnBombDetonation(payload->centre,payload->radius,false);
    BlastTargets(payload->centre,GetEffectiveOutgoingBlastDamage(payload->damage),BlastSource::Beacon);
    LogPlaytestEvent("bomb_detonated","equipment",riftGear::name(riftGear::Fusion::TrojanBeacon),payload->power);
}

void UpdateEscortBombs(bomb::Field& charges, float deltaTime) {
    charges.update(deltaTime,Contact,[](Vector2 p) {
        SpawnBombDetonation(p,bomb::blastRadius,false);
        const PlaytestContact location{p.x, p.y, 0, 0, -1};
        LogPlaytestEvent("bomb_detonated", "escort", "", bomb::blastRadius, 0, 0, 0, &location);
        BlastTargets(p,bomb::targetDamage,BlastSource::Escort);
        return true;
    });
}

void ClearDeployedBombs() {
    rack.active.clear();
    hostileBombs.active.clear();
    timeSinceBombTick = 1.f;
}

void InitBombs() {
    rack = {};
    ClearDeployedBombs();
    pickups.clear();
    // Raider Hunt fits the campaign lead's purchased capacity after game init.
    rack.ammo = rack.capacity = 0;
    if (classicRiftFight || campaign::raiderHuntActive() || !campaign::isBomber(player.ship.type)) return;
    if (riftGear::rack.enabled)
        ApplyRunUpgrade(riftGear::id(riftGear::Kind::Bomb), UpgradeRarity::COMMON);
    else
        rack.ammo = rack.capacity = bomb::standardCapacity;
}

void RemoveBombBay() {
    // Deployed charges finish their fuses. Hostile bombs are independent.
    rack.ammo = rack.capacity = 0;
    pickups.clear();
}

int GetBombAmmo() { return rack.ammo; }
int GetBombCapacity() { return rack.capacity; }

void AddBombCapacity(int slots) {
    if (riftGear::rack.enabled && !riftGear::level(riftGear::Kind::Bomb)) return;
    rack.capacity += slots;
    rack.ammo += slots;
}

void SpawnBomberPickup(const Ship& ship, Vector2 position) {
    if (rack.capacity > 0 && campaign::isBomber(ship.type)) {
        position.x = std::clamp(position.x, 20.0f, gameWidth - 20.0f);
        position.y = std::clamp(position.y, 20.0f, gameHeight - 20.0f);
        pickups.push_back({position});
    }
}

void SpawnBossBombRefill() {
    if (rack.capacity > 0 && rack.ammo == 0)
        pickups.push_back({{gameWidth * 0.5f, gameHeight * 0.65f}});
}

const Vector2* NearestBombRefill(Vector2 position) {
    return rack.ammo >= rack.capacity ? nullptr : NearestBombDrop(position);
}

const Vector2* NearestBombDrop(Vector2 position) {
    const Vector2* nearest = nullptr;
    float best = 0;
    for (const auto& drop : pickups) {
        if (drop.remaining <= 0) continue;
        const float distance = Vector2LengthSqr(ContactOffset(position,drop.position));
        if (!nearest || distance < best) {
            nearest = &drop.position;
            best = distance;
        }
    }
    return nearest;
}

static auto CollectBombRefill(std::vector<BombPickup>::iterator it, bomb::Bay& bay) {
    ++bay.ammo;
    SpawnFloatingText(it->position, "+1 BOMB", gold);
    LogPlaytestEvent("bomb_pickup", "", "", bay.ammo);
    return pickups.erase(it);
}

void CollectDroneBomb(const Vector2* position) {
    if (rack.ammo >= rack.capacity) return;
    for (auto it = pickups.begin(); it != pickups.end(); ++it) {
        if (&it->position == position && it->remaining > 0) {
            CollectBombRefill(it,rack);
            return;
        }
    }
}

void UpdateBombs(float deltaTime) {
    const bool drop = riftGear::rack.enabled ? riftGear::pressed(riftGear::Kind::Bomb) : BombPressed();
    if (drop && !riftGear::active(riftGear::Kind::Phase) && rack.drop(player.position)) {
        if (riftGear::rack.enabled) ++riftGear::rack.stats[int(riftGear::Kind::Bomb)].uses;
        LogPlaytestEvent("bomb_placed", "", "", rack.ammo);
    }
    rack.update(deltaTime, Contact, [](Vector2 p) { return Detonate(p, false); });
    if (game.gameOver) return;
    if (enemiesOn && !asteroidsMode) {
        for (auto& enemy : enemies) {
            if (!enemy.active || !enemy.bombs.ammo || enemy.enteringScreen || enemy.tier == EnemyTier::DEATH_STAR) continue;
            // Let the whole formation clear the portal before it lays charges.
            if (enemy.formationTime>0) continue;
            enemy.bombs.tick(deltaTime);
            if (riftGear::active(riftGear::Kind::Cloak)) continue;
            if (!enemy.bombs.ready() || !CheckCollisionPointRec(enemy.position, {0, 0, gameWidth, gameHeight})) continue;
            const auto target = campaign::raiderHuntActive() ? campaign::raiderTarget(enemy.position)
                : DecoyTarget(enemy).value_or(rift::Target{player.position,player.travelVelocity,player.radius});
            if (enemy.bombs.tryDrop(hostileBombs, enemy.position, flight::forward(enemy.direction),
                                    target.position, target.travelVelocity, target.radius)) {
                hostileBombs.active.back().sourceSpawnId = enemy.spawnId;
                hostileBombs.active.back().sourceName = enemy.ship.name;
                const auto& charge = hostileBombs.active.back();
                PlaytestContact location{charge.position.x, charge.position.y, 0, 0, -1};
                location.enemyId = charge.sourceSpawnId;
                LogPlaytestEvent("bomb_placed", "enemy", enemy.ship.name.c_str(), enemy.bombs.ammo,
                                 0, 0, 0, &location);
            }
        }
        hostileBombs.updateCharges(deltaTime, [](Vector2 p) {
            if (campaign::raiderHuntActive()) for (const auto& wing : campaign::raiderFlight().wings)
                if (wing.ship.hp > 0 && intersects(campaign::raiderWingPose(wing),
                    arena::nearest(p,wing.ship.pos),triggerRadius)) return true;
            return intersects(player.pose(),arena::nearest(p,player.position),triggerRadius);
        }, [](const bomb::Charge& charge) {
            return Detonate(charge.position, true, charge.sourceSpawnId, charge.sourceName.c_str());
        });
        if (game.gameOver) return;
        if (player.life > 0 && !campaign::raiderHuntActive()) UpdateEnemyBombTick(deltaTime);
    }
    for (auto it = pickups.begin(); it != pickups.end();) {
        it->remaining -= deltaTime;
        if (it->remaining <= 0.0f) {
            it = pickups.erase(it);
            continue;
        }
        const auto collector = arena::collector(arena::Pickup::Bomb,player.pose(),
            it->position,bomb::pickupRadius,12.f*COMBAT_SIZE_SCALE);
        if (!collector.systems) { ++it; continue; }
        auto& bay = collector.wing ? collector.wing->rack : rack;
        it = CollectBombRefill(it,bay);
    }
}

void DrawBombPickup(Vector2 position, float remaining, ShipStyle style) {
    const Texture2D pickupSprite = StyledBombPickupTexture(style);
    const float alpha = std::min(remaining / pickupFadeTime, 1.0f);
    constexpr float size = 8.0f * COMBAT_SIZE_SCALE;
    const float pulse = 0.75f + 0.25f * sinf(float(GetTime()) * 5.0f + position.x * 0.03f);
    if (pickupSprite.id) {
        const float bob = (pulse - 0.75f) * 6.0f;
        DrawCenteredSprite(pickupSprite, {position.x, position.y + bob}, 24.0f * COMBAT_SIZE_SCALE, 0.0f, Fade(WHITE, alpha));
        return;
    }
    const Vector2 corners[] = {{position.x, position.y - size}, {position.x + size, position.y},
                               {position.x, position.y + size}, {position.x - size, position.y}};
    for (int i = 0; i < 4; ++i)
        DrawLineEx(corners[i], corners[(i + 1) % 4], 1.5f, Fade(gold, pulse * alpha));
    DrawArcadeText("B", position.x - ArcadeWidth("B", 8) / 2.0f, position.y - 4, 8, Fade(gold, alpha));
}

// Both warning rings and the fuse use the same circle. Only a partial arc's
// moving endpoint needs fresh trigonometry. Submit one quad per segment.
static constexpr int bombSegments = 96;
static void DrawBombArc(Vector2 centre, float inner, float outer, Color tint,
                        float progress = 1.f, int segments = bombSegments) {
    static const auto circle = [] {
        std::array<Vector2,bombSegments+1> points{};
        points.front() = points.back() = {0,-1};
        for (int i=1; i<bombSegments; ++i) {
            const float angle = (-90.f + i*360.f/bombSegments)*DEG2RAD;
            points[i] = {cosf(angle),sinf(angle)};
        }
        return points;
    }();
    const int count = int(std::ceil(progress*segments));
    if (!count) return;
    const int stride = bombSegments/segments; // The 32-segment trigger ring uses every third point.
    Vector2 previous = circle.front();
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    rlColor4ub(tint.r,tint.g,tint.b,tint.a);
    for (int i=1; i<=count; ++i) {
        Vector2 next = circle[i*stride];
        if (i==count && progress<1.f) {
            const float angle = (-90.f + progress*360.f)*DEG2RAD;
            next = {cosf(angle),sinf(angle)};
        }
        rlVertex2f(centre.x+previous.x*outer, centre.y+previous.y*outer);
        rlVertex2f(centre.x+previous.x*inner, centre.y+previous.y*inner);
        rlVertex2f(centre.x+next.x*inner, centre.y+next.y*inner);
        rlVertex2f(centre.x+next.x*outer, centre.y+next.y*outer);
        previous = next;
    }
    rlEnd();
    rlSetTexture(0);
}

void DrawActiveBombs(const bomb::Field& loadout, ShipStyle style, BombWarning warning, flight::View view) {
    if (loadout.active.empty()) return;
    auto visible = [view](Vector2 p) {
        return view.visible(p, blastRadius+1+flight::maxHitShake);
    };
    // Keep every friendly warning behind the rack's sprites, even when they overlap.
    if (warning==BombWarning::Squadron) for (const auto& charge : loadout.active)
        if (visible(charge.position)) DrawBombArc(charge.position,blastRadius-1,blastRadius+1,Fade(gold,.5f));
    const bool hostile = warning==BombWarning::Hostile;
    const Texture2D sprite = StyledBombTexture(style, hostile);
    for (const auto& charge : loadout.active) {
        if (!visible(charge.position)) continue;
        const float progress = std::min(float(charge.age / bomb::fuse), 1.0f);
        const Color tint = hostile ? HOSTILE_BOMB_RED : ColorLerp(gold, {255, 252, 129, 255}, progress);
        // Show the entire danger zone immediately, even before the fuse arc grows.
        if (hostile) {
            DrawBombArc(charge.position,blastRadius-1,blastRadius+1,Fade(tint,.45f));
            DrawBombArc(charge.position,triggerRadius+3,triggerRadius+6,tint,1.f,32);
        }
        DrawBombArc(charge.position,blastRadius-.75f,blastRadius+.75f,tint,progress);
        if (sprite.id) {
            if (UsesFleetEffects(style)) {
                const float blink = sinf(charge.age * (9.0f + 18.0f * progress));
                const Color pulse = hostile ? Color{255, 133, 100, 255} : gold;
                const Color light = ColorLerp(WHITE, pulse, blink > 0.3f ? progress : 0.0f);
                DrawCenteredSprite(sprite, charge.position, 22.0f * COMBAT_SIZE_SCALE, 0.0f, light);
            } else {
                DrawCenteredSprite(sprite, charge.position, 18.0f * COMBAT_SIZE_SCALE, 0.0f, WHITE);
            }
        } else {
            DrawPoly(charge.position, 6, triggerRadius, 30, tint);
        }
    }
}

void DrawBombs(flight::View view) {
    if (!pickups.empty() && arcade3d::enabled()) {
        const arcade3d::Overhead camera(-220);
        for (const auto& pickup:pickups) {
            const auto centre=arcade3d::dropCentre(pickup.position,arena::Pickup::Bomb);
            arcade3d::pickupCopies(centre,21,[&](Vector2 p) {
                if (view.visible(p,21)) arcade3d::drawBombRefill(p,pickup.remaining);
            });
        }
    } else {
        for (const auto& pickup : pickups) DrawBombPickup(pickup.position, pickup.remaining, shipStyle);
    }
    DrawActiveBombs(rack, shipStyle, BombWarning::Fuse, view);
    DrawActiveBombs(hostileBombs, shipStyle, BombWarning::Hostile, view);
    if (hostileBombs.active.empty() || campaign::raiderHuntActive() || game.gameOver) return;

    const auto hull = player.pose();
    for (const auto& charge : hostileBombs.active) {
        // Use the same wrapped position as the blast, even if the bomb sprite is across the seam.
        const auto centre = arena::nearest(charge.position, player.position);
        if (!NearBombBlast(centre)) continue;
        const bool inBlast = intersects(hull, centre, blastRadius);
        const float pulse = std::max(0.f, 1.f - timeSinceBombTick / 0.12f);
        const float opacity = inBlast ? 0.55f + 0.4f * pulse : 0.28f + 0.3f * pulse;
        DrawBombArc(centre, blastRadius - (inBlast ? 6.f : 3.f), blastRadius + 2.f,
                    Fade(HOSTILE_BOMB_RED, opacity));
    }
}
