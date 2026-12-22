#include "laserManager.hpp"
#include "arcadeCosmox.hpp"
#include "factionPassives.hpp"
#include "globals.hpp"
#include "audio.hpp"
#include "arenaHull.hpp"
#include "captainGear.hpp"
#include "campaignFaction.hpp"
#include "fusions/railCannon.hpp"
#include "riftInterceptors.hpp"
#include "raiderHunt.hpp"
#include "raiderWings.hpp"
#include "vexDrones.hpp"
#include "asteroids.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "playtestLog.hpp"
#include "runModifiers.hpp"
#include <utility>

std::vector<Laser> activeLasers;
static std::vector<Vector2> reflections;
static float plasmaCharge = 0;
static std::optional<Laser> plasmaBeam;
static constexpr float sniperFlashSeconds = .20f;
static float sniperFlash = 0;
static bool railFlash = false;
static Vector2 sniperStart{}, sniperEnd{};

void InitLasers() {
    activeLasers.clear();
    activeLasers.reserve(128);
    reflections.clear();
    reflections.reserve(8);
    plasmaCharge = 0;
    plasmaBeam.reset();
    sniperFlash = 0;
}

void FireVolley(const flight::hull::Pose& ship, Vector2 aim, float speed, Vector2 size,
                int damage, float range, bool enemy, const char* source, int extraDamage, unsigned sourceSpawnId) {
    const auto start = activeLasers.size();
    if (damage > 0) Laser::volley(activeLasers,ship,aim,speed,size,damage,range,enemy,source);
    if (extraDamage > 0)
        activeLasers.emplace_back(campaign::laserMuzzle(ship),aim,speed,Vector2Scale(size,COMBAT_SIZE_SCALE),
                                  extraDamage,range,enemy,source);
    if (sourceSpawnId) for (auto i=start; i<activeLasers.size(); ++i)
        activeLasers[i].sourceSpawnId = sourceSpawnId;
    // A barrel can already be on the opposite side of a wrapping arena.
    // Only wrap the spawn point. Bolts still expire when they leave the field.
    if (ship.centre.x>=0 && ship.centre.x<=gameWidth && ship.centre.y>=0 && ship.centre.y<=gameHeight) {
        for (auto i=start; i<activeLasers.size(); ++i) {
            auto& bolt = activeLasers[i];
            auto& pos = bolt.position;
            if (pos.x<0) pos.x+=gameWidth;
            else if (pos.x>gameWidth) pos.x-=gameWidth;
            if (yWrapping && pos.y<0) pos.y+=gameHeight;
            else if (yWrapping && pos.y>gameHeight) pos.y-=gameHeight;
            bolt.previousPosition = pos;
        }
    }
    if (start != activeLasers.size()) {
        PlaytestContact launch{ship.centre.x, ship.centre.y, aim.x * speed, aim.y * speed, -1};
        launch.enemyId = sourceSpawnId;
        LogPlaytestEvent("volley", enemy ? "enemy" : "player", source ? source : "",
                         float(activeLasers.size() - start), damage, extraDamage, range, &launch);
    }
    PlaySfx(enemy ? SfxId::ENEMY_LASER_FIRE : SfxId::LASER_FIRE);
}

// Bolts have no stable index. Retain the allocation and avoid shifting the
// rest of a barrage each time a bolt expires or hits a target.
void RemoveLaser(std::size_t i) {
    if (i+1 != activeLasers.size()) activeLasers[i] = std::move(activeLasers.back());
    activeLasers.pop_back();
}

void UpdateLasers(float deltaTime) {
    sniperFlash = std::max(0.f, sniperFlash - deltaTime);
    if (!riftGear::level(riftGear::Kind::Plasma)) {
        plasmaBeam.reset();
        plasmaCharge = 0;
    }
    for (std::size_t i=0; i<activeLasers.size();) {
        auto& laser = activeLasers[i];
        if (laser.IsOffScreen() || !laser.Update(deltaTime)) RemoveLaser(i);
        else ++i;
    }
}

static bool NearerEnemy(const Laser& laser, const Enemy& enemy, float& first, bool wrap = true) {
    if (!enemy.active) return false;
    const auto centre = arena::nearest(enemy.position,laser.previousPosition,wrap && enemy.wraps());
    if (!laser.mayReach(centre,1.415f*enemy.radius)) return false;
    auto body = enemy.pose();
    body.centre = centre;
    return laser.nearer(body,first);
}

