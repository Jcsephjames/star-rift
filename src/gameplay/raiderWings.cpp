#include "raiderWings.hpp"
#include "raiderHunt.hpp"
#include "campaignFlight.hpp"
#include "campaignProfile.hpp"
#include "arcadeText.hpp"
#include "arenaHull.hpp"
#include "bombs.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "engineExhaust.hpp"
#include "laserManager.hpp"
#include "pickups.hpp"
#include "playtestLog.hpp"
#include "runModifiers.hpp"
#include "scrap.hpp"
#include "textures.hpp"
#include <array>

namespace campaign {
namespace hull = flight::hull;
namespace {
constexpr Color mint{107,238,193,255}, ice{94,198,255,255}, warning{255,147,95,255};
float focusTime=0;

// Keep friendly contacts separate from each wing's enemy contact mask.
// Disabled pilots retain their slot for the rest of the hunt.
struct FormationSlot {
    Escort* wing=nullptr; // The first slot is the player.
    FleetContacts contacts{};
    float impactCooldown=0;

    bool alive() const { return wing ? wing->ship.hp>0 : player.life>0; }
    Vector2& pos() const { return wing ? wing->ship.pos : player.position; }
    Vector2& recoil() const { return wing ? wing->ship.recoil : player.velocity; }
    Vector2 motion() const { return Vector2Add(wing ? wing->ship.velocity : player.travelVelocity,recoil()); }
    hull::Pose pose() const { return wing ? raiderWingPose(*wing) : player.pose(); }
};
std::array<FormationSlot,berthCount> formation;

const CampaignCraft& craftOf(const Escort& wing) {
    return craftFor(raiderFlight().factionId(),wing.craft);
}

const char* callsign(const Escort& wing) {
    return wing.pilotId<0 ? roleName(wing.role) : pilotFor(raiderFlight().factionId(),wing.pilotId).callsign;
}

float heading(Vector2 dir) { return std::atan2(dir.y,dir.x)*RAD2DEG+90; }

Vector2 station(int slot) {
    const auto pilot=player.pose();
    const auto behind=Vector2Scale(pilot.forward,slot==2 ? -176.f : -83.f);
    const auto side=Vector2Scale(pilot.right,slot==2 ? 0.f : slot ? -105.f : 105.f);
    return Vector2Add(pilot.centre,Vector2Add(behind,side));
}

void takeHit(Escort& wing,int amount,const char* source) {
    auto& ship=wing.ship;
    const int before=ship.hp;
    const int absorbed=ship.systems.absorb(amount);
    ship.hp=std::max(0,ship.hp-(amount-absorbed));
    ship.hit=std::max(ship.hit,.15f);
    const PlaytestContact location{ship.pos.x,ship.pos.y,ship.velocity.x,ship.velocity.y,wing.berth};
    LogPlaytestEvent("escort_hit",source,callsign(wing),before-ship.hp,amount,absorbed,ship.hp,&location);
    if (!ship.hp) {
        LogPlaytestEvent("escort_disabled",source,callsign(wing),0,0,0,0,&location);
        SpawnShipExplosion(ship.pos);
        SpawnFloatingText(ship.pos,TextFormat("%s DISABLED",callsign(wing)),warning);
    }
}

void damage(Escort& wing,int amount,const char* source) {
    if (wing.ship.hp<=0 || amount<=0) return;
    takeHit(wing,amount,source);
}

// Ships can wrap. Arcade bolts stop at the edge, so line up firing passes
// against real screen positions rather than shooting through empty seams.
const ::Enemy* targetFor(const Escort& wing) {
    const auto& ship=wing.ship;
    const ::Enemy* target=nullptr;
    const float radar=wing.upgrades.detectionBonus();
    const float guardRange=165.f+.5f*radar;
    const float patrolRange=escortRange+radar+(wing.role==Role::Wing ? 140.f : 260.f);
    const auto forward=player.pose().forward;
    float best=0;
    for (const auto& enemy : enemies) {
        if (!enemy.active || enemy.enteringScreen) continue;
        const auto gap=Vector2Subtract(enemy.position,ship.pos);
        const float distance=Vector2Length(gap);
        const auto fromLead=Vector2Subtract(enemy.position,player.position);
        const float toLead=Vector2Length(fromLead);
        // The commander's attack run calls the squad onto the captain.
        // Between passes they screen the player from his reinforcements.
        if (enemy.tier==EnemyTier::FALCON) {
            if (raiderFocusActive()) return &enemy;
            continue;
        }
        // Cover the commander's tail at close range. Beyond that, support
        // the attack the commander is steering into, within about 35 degrees.
        if (toLead>patrolRange) continue;
        if (toLead>guardRange && Vector2DotProduct(forward,fromLead)<.82f*toLead) continue;
        const float alignment=Vector2DotProduct(ship.dir,Vector2Normalize(gap));
        const float score=distance-145*alignment+(wing.role==Role::Wing ? .65f*toLead : 0);
        if (!target || score<best) { target=&enemy; best=score; }
    }
    return target;
}

Vector2 intercept(Vector2 origin,const ::Enemy& enemy,float speed,int training) {
    const auto gap=Vector2Subtract(enemy.position,origin);
    const float a=speed*speed-Vector2LengthSqr(enemy.velocity);
    if (a<=0) return gap;
    const float b=Vector2DotProduct(gap,enemy.velocity);
    const float t=(b+std::sqrt(b*b+a*Vector2LengthSqr(gap)))/a;
    // Rookies trail crossing targets. Straight approaches stay easy to hit.
    const float lead=.60f+.09f*training;
    return Vector2Add(gap,Vector2Scale(enemy.velocity,t*lead));
}

void fly(Escort& wing,int slot,float dt) {
    auto& ship=wing.ship;
    const auto& craft=craftOf(wing);
    const auto& rig=craft.stats;
    const auto* target=targetFor(wing);
    const auto aim=target ? intercept(ship.pos,*target,rig.shotSpeed,wing.training) : Vector2{};
    const bool critical=ship.hp*3<=ship.maxHp;
    auto course=ContactOffset(ship.pos,station(slot));
    if (target && !critical) {
        course=aim;
        // Peel off after a close firing pass to avoid ramming the target.
        if (Vector2Distance(target->position,ship.pos)<165)
            course=Vector2Scale(Vector2{-aim.y,aim.x},slot%2 ? 1.f : -1.f);
    }

    // Salvagers break off to scoop parts. A damaged crew always prioritises
    // a repair, and critically damaged ships fall back to the formation.
    const float bonus=wing.upgrades.detectionBonus();
    if (!critical && (wing.role==Role::Miner || craft.id==magpie.id)) {
        if (const auto* drop=NearestScrapPickup(ship.pos,520+bonus))
            course=ContactOffset(ship.pos,drop->position);
    }
    if (ship.hp<ship.maxHp) {
        if (const auto* repair=NearestRepairPickup(ship.pos,(critical ? 720 : 275)+bonus))
            course=ContactOffset(ship.pos,repair->position);
    }
    // Give the squadron room to turn, including across the arena seam.
    int roll=0;
    float soonest=.55f;
    auto evade=[&](Vector2 gap,Vector2 velocity,float clearance) {
        const auto closing=Vector2Subtract(ship.velocity,velocity);
        const float time=Vector2DotProduct(closing,gap)/std::max(1.f,Vector2LengthSqr(closing));
        if (time<=0 || time>soonest) return;
        const auto miss=Vector2Subtract(gap,Vector2Scale(closing,time));
        if (Vector2LengthSqr(miss)>clearance*clearance) return;
        soonest=time;
        roll=Vector2DotProduct(miss,{-ship.dir.y,ship.dir.x})>0 ? -1 : 1;
    };
    evade(ContactOffset(ship.pos,player.position),player.travelVelocity,player.radius+32);
    for (const auto& ally : raiderFlight().wings)
        if (&ally!=&wing && ally.ship.hp>0)
            evade(ContactOffset(ship.pos,ally.ship.pos),ally.ship.velocity,raiderWingPose(ally).radius()+32);
    for (const auto& enemy : enemies)
        if (enemy.active)
            evade(ContactOffset(ship.pos,enemy.position,enemy.wraps()),enemy.velocity,enemy.radius+32);

    auto angle=heading(ship.dir);
    const float error=rift::AngleDifference(angle,heading(course));
    const float limit=std::abs(error)>42 ? flight::tightTurnRate : flight::normalTurnRate;
    const bool powered=wing.boost>(wing.input.boost || wing.input.brake ? .08f : .55f);
    const bool boost=powered && std::abs(error)<30 && Vector2Length(course)>420;
    const bool brake=powered && (std::abs(error)>55 || Vector2Length(course)<145);
    wing.input={std::clamp(error/dt,-limit,limit),boost,brake,roll};
    const float capacity=wing.upgrades.boostCapacity(craft);
    float reserve=wing.boost*capacity;
    const auto motion=flight::fly(ship.pos,{angle,wing.roll,reserve,wing.stalled,wing.stallTime},
        {rig.speed*wing.upgrades.speedScale(),rig.boost,capacity},wing.input,dt,ship.recoil);
    wing.boost=reserve/capacity;
    ship.pos=WrapPosition(ship.pos,gameWidth,gameHeight);
    ship.dir=flight::forward(angle);
    ship.velocity=motion.travel;
    ship.recoil=Vector2Scale(ship.recoil,std::exp(-12.f*dt));
    const auto body=raiderWingPose(wing);
    EmitEngineExhaust(PilotExhaust(ship.pos,ship.dir,body.scale,wing.input.turnRate,brake,motion.boosting));

    // A pilot has to line up the first volley of each pass. Fast hulls
    // cannot bank a shot while flying back to their station.
    if (!target) { ship.charge=0; return; }
    ship.charge+=dt*flight::fireRateScale(brake);
    const float cooldown=std::max(.22f,rig.cooldown)+.12f-.035f*wing.training;
    if (ship.charge<cooldown) return;
    const auto shot=intercept(ship.pos,*target,rig.shotSpeed,wing.training);
    const auto bearing=Vector2Normalize(shot);
    if (Vector2Length(shot)>rig.range || Vector2DotProduct(ship.dir,bearing)<.994f-.002f*wing.training) return;
    FireVolley(body,bearing,rig.shotSpeed,rig.size,wing.upgrades.power(craft,wing.training),
               rig.range,false,callsign(wing),ship.systems.extraDamage);
    ship.charge=0;
}

void contacts(Escort& wing) {
    auto& ship=wing.ship;
    for (int i=0;i<MAX_ENEMIES;++i) {
        auto& enemy=enemies[i];
        const auto bit=FleetContacts::bit(i);
        bool touching=(ship.contacts.touching&bit)!=0;
        ship.contacts.touching&=~bit;
        if (!enemy.active) continue;
        auto body=raiderWingPose(wing);
        body.centre=arena::nearest(ship.pos,enemy.position,enemy.wraps());
        const auto hit=hull::contact(body,enemy.pose(),Vector2Add(ship.velocity,ship.recoil),enemy.velocity,touching);
        if (touching) ship.contacts.touching|=bit;
        if (!hit) continue;
        if (hit->fresh) {
            const auto incoming=enemy.ship.ComputeMeleeDamage(hit->closing,rift::collisionMultiplier(enemy.tier));
            if (damageRaiderWingContact(wing,int(std::round(incoming))))
                RamRaiderEnemy(enemy,HullDamage(hit->closing,craftOf(wing).stats.power));
            if (!ship.hp) break;
        }
        if (enemy.active)
            hit->separate(ship.pos,enemy.position,ship.recoil,enemy.contactRecoil);
    }
    ship.pos=WrapPosition(ship.pos,gameWidth,gameHeight);
}

void friendlyContacts() {
    SeparateFleet(1+raiderFlight().wings.size(),[](size_t i)->FormationSlot& { return formation[i]; },
        [](FormationSlot& a,FormationSlot& b,bool& touching) {
            if (!a.alive() || !b.alive()) return false;
            auto body=a.pose();
            body.centre=arena::nearest(a.pos(),b.pos());
            const auto hit=hull::contact(body,b.pose(),a.motion(),b.motion(),touching);
            if (!hit) return false;
            hit->separate(a.pos(),b.pos(),a.recoil(),b.recoil());
            a.pos()=WrapPosition(a.pos(),gameWidth,gameHeight);
            b.pos()=WrapPosition(b.pos(),gameWidth,gameHeight);
            // A formation nudge only separates hulls. A head-on crash costs
            // at most 12 per ship, even when both are boosting.
            const int amount=int(std::round(12*Clamp((hit->closing-140.f)/260.f,0.f,1.f)));
            if (hit->fresh && amount>0) {
                if (a.wing) damageRaiderWingContact(*a.wing,amount);
                else {
                    const float incoming=GetEffectiveMeleeDamageTaken(amount);
                    if (damageRaiderLeadContact(amount,incoming,"friendly_collision",callsign(*b.wing),hit->closing))
                        TriggerPlayerHitShake(incoming);
                }
                damageRaiderWingContact(*b.wing,amount);
            }
            return true;
        });
}

void bombs(Escort& wing,float dt) {
    auto& rack=wing.rack;
    const auto& ship=wing.ship;
    rack.tick(dt);
    if (ship.hp>0 && rack.ready()) {
        for (const auto& enemy : enemies) {
            if (enemy.active && rack.tryDrop(ship.pos,ship.dir,arena::nearest(enemy.position,ship.pos,enemy.wraps()),
                                             enemy.velocity,enemy.radius)) break;
        }
    }
    // Deployed charges remain active after the pilot is disabled.
    UpdateEscortBombs(rack,dt);
}
}

hull::Pose raiderWingPose(const Escort& wing) {
    return {craftOf(wing).id,wing.ship.pos,wing.ship.dir,wing.roll};
}

bool damageRaiderWingContact(Escort& wing,int amount) {
    if (wing.ship.hp<=0 || amount<=0) return false;
    const auto slot=std::find_if(formation.begin(),formation.end(),
        [&](const FormationSlot& member) { return member.wing==&wing; });
    if (slot==formation.end() || slot->impactCooldown>0) return false;
    slot->impactCooldown=impactGraceSeconds;
    const int hp=wing.ship.hp;
    takeHit(wing,amount,"collision");
    SpawnLaserImpact(wing.ship.pos,wing.ship.dir);
    if (wing.ship.hp>0)
        SpawnFloatingText(wing.ship.pos,hp==wing.ship.hp ? "SHIELD" : TextFormat("-%d",hp-wing.ship.hp),
                          hp==wing.ship.hp ? ice : warning);
    return true;
}

bool damageRaiderLeadContact(float raw,float finalDamage,const char* kind,const char* source,float closing) {
    if (player.life<=0 || finalDamage<=0 || formation[0].impactCooldown>0) return false;
    formation[0].impactCooldown=impactGraceSeconds;
    ApplyLoggedDamage(kind,source,raw,finalDamage,closing);
    return true;
}

int raiderWingCount() { return raiderFlight().liveWings(); }

bool raiderFocusActive() { return focusTime>=.4f; }

rift::Target raiderTarget(Vector2 from) {
    rift::Target target{player.position,player.travelVelocity,player.radius};
    // Attack the commander unless an escort gets within half that distance.
    float nearest=.25f*Vector2DistanceSqr(player.position,from);
    for (const auto& wing : raiderFlight().wings) {
        const auto& ship=wing.ship;
        const float distance=Vector2DistanceSqr(ship.pos,from);
        if (ship.hp<=0 || distance>=nearest) continue;
        nearest=distance;
        target={ship.pos,ship.velocity,raiderWingPose(wing).radius()};
    }
    return target;
}

void initRaiderWings() {
    focusTime=0;
    formation={};
    int slot=0;
    for (auto& wing : raiderFlight().wings) {
        wing.ship.pos=station(slot);
        formation[1+slot].wing=&wing;
        ++slot;
        wing.ship.dir=flight::forward(player.direction);
    }
}

void updateRaiderWings(float dt) {
    if (dt<=0) return;
    for (auto& member : formation)
        member.impactCooldown=std::max(0.f,member.impactCooldown-dt);
    const auto* captain=GetRiftEncounterStatus().boss;
    const auto toBoss=captain ? Vector2Subtract(captain->position,player.position) : Vector2{};
    const float distance=Vector2Length(toBoss);
    // Allow a little extra room to line up the shot on an approaching captain.
    if (distance<GetEffectiveLaserRange()+100 && Vector2DotProduct(player.pose().forward,toBoss)>.9f*distance)
        focusTime+=dt;
    else focusTime=0;
    int slot=0;
    for (auto& wing : raiderFlight().wings) {
        auto& ship=wing.ship;
        if (ship.hp>0) {
            ship.hit=std::max(0.f,ship.hit-dt);
            ship.systems.update(dt);
            ship.systems.repair(dt,ship.hp,ship.maxHp);
            fly(wing,slot,dt);
            contacts(wing);
        }
        bombs(wing,dt);
        ++slot;
    }
    friendlyContacts();
}

bool hitRaiderWing(const Laser& laser,float first) {
    if (!laser.fromEnemy) return false;
    Escort* hit=nullptr;
    for (auto& wing : raiderFlight().wings) {
        if (!wing.ship.hp) continue;
        auto body=raiderWingPose(wing);
        body.centre=arena::nearest(body.centre,laser.previousPosition);
        if (laser.mayReach(body.centre) && laser.nearer(body,first)) hit=&wing;
    }
    if (!hit) return false;
    damage(*hit,laser.damage,"enemy_laser");
    SpawnLaserImpact(laser.at(first),laser.direction);
    return true;
}

void damageRaiderWings(Vector2 centre,float radius,int amount) {
    for (auto& wing : raiderFlight().wings) {
        if (!wing.ship.hp) continue;
        const float area=hull::coverage(raiderWingPose(wing),arena::nearest(centre,wing.ship.pos),radius);
        damage(wing,int(std::round(amount*area)),"enemy_bomb");
    }
}

void drawRaiderWings(flight::View view) {
    for (const auto& wing : raiderFlight().wings) {
        DrawActiveBombs(wing.rack,ShipStyle::Modern,BombWarning::Fuse,view);
        const auto& ship=wing.ship;
        if (!ship.hp) continue;
        const auto body=raiderWingPose(wing);
        const EquippedHull fitted(body,ship.systems,float(ship.systems.droneTime));
        const auto extent=fitted.extent;
        const auto art=StyledShipTexture(GetShipForType(craftOf(wing).id)->texture,ShipStyle::Modern);
        auto draw=[&](const hull::Pose& copy) {
            if (!view.visible(copy.centre,std::max(70.f,extent))) return;
            fitted.draw(art,copy,heading(ship.dir),std::min(.15f,ship.hit));
            const auto name=callsign(wing);
            const int x=int(copy.centre.x)-ArcadeWidth(name,14)/2, y=int(copy.centre.y-std::max(58.f,extent+16));
            DrawArcadeText(name,x+1,y+1,14,BLACK);
            DrawArcadeText(name,x,y,14,mint);
        };
        draw(body);
        arena::wrappedCopies(body,draw,extent);
    }
}

void drawRaiderWingHud() {
    int y=794-34*int(raiderFlight().wings.size());
    for (const auto& wing : raiderFlight().wings) {
        const auto& ship=wing.ship;
        const bool critical=3*ship.hp<=ship.maxHp;
        const Color tint=critical ? warning : mint;
        DrawRectangle(24,y,252,30,{7,15,29,205});
        DrawRectangle(24,y,3,30,tint);
        DrawArcadeText(callsign(wing),36,y+6,17,tint);
        if (ship.hp>0) {
            DrawRectangle(125,y+11,98,8,{51,66,78,255});
            DrawRectangle(125,y+11,98*ship.hp/ship.maxHp,8,tint);
            if (ship.systems.maxShield)
                DrawRectangle(125,y+6,98*ship.systems.shield/ship.systems.maxShield,3,ice);
            DrawArcadeText(TextFormat("%d",ship.hp),233,y+6,16,WHITE);
        } else DrawArcadeText("DISABLED",125,y+6,16,warning);
        y+=34;
    }
}
}
