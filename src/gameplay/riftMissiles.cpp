#include "riftMissiles.hpp"
#include "factionPassives.hpp"
#include "riftEquipment.hpp"
#include "arenaHull.hpp"
#include "audio.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "playtestLog.hpp"
#include <vector>

namespace riftGear {
namespace {
struct Target {
    Enemy* ship;
    unsigned spawnId;
    Enemy* resolve(Vector2 position,float range);
};
struct Missile {
    Vector2 position, direction;
    Target lock;
    float spread, damage;
    float age = 0;
};
struct EscortMissile {
    carrierGroup::Rocket shot;
    Target lock;
};
std::vector<Missile> missiles;
std::vector<EscortMissile> escortMissiles;

struct Lock {
    Enemy* ship;
    float distanceSquared;
};

int acquire(Vector2 origin, std::array<Lock,MAX_ENEMIES>& locks, float range) {
    int count = 0;
    for (auto& ship : enemies) {
        if (!ship.active || ship.enteringScreen) continue;
        const float distance = Vector2LengthSqr(ContactOffset(origin,ship.position,ship.wraps()));
        if (distance <= range*range) locks[count++] = {&ship,distance};
    }
    std::sort(locks.begin(),locks.begin()+count,[](const Lock& a, const Lock& b) {
        return a.distanceSquared < b.distanceSquared;
    });
    return count;
}

void launch() {
    const int index = slotFor(Kind::Missiles);
    auto& slot = rack.slots[index];
    if (slot.recharge > 0 || active(Kind::Phase)) return;
    std::array<Lock,MAX_ENEMIES> locks;
    const int targets = acquire(player.position,locks,missileRange());
    if (!targets) {
        SpawnFloatingText(player.position,"No targets in range",{255,209,112,255});
        return;
    }
    if (!activate(index)) return;
    const auto body = player.pose();
    const int count = missileCount();
    for (int i = 0; i < count; ++i) {
        auto* target = locks[i % targets].ship;
        const float spread = 2.f*i/(count-1) - 1.f;
        const auto start = Vector2Add(body.centre,Vector2Scale(body.right,spread*body.radius()));
        missiles.push_back({start,body.forward,{target,target->spawnId},spread,missileDamage(slot.rank)});
    }
    PlaySfx(SfxId::LASER_FIRE);
    LogPlaytestEvent("equipment_used",buttonLabel(slot.type),name(slot.type),slot.rank,slot.recharge,count,targets);
}

Enemy* Target::resolve(Vector2 position,float range) {
    if (ship->active && ship->spawnId==spawnId && !ship->enteringScreen) return ship;
    std::array<Lock,MAX_ENEMIES> locks;
    if (!acquire(position,locks,range)) return nullptr;
    ship=locks[0].ship;
    spawnId=ship->spawnId;
    return ship;
}

bool impact(Enemy& target,Vector2 start,Vector2 direction,Vector2 gap,Vector2 travel,
            float damage,const char* source) {
    auto hull = target.pose();
    hull.centre = Vector2Add(start,gap);
    const flight::hull::Box nose{start,direction,5,3};
    const auto hit = flight::hull::strike(hull,nose,travel);
    if (!hit && Vector2LengthSqr(gap)>25.f) return false;
    const auto at = Vector2Add(start,Vector2Scale(travel,hit.value_or(0.f)));
    SpawnExplosion(at,SMALL,true,ImpactMaterial::Metal);
    DamageEnemyWithEquipment(target,damage*factionPassives::explosiveMultiplier(),source);
    return true;
}

// Preserve overshoot at arena edges, including for fast homing turns.
Vector2 wrapMissile(Vector2 position) {
    return {std::fmod(position.x+gameWidth,float(gameWidth)),std::fmod(position.y+gameHeight,float(gameHeight))};
}

bool advanceMissile(Missile& missile,float dt) {
    auto* target=missile.lock.resolve(missile.position,missileRange());
    if (!target) return false;
    const auto gap = ContactOffset(missile.position,target->position,target->wraps());
    const float fan = missile.spread * std::max(0.f,1.f-missile.age/.35f);
    missile.direction = Vector2Rotate(Vector2Normalize(gap),fan);
    const auto travel = Vector2Scale(missile.direction,std::min(Vector2Length(gap),680.f*dt));
    if (impact(*target,missile.position,missile.direction,gap,travel,missile.damage,name(Kind::Missiles)))
        return false;
    missile.position = wrapMissile(Vector2Add(missile.position,travel));
    missile.age += dt;
    return missile.age < 4.f;
}

bool advanceMissile(EscortMissile& missile,float dt) {
    auto& shot=missile.shot;
    const auto start=shot.position;
    auto* target=missile.lock.resolve(start,shot.lockRange);
    if (!target) return false;
    const auto gap=ContactOffset(start,target->position,target->wraps());
    const auto travel=shot.advance(gap,dt);
    if (impact(*target,start,shot.direction,gap,travel,shot.damage,name(Fusion::CarrierGroup)))
        return false;
    shot.position=wrapMissile(shot.position);
    return shot.age<4.f;
}
}

void resetMissiles() {
    missiles.clear();
    escortMissiles.clear();
}

void launchEscortMissile(Owner owner,carrierGroup::Launcher& launcher,const flight::hull::Pose& body,int index) {
    std::array<Lock,MAX_ENEMIES> locks;
    if (!acquire(body.centre,locks,missileRange(owner.gear.mods))) return;
    auto shot=launcher.fire(owner,body);
    if (!shot) return;
    auto* target=locks[0].ship;
    escortMissiles.push_back({*shot,{target,target->spawnId}});
    PlaySfx(SfxId::CARRIER_LAUNCH);
    const PlaytestContact port{shot->position.x,shot->position.y,shot->direction.x,shot->direction.y,index};
    LogPlaytestEvent("missile_launch",name(Fusion::CarrierGroup),target->ship.name.c_str(),
                     shot->damage,owner.rank(Kind::Missiles),0,shot->lockRange,&port);
}

void updateMissiles(float dt) {
    if (dt <= 0 || player.life <= 0 || game.gameOver) return;
    missiles.erase(std::remove_if(missiles.begin(),missiles.end(),[dt](Missile& missile) {
        return !advanceMissile(missile,dt);
    }),missiles.end());
    escortMissiles.erase(std::remove_if(escortMissiles.begin(),escortMissiles.end(),[dt](EscortMissile& missile) {
        return !advanceMissile(missile,dt);
    }),escortMissiles.end());
    if (pressed(Kind::Missiles)) launch();
}

void drawMissiles(flight::View view) {
    for (const auto& missile : escortMissiles)
        if (view.visible(missile.shot.position,160)) missile.shot.draw();
    for (const auto& missile : missiles) {
        if (!view.visible(missile.position,38)) continue;
        const auto point = [&](float along, float across = 0.f) {
            const auto d = missile.direction;
            return Vector2{missile.position.x+d.x*along-d.y*across,
                           missile.position.y+d.y*along+d.x*across};
        };
        DrawLineEx(point(-32),point(-5),3,Color{255,112,35,110});
        DrawLineEx(point(-17),point(-5),4,Color{255,174,47,255});
        DrawLineEx(point(-11),point(-5),2,WHITE);
        for (int side : {-1,1}) DrawLineEx(point(-2),point(-7,side*4),2,{253,88,55,255});
        DrawLineEx(point(-5),point(5),5,{175,202,222,255});
        DrawLineEx(point(-4,-1),point(5,-1),2,WHITE);
        DrawTriangle(point(9),point(4,-3),point(4,3),{255,84,48,255});
    }
}
}
