#include "riftInterceptors.hpp"
#include "arcadeModels.hpp"
#include "arenaHull.hpp"
#include "campaignFaction.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "engineExhaust.hpp"
#include "globals.hpp"
#include "laserManager.hpp"
#include "fusions/carrierGroup.hpp"
#include "riftMissiles.hpp"
#include "textures.hpp"

namespace riftGear {
namespace {
constexpr float inboundHeading = 180.f;
constexpr Color friendlyTint{192,255,231,255}, friendlyBolt{107,238,193,255};

struct Interceptor : rift::Pilot {
    const campaign::CampaignCraft* craft = nullptr;
    Vector2 position{};
    int hull = 0;
    carrierGroup::Launcher launcher;
    arcade3d::Attitude attitude;
    bool entering = true, departing = false;

    flight::hull::Pose pose() const {
        return {flight::hull::layout(craft->id,shipStyle),position,flight::forward(direction)};
    }

    bool inCombat() const { return hull > 0 && !entering && !departing; }
};

std::array<Interceptor, 2> fighters{};
bool sortieActive = false;

void launchInterceptors() {
    using namespace campaign;
    const std::array<const CampaignCraft*,3> choices =
        player.ship.allegiance == ShipAllegiance::OUTCASTS
            ? std::array<const CampaignCraft*,3>{&shrike,&jackdaw,&magpie}
        : player.ship.allegiance == ShipAllegiance::EMPIRE
            ? std::array<const CampaignCraft*,3>{&sootMoth,&cinderHauler,&blackDraft}
            : std::array<const CampaignCraft*,3>{&quickDraft,&kestrel,&boilerLance};
    std::size_t slot = 0;
    for (const auto* craft : choices) {
        if (craft->id == player.ship.type) continue;
        auto& fighter = fighters[slot];
        fighter = {};
        fighter.craft = craft;
        fighter.hull = craft->hull;
        fighter.direction = fighter.runHeading = inboundHeading;
        fighter.breakDirection = slot == 0 ? -1.f : 1.f;
        fighter.playstyle = EnemyPlaystyle::FIRING_RUN;
        fighter.position = {gameWidth * (.40f + .20f * slot),0};
        fighter.position.y = -fighter.pose().radius() - 6.f - 22.f * slot;
        if (++slot == fighters.size()) break;
    }
}

const Enemy* nearestEnemy(Vector2 position) {
    const Enemy* target = nullptr;
    float nearest = INFINITY;
    for (const auto& enemy : enemies) {
        if (!enemy.active || enemy.enteringScreen) continue;
        const float distance = Vector2DistanceSqr(position,enemy.position);
        if (distance >= nearest) continue;
        nearest = distance;
        target = &enemy;
    }
    return target;
}
}

void resetInterceptors() {
    fighters = {};
    sortieActive = false;
}

void updateInterceptors(float dt) {
    if (player.life <= 0 || game.gameOver) {
        resetInterceptors();
        return;
    }
    if (dt <= 0) return;

    const bool activeSortie = active(Kind::Interceptors);
    if (activeSortie && !sortieActive) launchInterceptors();
    sortieActive = activeSortie;

    for (auto& fighter : fighters) {
        if (fighter.hull <= 0) continue;
        const auto& ship = *GetShipForType(fighter.craft->id);
        const auto previous = fighter.position;
        const float previousHeading = fighter.direction;
        bool fired = false;
        fighter.beginStep(dt);
        const auto emit = [&](float heading) {
            fired = true;
            const auto start = activeLasers.size();
            FireVolley(fighter.pose(),flight::forward(heading),ship.shotSpeed,ship.laserSize,
                       ship.damage,ship.laserRange,false,name(Kind::Interceptors));
            for (auto i = start; i < activeLasers.size(); ++i) {
                activeLasers[i].color = friendlyBolt;
                activeLasers[i].fromInterceptor = true;
            }
        };
        rift::FighterAI ai{fighter,fighter.position,ship.speed,ship.shotCooldown,GetRandomValue,emit};
        const float radius = fighter.pose().radius();
        if (!activeSortie) {
            fighter.departing = true;
            ai.move(inboundHeading,dt,2.f);
            if (fighter.position.y > gameHeight + radius) fighter.hull = 0;
        } else if (fighter.entering) {
            ai.straight(dt,1.5f,true);
            fighter.entering = fighter.position.y < radius;
        } else if (const auto* enemy = nearestEnemy(fighter.position)) {
            ai.update(dt,{enemy->position,enemy->velocity,enemy->radius},{},radius);
        } else {
            const auto patrol = Vector2{gameWidth * .5f,gameHeight * .45f};
            const auto course = Vector2Subtract(patrol,fighter.position);
            const float angle = std::atan2(course.y,course.x) * RAD2DEG + 90.f;
            ai.move(rift::NormalizeAngle(angle + fighter.breakDirection * 75.f),dt);
        }
        fighter.finishStep(dt,fighter.position,previous,previousHeading);
        if (ArcadeModelsEnabled())
            fighter.attitude.update(dt,fighter.rotationRate,fighter.thrustIntensity*fighter.thrustBoost,fired);
        if (fighter.inCombat()) fighter.position = WrapPosition(fighter.position,gameWidth,gameHeight);
        if (fighter.inCombat() && fighter.launcher.ready(Owner{rack},dt))
            launchEscortMissile(Owner{rack},fighter.launcher,fighter.pose(),int(&fighter-fighters.data()));
        if (fighter.hull > 0) {
            auto exhaust=FighterExhaust(fighter.position,fighter.pose().scale,fighter);
            exhaust.modelTrail=arcade3d::recordTrail(fighter.craft->id,fighter.pose(),fighter.attitude,
                                                     dt,fighter.inCombat());
            EmitEngineExhaust(exhaust);
        }
    }
}

rift::Target interceptorTarget(Vector2 position, rift::Target target) {
    float nearest = Vector2DistanceSqr(position,target.position);
    for (const auto& fighter : fighters) {
        if (!fighter.inCombat()) continue;
        const float distance = Vector2DistanceSqr(position,fighter.position);
        if (distance >= nearest) continue;
        nearest = distance;
        target = {fighter.position,fighter.velocity,fighter.pose().radius()};
    }
    return target;
}

int nearestInterceptor(const Laser& laser, float& first) {
    int hit = -1;
    for (std::size_t i = 0; i < fighters.size(); ++i) {
        const auto& fighter = fighters[i];
        if (fighter.hull > 0 && laser.mayReach(fighter.position) && laser.nearer(fighter.pose(),first))
            hit = int(i);
    }
    return hit;
}

void hitInterceptor(int index, const Laser& laser, float t) {
    auto& fighter = fighters[index];
    fighter.hull = std::max(0,fighter.hull - laser.damage);
    fighter.hitFlashTimer = .15f;
    SpawnLaserImpact(laser.at(t),laser.direction);
    if (!fighter.hull) {
        arcade3d::breakApart(fighter.craft->id,fighter.pose(),fighter.velocity);
        SpawnExplosion(fighter.position,SMALL);
    }
}

void drawInterceptors(flight::View view) {
    if (player.life <= 0 || game.gameOver) return;
    for (const auto& fighter : fighters) {
        if (fighter.hull <= 0) continue;
        const auto body = fighter.pose();
        const float extent=std::max(body.radius()*1.65f,fighter.attitude.trail.extent());
        const auto art = StyledShipTexture(GetShipForType(fighter.craft->id)->texture);
        auto draw = [&](const auto& copy) {
            if (!view.visible(copy.centre,extent)) return;
            if (!arcade3d::drawEscort(fighter.craft->id,copy,fighter.attitude,
                                      float(fighter.hull)/fighter.craft->hull,fighter.hitFlashTimer,friendlyTint))
                DrawFlightShip(art,copy,fighter.direction,fighter.hitFlashTimer,friendlyTint);
            if (fighter.inCombat()) fighter.launcher.drawFlash(copy);
        };
        draw(body);
        if (fighter.inCombat() && ArcadeModelsEnabled()) arena::wrappedCopies(body,draw,extent);
        if (!view.visible(body.centre,body.radius())) continue;
        if (fighter.hull < fighter.craft->hull) {
            const Vector2 bar{body.centre.x - 15.f,body.centre.y + body.radius() + 4.f};
            DrawRectangleV(bar,{30,3},Fade(BLACK,.75f));
            DrawRectangleV(bar,{30.f * fighter.hull / fighter.craft->hull,3},friendlyBolt);
        }
    }
}
}
