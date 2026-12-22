#include "playtestLog.hpp"
#include "arcadeInput.hpp"
#include <raylib.h>
#include <raymath.h>
#include <vector>
#include <math.h>
#include <stdio.h>

#include "player.hpp"
#include "academy.hpp"
#include "riftEquipment.hpp"
#include "riftMelee.hpp"
#include "raiderHunt.hpp"
#include "arenaHull.hpp"
#include "laser.hpp"
#include "textures.hpp"
#include "globals.hpp"
#include "ship.hpp"
#include "laserManager.hpp"
#include "runModifiers.hpp"
#include "factionPassives.hpp"
#include "arcadeLivery.hpp"
#include "arcadeModels.hpp"
#include "arcadeCosmox.hpp"
#include "arcadeWake.hpp"
#include "engineExhaust.hpp"

Player::Player() {

}
campaign::ShipSystems& Player::systems() {
    // Raider Hunt already launched the campaign lead with its own fitted equipment.
    return campaign::raiderHuntActive() ? campaign::raiderFlight().player.systems : arcadeSystems;
}

void Player::InitPlayer()
{
    position = {gameWidth / 2.0f, gameHeight / 2.0f};
    direction = rotationRate = 0.0f;
    isBoosting = isBraking = false;
    travelVelocity = {};
    roll = {};
    attitude = {};
    velocity = {};
    damageCooldown = 0;
    player.maxHealth = GetEffectiveMaxHealth();
    life = player.maxHealth;

    SetStarshipType(starshipType);
    arcadeSystems = {};
    timeSinceLastShot = 0.0f;

    // Init Lasers
    InitLasers();
}
void Player::RecoverForSurvival() {
    // Never hand control back in the middle of a roll or a collision impulse.
    roll = {};
    attitude = {};
    rotationRate = 0;
    velocity = travelVelocity = {};
    isBoosting = isBraking = false;
    ship.boostTimer = IsBoostDisabled() ? 0.f : GetEffectiveBoostCapacity();
    ship.boostStaller = false;
    ship.boostResetTimer = 0;
}

