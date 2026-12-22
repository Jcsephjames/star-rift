#include "riftDrones.hpp"
#include "arcadeDrones.hpp"
#include "arcadeModels.hpp"
#include "fusions/salvageBay.hpp"
#include "arenaHull.hpp"
#include "bombs.hpp"
#include "pickups.hpp"
#include "effects.hpp"
#include "playtestLog.hpp"
#include "repairDrones.hpp"
#include "runModifiers.hpp"
#include "scrap.hpp"

namespace riftGear {
namespace {
constexpr float pickupFlashSeconds=.18f;
struct Collector {
    Vector2 position{}, direction{0,-1};
    float flash=0;
    bool flying=false;
} collector;

float repairFlash=0;

void updateRepair(float dt) {
    repairFlash=std::max(0.f,repairFlash-dt);
    const int amount=salvageBay::repairPulse({rack});
    if (!amount) return;
    flashRepairDrones();
    const float before=player.life;
    player.life=std::min(player.maxHealth,before+amount);
    const float healed=player.life-before;
    rack.stats[int(Kind::Repair)].restored+=healed;
    const float shield=GrantOverhealShield(amount-healed,true);
    SpawnHealingText(player.position,healed);
    LogPlaytestEvent("healing","equipment","Repair Drones",healed,amount,shield);
}

void updateCollector(float dt) {
    if (!active(Kind::Scrap)) {
        collector={};
        return;
    }
    if (!collector.flying) {
        collector.flying=true;
        collector.position=player.position;
    }
    collector.flash=std::max(0.f,collector.flash-dt);
    // Re-evaluate each frame so a repair pulse or a pilot pickup can redirect the drone.
    const auto* repair = rack.mods.pickupDrone && player.life < player.maxHealth
        ? NearestRepairPickup(collector.position,gameWidth) : nullptr;
    const auto* refill = rack.mods.pickupDrone && !repair ? NearestBombRefill(collector.position) : nullptr;
    const auto* scrap = !repair && !refill ? NearestScrapPickup(collector.position,gameWidth) : nullptr;
    const float phase=elapsed(Kind::Scrap)*2.f;
    const Vector2 orbit{std::cos(phase),std::sin(phase)};
    auto goal = Vector2Add(player.position,Vector2Scale(orbit,player.radius+36.f));
    if (repair) goal = repair->position;
    else if (refill) goal = *refill;
    else if (scrap) goal = scrap->position;
    const auto gap=ContactOffset(collector.position,goal);
    const float distance=Vector2Length(gap);
    if (distance>.001f) collector.direction=Vector2Scale(gap,1.f/distance);
    const float travel=std::min(distance,scrapSpeed()*dt);
    collector.position=WrapPosition(Vector2Add(collector.position,Vector2Scale(collector.direction,travel)),
                                    gameWidth,gameHeight);
    if (distance-travel > GetEffectivePickupRadius(scrapReach()) || game.cardDraftOpen) return;
    if (repair) {
        const float before=player.life;
        CollectDroneRepair(repair);
        rack.stats[int(Kind::Scrap)].restored+=player.life-before;
    } else if (refill) CollectDroneBomb(refill);
    else if (scrap) rack.stats[int(Kind::Scrap)].scrap+=CollectDroneScrap(scrap);
    else return;
    collector.flash=pickupFlashSeconds;
}

void drawCollector(Vector2 point,bool models) {
    constexpr Color ink{11,27,36,255}, gold{255,199,83,255}, teal{80,237,230,255};
    const float grip=collector.flash/pickupFlashSeconds;
    if (grip>0) DrawCircleLinesV(point,14+14*(1-grip),Fade(gold,grip));
    if (models) return;
    const float angle=std::atan2(collector.direction.x,-collector.direction.y)*RAD2DEG;
    auto part=[&](float x,float y,float w,float h,Color color) {
        DrawRectanglePro({point.x,point.y,w,h},{w*.5f-x,h*.5f-y},angle,color);
    };
    const float jet=5+std::sin(elapsed(Kind::Scrap)*38);
    part(0,2,23,12,ink);
    for (int side : {-1,1}) {
        const float x=side*(10-3*grip);
        part(side*6,9,3,jet,teal);
        part(x,-4,6,17,ink);
        part(x,-4,4,14,gold);
        part(x-side*2,-11,7,3,gold);
    }
    DrawPoly(point,6,9,angle,ink);
    DrawPoly(point,6,7,angle,{44,129,142,255});
    if (fused(Fusion::SalvageBay)) {
        const Color mint=grip>0 ? WHITE : Color{113,255,181,255};
        part(0,0,10,3,mint);
        part(0,0,3,10,mint);
    } else DrawPoly(point,6,4,angle,grip>0 ? WHITE : gold);
}
}

void flashRepairDrones() {
    repairFlash=campaign::ShipSystems::repairFlashSeconds;
}

void resetDrones() {
    collector={};
    repairFlash=0;
}

void updateDrones(float dt) {
    if (dt<=0 || player.life<=0 || game.gameOver) return;
    updateRepair(dt);
    updateCollector(dt);
}

void drawDrones() {
    if (player.life<=0) return;
    const int count=repairDroneCount();
    const bool collecting=active(Kind::Scrap) && collector.flying;
    if (!count && !collecting) return;
    const bool models=arcade3d::enabled();
    const float flash=repairFlash/campaign::ShipSystems::repairFlashSeconds;
    auto repairs=[&](auto emit) {
        if (!count) return;
        const auto body=player.pose();
        campaign::ShipSystems swarm{};
        swarm.droneKits=1;
        swarm.repairFlash=repairFlash;
        auto draw=[&](const auto& pose) {
            campaign::drones::forEach(pose,swarm,currentRun.time,1.f,count,[&](const auto& unit) {
                emit(pose,unit);
            });
        };
        draw(body);
        arena::wrappedCopies(body,draw,campaign::drones::extent(body,swarm));
    };
    auto collectors=[&](auto emit) {
        if (!collecting) return;
        for (int y=-int(yWrapping);y<=int(yWrapping);++y) for (int x=-1;x<=1;++x) {
            const Vector2 point{collector.position.x+x*gameWidth,collector.position.y+y*gameHeight};
            if (flight::arena.visible(point,30)) emit(point);
        }
    };

    // Project the weld onto the unmodified hit mask. Draw all wrapped drones
    // in one depth-tested pass after the beams and pickup flash.
    if (!models || flash>0) repairs([&](const auto& pose,const auto& unit) {
        if (flash>0) campaign::drones::drawWeld(pose,unit,flash);
        if (!models) campaign::drones::drawUnit(unit.position,unit.angle,1,unit.thrust);
    });
    if (!models || collector.flash>0) collectors([&](Vector2 p){ drawCollector(p,models); });
    if (!models) return;
    const arcade3d::Overhead camera(265);
    repairs([&](const auto&,const auto& unit){ arcade3d::drawRepairDrone(unit,flash); });
    collectors([&](Vector2 p) {
        arcade3d::drawCollectorDrone(p,collector.direction,elapsed(Kind::Scrap),
                                     collector.flash/pickupFlashSeconds,fused(Fusion::SalvageBay));
    });
}
}