static Laser ForwardBeam(const flight::hull::Pose& body, float range, float halfWidth, int damage, const char* source) {
    const auto nose = Vector2Add(body.centre, Vector2Scale(body.forward,flight::hull::reach(body,body.forward)));
    const auto start = WrapPosition(nose,gameWidth,gameHeight);
    const auto aim = body.forward;
    // A beam ends at the arena edge. Its muzzle can spawn on the far side, like a bolt.
    if (aim.x != 0) range = std::min(range, ((aim.x > 0 ? gameWidth : 0) - start.x) / aim.x);
    if (aim.y != 0) range = std::min(range, ((aim.y > 0 ? gameHeight : 0) - start.y) / aim.y);
    Laser beam(start,aim,0,{halfWidth,0},damage,range,false,source);
    beam.position = Vector2Add(start,Vector2Scale(aim,range));
    return beam;
}

void UpdatePlasmaLaser(const flight::hull::Pose& body, float fireTime, int volleyDamage) {
    using namespace riftGear;
    plasmaBeam.reset();
    const int rank = level(Kind::Plasma);
    if (!rank || fireTime <= 0 || volleyDamage <= 0 || active(Kind::Sniper)) return;
    auto beam = ForwardBeam(body,GetEffectiveLaserRange()*plasmaRangeFraction,5.f*COMBAT_SIZE_SCALE,
                            volleyDamage,name(Kind::Plasma));
    if (Vector2DistanceSqr(beam.position,beam.previousPosition) == 0) return;

    // Sample damage in pulses while keeping the beam visible between them.
    // One second of contact at level 1 delivers the ship's normal volley DPS.
    constexpr float pulseSeconds = .125f;
    plasmaCharge += fireTime * player.shotCooldown / GetEffectiveShotCooldown();
    const float pulses = std::floor(plasmaCharge / pulseSeconds);
    plasmaCharge -= pulses * pulseSeconds;
    const float damageScale = pulses * pulseSeconds / player.shotCooldown * plasmaDamageMultiplier(rank);

    float stop = 2.f;
    const int rock = asteroidsOn ? NearestRock(beam,stop) : -1;
    Enemy* blocker = nullptr;
    if (enemiesOn) {
        for (auto& enemy : enemies)
            if (enemy.tier >= EnemyTier::WING_LEADER && NearerEnemy(beam,enemy,stop)) blocker = &enemy;
        if (pulses > 0) {
            for (auto& enemy : enemies) {
                float entry = stop;
                if (enemy.tier < EnemyTier::WING_LEADER && NearerEnemy(beam,enemy,entry))
                    HitEnemyWithLaser(enemy,beam,entry,damageScale);
            }
        }
    }
    if (pulses > 0) {
        if (blocker) HitEnemyWithLaser(*blocker,beam,stop,damageScale);
        else if (rock >= 0) HitRock(rock,beam,stop,damageScale);
    }
    beam.position = beam.at(std::min(1.f,stop));
    plasmaBeam = std::move(beam);
}

void FireSniperLaser(const flight::hull::Pose& body) {
    using namespace riftGear;
    const int index = slotFor(Kind::Sniper);
    if (index == rack.count) return;
    auto& slot = rack.slots[index];
    if (slot.fusion == Fusion::RailCannon) {
        if (!active(Kind::Sniper)) return;
        plasmaBeam.reset();
        PlaySfx(SfxId::EMP_PULSE);
        return;
    }
    railFlash = false;
    const int damage = int(std::round(GetEffectiveEquipmentDamage(sniperDamage(slot.rank))));
    auto beam = ForwardBeam(body,gameWidth+gameHeight,2.5f*COMBAT_SIZE_SCALE,damage,name(Kind::Sniper));
    sniperStart = beam.previousPosition;
    sniperEnd = beam.position;
    sniperFlash = sniperFlashSeconds;
    PlaySfx(SfxId::LASER_FIRE);

    float rockEntry = 2.f;
    const int rock = asteroidsOn ? NearestRock(beam,rockEntry) : -1;
    float stop = rockEntry;
    auto nearestShip = [&](const Enemy* skip) {
        Enemy* target = nullptr;
        if (enemiesOn) for (auto& enemy : enemies) {
            // A map-long ray tests the actual hull, including ships past the halfway point.
            if (&enemy != skip && NearerEnemy(beam,enemy,stop,false)) target = &enemy;
        }
        return target;
    };
    bool killed = false;
    auto* target = nearestShip(nullptr);
    if (target && rack.mods.sniperPierce && target->tier < EnemyTier::WING_LEADER) {
        HitEnemyWithLaser(*target,beam,stop);
        killed = !target->active;
        stop = rockEntry;
        target = nearestShip(target);
    }
    if (target) {
        HitEnemyWithLaser(*target,beam,stop);
        killed |= !target->active;
    } else if (rock >= 0) {
        HitRock(rock,beam,stop);
    }
    sniperEnd = beam.at(std::min(1.f,stop));
    if (killed && rack.mods.sniperKillRefund)
        slot.recharge = std::max(0.f,slot.recharge - sniperKillRefundSeconds);
}