void Player::Update(float deltaTime)
{
    const auto layout = riftGear::rack.enabled ? FlightLayout::Equipment : FlightLayout::Arcade;
    const auto controls = ReadFlightControls({}, false, layout);
    if (position.y < 30 && !yWrapping) position.y = 30;
    const bool wasStalled = ship.boostStaller;
    const float previousHeading=direction;
    const bool wasBoosting = isBoosting, wasBraking = isBraking, wasDodging = roll.dodging();
    const int overdrive = riftGear::level(riftGear::Kind::Overdrive);
    const float boostFactor = overdrive ? 1.f + (boost - 1.f) * riftGear::overdriveGain() * .01f : boost;
    const float regen = runMods.boostRegenMult + (overdrive ? riftGear::overdriveRegen(overdrive) : 0.f);
    // Only shorten recovery. The manoeuvre itself still lasts half a second.
    roll.recoveryTime = flight::Roll::recovery * (factionPassives::active(ShipAllegiance::REBELLION) ? .75f : 1.f);
    const bool wasRolling = roll.remaining > 0;
    const auto motion = flight::fly(position,
        {direction,roll,ship.boostTimer,ship.boostStaller,ship.boostResetTimer,travelVelocity},
        {GetEffectiveSpeed(),boostFactor,GetEffectiveBoostCapacity(),regen,
         GetEffectiveBoostStallDuration(),IsBoostDisabled(),ship.flipOnControl,
         starshipType == campaign::lifelineId,
         overdrive ? riftGear::overdriveDistance() : flight::Roll::distance},controls,deltaTime,velocity);
    travelVelocity = motion.travel;
    if (academy::lesson == academy::Evasive && !wasRolling && roll.remaining > 0) {
        const float side = controls.roll ? float(controls.roll) : controls.dodge.x;
        academy::evasion = (side > .5f) - (side < -.5f);
    }
    rotationRate = roll.reversing() ? 0.f : controls.turnRate;
    isBraking = controls.brake && !roll.dodging();
    isBoosting = motion.boosting;
    if (!wasBoosting && isBoosting && overdrive)
        ++riftGear::rack.stats[int(riftGear::Kind::Overdrive)].uses;
    if (debugging && !wasStalled && ship.boostStaller)
        printf("Boost staller active, waiting for boost to reset.\n");
    velocity = Vector2Scale(velocity, expf(-12.0f * deltaTime));

    // Resolve the seam before placing this frame’s guns and engine trail.
    const Vector2 beforeWrap = position;
    position = WrapPosition(position, gameWidth, gameHeight);
    if (beforeWrap.x != position.x || beforeWrap.y != position.y) {
        if (academy::lesson == academy::FirstFlight) academy::wrapped = true;
        const PlaytestContact origin{beforeWrap.x, beforeWrap.y, travelVelocity.x, travelVelocity.y, -1};
        LogPlaytestEvent("player_wrap", beforeWrap.x != position.x
            ? (beforeWrap.y != position.y ? "xy" : "x") : "y", "", 0, 0, 0, 0, &origin);
    }
    if (wasStalled != ship.boostStaller) LogPlaytestEvent("boost", ship.boostStaller ? "stall" : "ready");
    if (wasBoosting != isBoosting) LogPlaytestEvent("boost", isBoosting ? "start" : "stop");
    if (wasBraking != isBraking) LogPlaytestEvent("brake", isBraking ? "start" : "stop");
    if (wasDodging != roll.dodging()) LogPlaytestEvent("dodge", roll.dodging() ? "start" : "stop");
    bellowY = position.y > gameHeight + 50.0f;
    if (bellowY) {
        ApplyLoggedDamage("off_arena", "Rift boundary", 0.1f, GetEffectiveAllDamageTaken(0.1f));
        if (life <= 0.0f) return;
    }

    const auto body = pose();
    radius = body.radius();
    const float fireScale = riftGear::phaseFireRateScale();
    const float fireTime = deltaTime * GetPrimaryFireRateScale(isBraking) * fireScale;
    const int extra = systems().extraDamage;
    const int extraDamage = extra ? std::max(1,int(extra*GetEffectiveLaserDamageMult()+.5f)) : 0;
    bool fired = false;
    if (riftGear::level(riftGear::Kind::Plasma)) {
        UpdatePlasmaLaser(body,fireTime,GetEffectiveDamage() * body.guns() + extraDamage);
        timeSinceLastShot = 0.f;
    } else if (fireScale > 0) {
        timeSinceLastShot += fireTime;
        ship.TryAutoFire(timeSinceLastShot, GetEffectiveShotCooldown(), body, shotSpeed,
                         GetEffectiveDamage(), GetEffectiveLaserRange(), extraDamage);
        fired = timeSinceLastShot == 0.f;
    }
    if (ArcadeModelsEnabled() && !runMods.campaignHull)
        attitude.update(deltaTime,rotationRate,isBraking ? .15f : isBoosting ? 1.f : .55f,
                        fired,roll,direction);
    FireReflections(body);
    if (fireScale > 0) UpdatePassiveLaser(deltaTime * fireScale);

    const bool flipped=ship.flipOnControl && controls.flip &&
        std::abs(std::remainder(direction-previousHeading,360.f))>120.f;
    const bool modelTrail=!runMods.campaignHull &&
        arcade3d::recordTrail(ship.type,body,attitude,deltaTime,true,roll,flipped);
    // Custom wakes follow the rendered hull, including its seam copies.
    if (!runMods.campaignHull && arcadeCosmox::equipped(starshipType)) return;
    auto exhaust = PilotExhaust(position,body.forward,body.along,rotationRate,isBraking,isBoosting);
    exhaust.modelTrail=modelTrail;
    EmitEngineExhaust(exhaust);

    arena::wrappedCopies(body,[&](const auto& copy) {
        exhaust.position = copy.centre;
        EmitEngineExhaust(exhaust);
    });
}

