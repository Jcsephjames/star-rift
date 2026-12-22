#include "captainGear.hpp"
#include "arcadeDrones.hpp"
#include "arcadeModels.hpp"
#include "arcadeScrap.hpp"
#include "arenaHull.hpp"
#include "bombs.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "playtestLog.hpp"
#include "riftMelee.hpp"
#include "runModifiers.hpp"
#include "scrap.hpp"

namespace riftGear {
namespace {
using flight::hull::Pose;
constexpr Color teal{104,224,218,255}, orange{255,148,82,255}, gold{255,193,84,255};
constexpr float pulseRadius=185.f, swarmReach=185.f, towTime=.22f;

struct Tow {
    Vector2 drop{};
    float left=0;
    // The pickup slot can be reused before the visible tow finishes.
    float rotation=0,spin=0,age=0;
    int amount=0;
};
struct {
    float siegeLeft=0;
    int charge=0;
    std::array<Tow,3> swarm{};
} state;

// Each segment of the drawn barrier is also a swept laser target.
flight::hull::Box panel(const Pose& body, int i) {
    const float radius=fieldRadius(body)+13.f;
    const auto outward=Vector2Rotate(body.forward,i*20.f*DEG2RAD);
    return {Vector2Add(body.centre,Vector2Scale(outward,radius)),outward,3.f,
            radius*std::tan(10.f*DEG2RAD)};
}

void discharge() {
    SpawnBombDetonation(player.position,pulseRadius,false);
    bomb::BlastKills blast;
    for (auto& enemy : enemies) {
        if (!enemy.active) continue;
        const auto centre=arena::nearest(player.position,enemy.position,enemy.wraps());
        const float area=flight::hull::coverage(enemy.pose(),centre,pulseRadius);
        if (area<=0) continue;
        DamageEnemyWithEquipment(enemy,(20.f+state.charge)*area,name(Kind::Siege));
        if (!enemy.active) blast.record();
    }
}

void drawField(const Pose& body) {
    for (int i=-3;i<=3;++i) {
        const auto p=panel(body,i);
        const auto edge=Vector2Scale(p.right(),p.halfWidth);
        const auto a=Vector2Subtract(p.centre,edge), b=Vector2Add(p.centre,edge);
        DrawLineEx(a,b,14,Fade(orange,.24f));
        DrawLineEx(a,b,6,orange);
        DrawLineEx(a,b,2,Fade(WHITE,.35f+state.charge*.02f));
        DrawCircleV(a,3,WHITE);
        if (i==3) DrawCircleV(b,3,WHITE);
    }
}

void drawSwarm(const Pose& body) {
    const bool models=arcade3d::enabled();
    const float radius=fieldRadius(body)+27.f;
    float phase=elapsed(Kind::Swarm)*2.8f;
    struct Flight { Vector2 drone,direction,cargo; };
    std::array<Flight,std::size(state.swarm)> flights{};
    for (std::size_t i=0;i<state.swarm.size();++i) {
        const auto& tow=state.swarm[i];
        const Vector2 radial{std::cos(phase),std::sin(phase)};
        const auto drone=Vector2Add(body.centre,Vector2Scale(radial,radius));
        auto& f=flights[i];
        f.drone=drone;
        f.direction={-radial.y,radial.x};
        if (tow.left>0) {
            const auto drop=Vector2Add(body.centre,ContactOffset(player.position,tow.drop));
            const auto cargo=Vector2Lerp(drone,drop,tow.left/towTime);
            DrawLineEx(drone,cargo,2,Fade(gold,.7f));
            if (models) {
                f.cargo=cargo;
                if (Vector2DistanceSqr(drop,drone)>1) f.direction=Vector2Normalize(drop-drone);
            } else DrawPoly(cargo,4,6,45,gold);
        }
        const float angle=phase*RAD2DEG;
        DrawRing(body.centre,radius-2,radius+2,angle-30,angle,6,Fade(gold,.5f));
        if (!models) {
            DrawPoly(drone,6,10,angle,{23,31,43,255});
            DrawPolyLinesEx(drone,6,9,angle,2,gold);
            DrawCircleV(drone,4,tow.left>0 ? WHITE : gold);
        }
        phase+=2*PI/state.swarm.size();
    }
    if (!models) return;
    const arcade3d::Overhead camera(265);
    for (std::size_t i=0;i<flights.size();++i) {
        const auto& f=flights[i];
        const auto& tow=state.swarm[i];
        const float age=towTime-tow.left;
        if (tow.left>0) arcade3d::drawScrap(f.cargo,6,tow.rotation+tow.spin*age,tow.age+age,1,tow.amount);
        arcade3d::drawCollectorDrone(f.drone,f.direction,elapsed(Kind::Swarm),
                                     tow.left>0 ? age/towTime : 0.f,false,.71f);
    }
}
}

void resetCaptainGear() { state={}; }

bool blockSiegeLaser(const Laser& laser, const Pose& pilot, float first) {
    if (Vector2DotProduct(laser.direction,pilot.forward)>=0 ||
        !laser.mayReach(pilot.centre,fieldRadius(pilot)+20.f)) return false;
    bool blocked=false;
    for (int i=-3;i<=3;++i) {
        const auto hit=flight::hull::entry(laser.beam(),panel(pilot,i),laser.travel());
        if (!hit || *hit>=first) continue;
        first=*hit;
        blocked=true;
    }
    if (!blocked) return false;
    state.charge=std::min(30,state.charge+laser.damage);
    SpawnLaserImpact(laser.at(first),laser.direction);
    return true;
}

void updateCaptainGear(float dt) {
    if (dt<=0 || player.life<=0 || game.gameOver) return;
    auto& sample=rack.prototype;
    const bool sampleSiege=sample.type==Kind::Siege && sample.left>0;
    sample.left=std::max(0.f,sample.left-dt);
    // A held boost from the kill cannot spend the sample. A new press works
    // even with Fortress Hull, which disables propulsion but not this item.
    if (sample.ready() && !active(*sample.type) &&
        (IsKeyPressed(KEY_LEFT_SHIFT) || PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1))) {
        sample.span=sample.left=duration(*sample.type,1);
        ++rack.stats[int(*sample.type)].uses;
        LogPlaytestEvent("equipment_used","prototype",name(*sample.type),1,0,0,sample.span);
    }
    // Overclock can allow a fresh activation on the frame the last field ends.
    // Replacing the field instead discards its charge without dealing damage.
    const float left=remaining(Kind::Siege);
    if (state.siegeLeft>0 && (!left || left>state.siegeLeft)) {
        if (sampleSiege || level(Kind::Siege)) discharge();
        state.charge=0;
    }
    state.siegeLeft=left;
    if (!active(Kind::Swarm)) {
        state.swarm={};
        return;
    }
    const float reach=GetEffectivePickupRadius(swarmReach);
    for (auto& tow : state.swarm) tow.left=std::max(0.f,tow.left-dt);
    for (auto& tow : state.swarm) {
        if (tow.left>0 || game.cardDraftOpen) continue;
        const auto* drop=NearestScrapPickup(player.position,reach);
        if (!drop) break;
        // Claim immediately so a normal scoop or Scrap Drone cannot claim it again.
        tow={drop->position,towTime,drop->rotation,drop->spinSpeed,rift::scrapLifetime-drop->lifetime,drop->amount};
        rack.stats[int(Kind::Swarm)].scrap+=CollectDroneScrap(drop);
    }
}

void drawCaptainGear() {
    const bool cloaked=active(Kind::Cloak), siege=active(Kind::Siege), swarm=active(Kind::Swarm);
    if (player.life<=0 || !(cloaked || siege || swarm)) return;
    const auto body=player.pose();
    auto draw=[&](const Pose& copy) {
        if (cloaked) {
            const float r=fieldRadius(copy), t=elapsed(Kind::Cloak);
            for (int i=0;i<3;++i) {
                const float a=120.f*i+90.f*t;
                DrawRing(copy.centre,r-2,r+1,a,a+52,10,Fade(teal,.85f));
                DrawRing(copy.centre,r-7,r-5,a+12,a+32,6,Fade(WHITE,.65f));
            }
        }
        if (siege) drawField(copy);
        if (swarm) drawSwarm(copy);
    };
    draw(body);
    arena::wrappedCopies(body,draw,swarm ? GetEffectivePickupRadius(swarmReach) : fieldRadius(body)+22.f);
}
}