void FireRailCannon(const flight::hull::Pose& body) {
    using namespace riftGear;
    const Owner pilot{rack};
    auto shot = railCannon::discharge(pilot);
    if (!shot) return;
    auto beam = ForwardBeam(body,gameWidth+gameHeight,6.f*COMBAT_SIZE_SCALE,
                            int(std::round(GetEffectiveEquipmentDamage(shot->damage))),name(Fusion::RailCannon));
    float stop = 2.f;
    const int rock = asteroidsOn ? NearestRock(beam,stop) : -1;
    if (enemiesOn) for (int i=0; i<MAX_ENEMIES; ++i) {
        float entry = stop;
        if (NearerEnemy(beam,enemies[i],entry,false)) shot->intercept(i,entry);
    }
    bool killed = false;
    for (int i=0; i<shot->count; ++i) {
        const auto [entry,index] = shot->hits[i];
        HitEnemyWithLaser(enemies[index],beam,entry);
        killed |= !enemies[index].active;
    }
    if (!shot->full() && rock>=0) HitRock(rock,beam,stop);
    if (killed) railCannon::refundKill(pilot);
    sniperStart = beam.previousPosition;
    sniperEnd = beam.at(shot->end(stop));
    sniperFlash = sniperFlashSeconds;
    railFlash = true;
    PlaySfx(SfxId::LASER_FIRE);
}

static void CheckFlashpointHit(Enemy& target, const Laser& bolt) {
    if (!bolt.flashpointVolley || !target.active || !target.spawnId || runMods.campaignHull ||
        player.ship.type != campaign::sootMoth.id || player.life <= 0) return;
    const auto offset = ContactOffset(player.position,target.position,target.wraps());
    if (Vector2LengthSqr(offset) > factionPassives::closeRange * factionPassives::closeRange) return;

    if (bolt.flashpointTarget) {
        if (bolt.flashpointTarget == target.spawnId) target.flashpoint.ignite();
        return;
    }
    // Each bolt is consumed on impact. Pass the first hit to its partner
    // while it is still in flight, even if several volleys overlap.
    for (auto& other : activeLasers) {
        if (&other == &bolt || other.flashpointVolley != bolt.flashpointVolley) continue;
        other.flashpointTarget = target.spawnId;
        break;
    }
}

// Test the whole path against rocks and ships before consuming a bolt. The
// first intersection wins, regardless of update order or enemy slot number.
void CheckLaserCollisions() {
    const auto pilot = player.pose();
    for (std::size_t i=0; i<activeLasers.size();) {
        const auto& laser = activeLasers[i];
        float first = 2;
        const int rock = asteroidsOn ? NearestRock(laser,first) : -1;
        Enemy* target = nullptr;
        bool hitPilot = false;
        int reinforcement = -1;
        if (enemiesOn && !asteroidsMode) {
            if (laser.fromEnemy) {
                auto body = pilot;
                body.centre = arena::nearest(body.centre,laser.previousPosition);
                if (!riftGear::active(riftGear::Kind::Cloak)) {
                    hitPilot = player.life > 0 && laser.mayReach(body.centre) && laser.nearer(body,first);
                    if (riftGear::active(riftGear::Kind::Siege) && riftGear::blockSiegeLaser(laser,body,first)) {
                        LogPlaytestEvent("laser_blocked", "siege", laser.sourceName.c_str(), laser.damage);
                        RemoveLaser(i);
                        continue;
                    }
                }
                reinforcement = riftGear::nearestInterceptor(laser,first);
                if (campaign::raiderHuntActive() && campaign::hitRaiderWing(laser,first)) {
                    RemoveLaser(i);
                    continue;
                }
            } else for (auto& enemy : enemies) {
                if (NearerEnemy(laser,enemy,first)) target = &enemy;
            }
        }
        if (!laser.fromEnemy && campaign::raiderHuntActive() && campaign::vex::hitDrone(laser,first)) {
            RemoveLaser(i);
            continue;
        }
        // At this point the nearest contact is known and the bolt is consumed
        // once. Count it before a lethal hit can finish the recording.
        if (laser.fromPrimary && (target || rock >= 0)) RecordPrimaryHit();
        if (target) {
            HitEnemyWithLaser(*target,laser,first);
            CheckFlashpointHit(*target,laser);
        }
        else if (reinforcement >= 0) riftGear::hitInterceptor(reinforcement,laser,first);
        else if (hitPilot) {
            if (GetRandomValue(0,9999)/10000.f < GetEffectiveReflectChance() * riftGear::phaseFireRateScale()) {
                reflections.push_back(Vector2Negate(laser.direction));
                LogPlaytestEvent("laser_blocked", "reflect", laser.sourceName.c_str(), laser.damage);
                RemoveLaser(i);
                SpawnFloatingText(player.position,"Reflect!",{120,200,255,255});
                continue;
            }
            const float damage = laser.damage * GetRiftEnemyDamageMultiplier();
            ApplyLoggedDamage("enemy_laser",laser.sourceName.c_str(),damage,
                              GetEffectiveLaserDamageTaken(damage) *
                              factionPassives::armourAgainstAttack(laser.sourceSpawnId),
                              0.f, {}, laser.sourceSpawnId);
            SpawnLaserImpact(laser.at(first),laser.direction);
            TriggerPlayerHitShake(damage);
        } else if (rock>=0) HitRock(rock,laser,first);
        else { ++i; continue; }
        RemoveLaser(i);
    }
}