void Player::Draw(float gameWidth, float gameHeight) {
    const Texture2D art = StyledShipTexture(ship.texture);
    const auto* look=runMods.campaignHull ? nullptr : arcadeCosmox::equipped(starshipType);
    Color shipTint = WHITE;
    if (riftGear::active(riftGear::Kind::Phase)) shipTint = {185,143,255,255};
    else if (riftGear::active(riftGear::Kind::Cloak)) shipTint = {116,248,238,105};
    const auto body = pose();
    const auto& gear = systems();
    const EquippedHull hull(body,gear,float(gear.droneTime));
    const bool hazard = look && look->preset==3;
    auto draw = [&](const flight::hull::Pose& copy) {
        DrawCrossThrust(copy, roll);
        if (!arcade3d::drawPlayer(copy,attitude,roll,shipTint,hazard)) {
            if (look && life>0) {
                // Sprite styles have no GLB sockets. Use a single centreline bell.
                const auto rear=Vector2Negate(copy.forward);
                const float length=flight::hull::reach(copy,rear);
                const arcade3d::FlightWake wake{copy.centre+rear*(length*.86f),rear,copy.right,
                    isBraking?.15f:isBoosting?1.f:.55f,length*.36f,currentRun.time,shipTint.a/255.f};
                BeginBlendMode(BLEND_ADDITIVE);
                wake.trail(*look);
                wake.plume(*look);
                EndBlendMode();
            }
            const auto tint=look?arcade3d::fallbackTint(starshipType,*look,shipTint):shipTint;
            hull.draw(art,copy,direction,0,tint);
            if (hazard) arcadeLivery::drawHazardPaint(art,copy,direction,float(shipTint.a) / 255);
        }
        if (life > 0.0f) riftGear::drawMelee(copy,look && look->reward==2);
        if (!debugging) return;
        const auto& mask = copy.model.sprite;
        for (int i=0; i<mask.count; ++i) {
            const auto b = flight::hull::patch(copy,mask.blocks[i]);
            DrawRectanglePro({b.centre.x,b.centre.y,b.halfWidth*2,b.halfLength*2},
                             {b.halfWidth,b.halfLength},direction,Fade(GREEN,.4f));
        }
        for (int i=0; i<copy.guns(); ++i) DrawCircleV(copy.muzzle(i),2,RED);
    };
    draw(body);
    const float fittings=look ? flight::hull::caravanSize*2.f :
        ArcadeModelsEnabled() && !runMods.campaignHull ? body.radius()*1.65f : 0.f;
    arena::wrappedCopies(body,draw,std::max({hull.extent,riftGear::meleeExtent(body),fittings,
                                             attitude.trail.extent()}));
    if (debugging) {
        DrawText(TextFormat("Position: (%.2f, %.2f)", position.x, position.y), 10, 20, 20, WHITE);
        DrawText(TextFormat("Direction: %.2f", direction), 10, 40, 20, WHITE);
        DrawText(TextFormat("Speed: %.2f", speed), 10, 60, 20, WHITE);
    }
    if (bellowY && life > 0.0f) {
        // Clamp arrow X so it stays inside screen bounds
        float arrowX = position.x;
        if (arrowX < 20) arrowX = 20;
        else if (arrowX > gameWidth - 20) arrowX = gameWidth - 20;
    
        Vector2 arrowPos = { arrowX, gameHeight - 30.0f };
    
        // Triangle points relative to arrowPos, pointing upwards by default
        Vector2 point1 = { 0, -27 };  // Top tip of arrow
        Vector2 point2 = { -10, 0 };  // Bottom left
        Vector2 point3 = { 10, 0 };   // Bottom right
    
        // Rotate points by player's direction (in degrees)
        float rad = (direction) * (PI / 180.0f);
    
        // Function to rotate a point around origin (0,0)
        auto RotatePoint = [rad](Vector2 p) {
            return Vector2{
                p.x * cosf(rad) - p.y * sinf(rad),
                p.x * sinf(rad) + p.y * cosf(rad)
            };
        };
    
        Vector2 rPoint1 = RotatePoint(point1);
        Vector2 rPoint2 = RotatePoint(point2);
        Vector2 rPoint3 = RotatePoint(point3);
    
        // Translate rotated points to arrowPos on screen
        rPoint1.x += arrowPos.x;
        rPoint1.y += arrowPos.y;
    
        rPoint2.x += arrowPos.x;
        rPoint2.y += arrowPos.y;
    
        rPoint3.x += arrowPos.x;
        rPoint3.y += arrowPos.y;
    
        DrawTriangle(rPoint1, rPoint2, rPoint3, RED);
    }
}
void Player::SetStarshipType(int type)
{
    if (type < 0 || type >= MAX_SHIPS) {
        type = 0;
    }
    starshipType = type;
    ::starshipType = type;
    attitude.trail={};

    ship = *GetShipForType(type);

    radius = pose().radius();
    speed = ship.speed;
    boost = ship.boost;
    damage = ship.damage;
    shotSpeed = ship.shotSpeed;
    shotCooldown = ship.shotCooldown;

    ship.boostTimer = ship.maxBoost;
    ship.boostStaller = false;
    ship.boostResetTimer = 0.0f;
}
