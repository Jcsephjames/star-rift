#include "fusions/solarEngine.hpp"
#include "fusionCombat.hpp"
#include "shipCollision.hpp"

namespace riftGear::solarEngine {
namespace {
Vector2 offset(Vector2 from, Vector2 to, Vector2 world) {
    auto delta=Vector2Subtract(to,from);
    if (world.x>0) delta.x=std::remainder(delta.x,world.x);
    if (world.y>0) delta.y=std::remainder(delta.y,world.y);
    return delta;
}
}

void Wake::clear() {
    patches.clear();
    emitting=solar=sticky=false;
    damage=lifetime=selfBurn=selfCooldown=0;
    sinceCrest=0;
}

// Contact and lingering fire use one cooldown for each target.
bool Wake::burnTick(float dt, bool contact, float& cooldown, float& remaining) const {
    cooldown=std::max(0.f,cooldown-dt);
    const bool lingering=remaining>0 && remaining+.00001f>=dt;
    remaining=contact && sticky ? stickyDuration : std::max(0.f,remaining-dt);
    if ((!contact && !lingering) || cooldown>.00001f) return false;
    cooldown=burnInterval;
    return true;
}

void Wake::emit(Vector2 nozzle, float radius, Vector2 world) {
    // Distance sampling avoids gaps at high boost speeds and low frame rates.
    auto add=[&](Vector2 p) {
        if (world.x>0) p.x=std::fmod(p.x+world.x,world.x);
        if (world.y>0) p.y=std::fmod(p.y+world.y,world.y);
        patches.push_back({p,0,radius,sinceCrest==0});
        sinceCrest=(sinceCrest+1)%5;
    };
    if (!emitting || patches.empty()) {
        sinceCrest=0;
        add(nozzle);
        return;
    }
    const auto start=patches.back().position;
    const auto gap=offset(start,nozzle,world);
    const float distance=Vector2Length(gap);
    constexpr float spacing=10.f;
    for (float step=spacing; step<=distance; step+=spacing)
        add(Vector2Add(start,Vector2Scale(gap,step/distance)));
}

bool Wake::update(Owner owner, const flight::hull::Pose& body, bool boosting, float dt, Vector2 world) {
    const int rank=owner.rank(Kind::Flame);
    if (!owner.gear.enabled || !rank) {
        if (lifetime>0) clear();
        return false;
    }
    if (dt<=0) return false;
    const auto& mods=owner.gear.mods;
    const bool phased=owner.active(Kind::Phase);
    solar=owner.has(Fusion::SolarEngine);
    sticky=mods.stickyFlames;
    damage=solar ? solarDamage(rank,mods) : flameDamage(rank,mods);
    lifetime=flameLifetime(mods);
    for (auto& patch : patches) {
        patch.age+=dt;
        patch.radius=solar ? solarRadius(patch.age,mods) : flameRadius(mods);
    }
    while (!patches.empty() && patches.front().age>=lifetime) patches.pop_front();
    if (boosting && !phased)
        emit(Vector2Subtract(body.centre,Vector2Scale(body.forward,body.radius())),flameRadius(mods),world);
    emitting=boosting && !phased;

    if (solar) {
        selfBurn=selfCooldown=0;
        return false;
    }
    // The unfused nozzle only becomes hazardous after the hull has cleared it.
    bool touching=false;
    for (auto& patch : patches) {
        const auto point=Vector2Add(body.centre,offset(body.centre,patch.position,world));
        if (!flight::hull::intersects(body,point,patch.radius)) patch.clearedOwner=true;
        else if (patch.clearedOwner) touching=true;
    }
    return burnTick(dt,touching && !phased,selfCooldown,selfBurn) && !phased;
}
} // namespace riftGear::solarEngine