// Reflections keep the incoming bearing, but leave this frame's final mounts
// alongside automatic and passive fire. Never grow the bolt list while testing it.
void FireReflections(const flight::hull::Pose& body) {
    for (auto aim : reflections)
        FireVolley(body,aim,player.shotSpeed,player.ship.laserSize,GetEffectiveDamage(),GetEffectiveLaserRange());
    reflections.clear();
}

void DrawLasers(flight::View view) {
    const auto* look=runMods.campaignHull ? nullptr : arcadeCosmox::equipped(player.starshipType);
    const Color weapon=look ? look->colors[5] : BLANK;
    for (const auto& laser : activeLasers) {
        laser.Draw(view,weapon);
        if (debugging) DrawCircleLines(int(laser.position.x), int(laser.position.y), 2, RED);
    }
    if (player.life>0 && riftGear::active(riftGear::Kind::Sniper)) {
        const auto body=player.pose();
        const auto nose=Vector2Add(body.centre,Vector2Scale(body.forward,flight::hull::reach(body,body.forward)));
        riftGear::railCannon::drawCharge({riftGear::rack},WrapPosition(nose,gameWidth,gameHeight),
                                         body.forward,look?weapon:SKYBLUE);
    }
    if (sniperFlash > 0 && Vector2DistanceSqr(sniperStart,sniperEnd) > .01f) {
        const float alpha = sniperFlash / sniperFlashSeconds;
        if (railFlash) riftGear::railCannon::drawBeam(sniperStart,sniperEnd,alpha,weapon);
        else {
            DrawLineEx(sniperStart,sniperEnd,12.f,Fade(look?weapon:Color{255,147,38,255},.55f*alpha));
            DrawLineEx(sniperStart,sniperEnd,5.f,Fade(look?weapon:Color{255,215,108,255},alpha));
            DrawLineEx(sniperStart,sniperEnd,2.f,Fade({255,249,222,255},alpha));
        }
    }
    if (plasmaBeam && player.life > 0 && riftGear::level(riftGear::Kind::Plasma) &&
        riftGear::phaseFireRateScale() > 0) {
        const auto& beam = *plasmaBeam;
        if (Vector2DistanceSqr(beam.previousPosition,beam.position) > .01f) {
            DrawLineEx(beam.previousPosition,beam.position,beam.size.x*2.f,look?Fade(weapon,.55f):Color{110,57,232,140});
            DrawLineEx(beam.previousPosition,beam.position,beam.size.x,look?weapon:Color{173,116,255,255});
            DrawLineEx(beam.previousPosition,beam.position,beam.size.x*.36f,
                       look?ColorLerp(weapon,WHITE,.8f):Color{247,223,255,255});
        }
    }
    if (debugging) {
        const char* label = TextFormat("Active Lasers: %d", int(activeLasers.size()));
        DrawText(label, gameWidth - MeasureText(label, 20), 40, 20, GREEN);
    }
}

void DestroyEnemyLasers() {
    for (std::size_t i=0; i<activeLasers.size();) {
        if (activeLasers[i].fromEnemy) RemoveLaser(i);
        else ++i;
    }
}
