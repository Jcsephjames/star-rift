#include "vexDrones.hpp"
#include "arenaHull.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "laser.hpp"
#include "playtestLog.hpp"
#include "scrap.hpp"

namespace campaign::vex {
namespace {
Salvage fleet;
::Enemy* captain=nullptr; // Stable slot for the duration of the encounter.
constexpr Color brass{255,194,92,255};
constexpr float cruise=395, loadedSpeed=360, pickupReach=21;

bool live() {
    return captain && captain->active && captain->health>0 && fleet.deployed;
}

float fly(Drone& drone,Vector2 goal,float speed,float dt) {
    const auto gap=ContactOffset(drone.position,goal);
    const float distance=Vector2Length(gap);
    if (distance<.001f) return 0;
    drone.direction=Vector2Scale(gap,1/distance);
    const float travel=std::min(distance,speed*dt);
    drone.position=WrapPosition(Vector2Add(drone.position,Vector2Scale(drone.direction,travel)),gameWidth,gameHeight);
    return distance-travel;
}

void damageDrone(Drone& drone,int damage) {
    if (damage<=0) return;
    drone.hp=std::max(0,drone.hp-damage);
    drone.flash=.14f;
    SpawnLaserImpact(drone.position,drone.direction);
    const PlaytestContact location{drone.position.x,drone.position.y,0,0,int(&drone-fleet.drones.data())};
    LogPlaytestEvent("target_hit","vex_drone",RAIDER_CAPTAIN_NAME,damage,0,0,drone.hp,&location);
    if (drone.hp) return;
    LogPlaytestEvent("kill","vex_drone",RAIDER_CAPTAIN_NAME,drone.cargo,0,0,0,&location);
    ++fleet.lost;
    if (drone.cargo) {
        SpawnScrapPickup(drone.position,drone.cargo,{},"drone_cargo",RAIDER_CAPTAIN_NAME);
        drone.cargo=0;
    }
    SpawnExplosion(drone.position,SMALL,true,ImpactMaterial::Metal);
    SpawnFloatingText(drone.position,"DRONE DOWN",brass);
}
}

const Salvage& status() { return fleet; }
void reset() {
    fleet={};
    captain=nullptr;
}
void launch(::Enemy& boss) {
    reset();
    captain=&boss;
    // The rebuilt Jackdaw traded its second charge for the salvage bay.
    boss.bombs.ammo=1;
}

void update(float dt) {
    if (dt<=0 || !captain || !captain->active || captain->health<=0 || captain->enteringScreen) return;
    if (!fleet.deployed) {
        fleet.deployed=true;
        LogPlaytestEvent("drone_deploy","salvage",RAIDER_CAPTAIN_NAME,droneCount);
        for (auto& drone : fleet.drones) {
            drone.position=captain->position;
            drone.hp=12;
        }
    }
    fleet.elapsed+=dt;
    fleet.guardsDown=CountActiveEnemies()==1;
    // The player and escorts have already collected this frame. Never reserve
    // a pickup across frames, since a pilot can beat a drone to it.
    const ScrapPickup* claimed=nullptr;
    for (int i=0;i<droneCount;++i) {
        auto& drone=fleet.drones[i];
        if (!drone.hp) continue;
        drone.flash=std::max(0.f,drone.flash-dt);
        drone.weld=std::max(0.f,drone.weld-dt);
        if (!drone.cargo && drone.weld<=0) {
            if (const auto* scrap=NearestScrapPickup(drone.position,gameWidth,claimed)) {
                claimed=scrap;
                if (fly(drone,scrap->position,cruise,dt)<=pickupReach) {
                    drone.cargo=TakeLooseScrap(scrap);
                    const PlaytestContact location{drone.position.x,drone.position.y,0,0,i};
                    LogPlaytestEvent("scrap_pickup","vex_drone",RAIDER_CAPTAIN_NAME,drone.cargo,0,0,0,&location);
                }
                continue;
            }
        }
        // Park on opposite sides of the Jackdaw. A loaded claw can arrive
        // before the first shot, but cannot expend scrap or grant overheal.
        const float angle=fleet.elapsed*1.65f+i*PI;
        const Vector2 radial{std::cos(angle),std::sin(angle)};
        const auto dock=Vector2Add(captain->position,Vector2Scale(radial,captain->radius+23));
        const float gap=fly(drone,dock,drone.cargo ? loadedSpeed : cruise,dt);
        if (gap>12) continue;
        drone.direction=Vector2Negate(radial);
        if (!drone.cargo || captain->health>=captain->maxHealth) continue;
        const float heal=std::min({captain->maxHealth-captain->health,1.5f*drone.cargo,60.f});
        captain->health+=heal;
        fleet.repaired+=heal;
        fleet.scrapUsed+=drone.cargo;
        const PlaytestContact location{drone.position.x,drone.position.y,0,0,i};
        LogPlaytestEvent("enemy_healing","vex_drone",RAIDER_CAPTAIN_NAME,heal,drone.cargo,0,captain->health,&location);
        drone.cargo=0;
        drone.weld=weldDuration;
        SpawnFloatingText(captain->position,TextFormat("VEX +%.0f HP",heal),brass);
    }
}

bool hitDrone(const Laser& bolt,float first) {
    if (!live() || bolt.fromEnemy) return false;
    Drone* target=nullptr;
    for (auto& drone : fleet.drones) {
        if (!drone.hp) continue;
        const auto centre=arena::nearest(drone.position,bolt.previousPosition);
        const flight::hull::Box body{centre,drone.direction,radius,radius};
        const auto t=flight::hull::entry(bolt.beam(),body,bolt.travel());
        if (t && *t<first) { first=*t; target=&drone; }
    }
    if (!target) return false;
    damageDrone(*target,bolt.damage);
    return true;
}

bool touchesDrone(Vector2 centre,float range) {
    if (!live()) return false;
    for (const auto& drone : fleet.drones)
        if (drone.hp && Vector2Length(ContactOffset(centre,drone.position))<=range+radius) return true;
    return false;
}

void blastDrones(Vector2 centre,float range,float damage) {
    if (!live()) return;
    for (auto& drone : fleet.drones)
        if (drone.hp && Vector2Length(ContactOffset(centre,drone.position))<=range+radius)
            damageDrone(drone,int(std::round(damage)));
}
}
