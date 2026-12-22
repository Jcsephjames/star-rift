#include "fighterAI.hpp"
#include <raymath.h>

namespace rift {
static const float REPOSITION_DURATION = 2.0f;
static const float FIRING_RUN_DURATION = 3.5f;
static const float PURSUE_DURATION = 3.0f;

float collisionMultiplier(EnemyTier tier) {
    switch (tier) {
        case EnemyTier::RARE: return 1.1f;
        case EnemyTier::ELITE:
        case EnemyTier::WING_LEADER: return 1.2f;
        case EnemyTier::FALCON:
        case EnemyTier::ADMIRAL: return 1.35f;
        case EnemyTier::DEATH_STAR: return 0.6f;
        default: return 1.0f;
    }
}

Target Pilot::track(float dt, const Target& sighting) {
    Target estimate = sightings.observe(dt,sighting);
    // Continue to expect straight flight until the change of course registers.
    estimate.position = Vector2Add(estimate.position,Vector2Scale(estimate.travelVelocity,sightings.age()));
    return estimate;
}

void Pilot::beginStep(float dt) {
    hitFlashTimer = fmaxf(0,hitFlashTimer-dt);
    collisionDamageCooldown = fmaxf(0,collisionDamageCooldown-dt);
    thrustIntensity = .55f;
    thrustBoost = 1;
}

void Pilot::finishStep(float dt, Vector2& position, Vector2 previous, float previousHeading) {
    flight::advance(position,{},dt,contactRecoil);
    velocity = dt>0 ? Vector2Scale(Vector2Subtract(position,previous),1.f/dt) : Vector2{};
    contactRecoil = Vector2Scale(contactRecoil,expf(-12.f*dt));
    rotationRate = dt>0 ? AngleDifference(previousHeading,direction)/dt : 0;
}

EnemyPlaystyle pickPlaystyle(EnemyTier tier, int roll) {
    int stalkerMax;
    int firingRunMax;

    switch (tier) {
        case EnemyTier::RARE:
            // TIE Bomber / Y-Wing — slightly more firing runs
            stalkerMax = 27;
            firingRunMax = 69;
            break;
        case EnemyTier::ELITE:
            // Death Fighter / Ship Two / Star Fighter — pursue more
            stalkerMax = 27;
            firingRunMax = 58;
            break;
        default:
            // Grunts and Falcon keep the baseline mix
            stalkerMax = 40;
            firingRunMax = 70;
            break;
    }

    if (roll < stalkerMax) return EnemyPlaystyle::STALKER;
    if (roll < firingRunMax) return EnemyPlaystyle::FIRING_RUN;
    return EnemyPlaystyle::PURSUE;
}

void FighterAI::turnToward(float desiredAngle, float turnSpeed, float deltaTime) {
    float angleDiff = AngleDifference(pilot.direction, desiredAngle);
    if (fabsf(angleDiff) <= turnSpeed * deltaTime) {
        pilot.direction = desiredAngle;
    } else {
        pilot.direction += (angleDiff > 0.0f ? turnSpeed : -turnSpeed) * deltaTime;
    }
    pilot.direction = NormalizeAngle(pilot.direction);
}

void FighterAI::fire(float direction, bool peelAfter) {
    emit(direction);
    pilot.timeSinceLastShot = 0;
    if (peelAfter) pilot.repositionTimer = REPOSITION_DURATION + random(0,6) / 10.f;
}

void FighterAI::move(float desiredAngle, float deltaTime, float thrustScale) {
    float turnSpeed = 125.f;
    if (avoid) {
        auto check = avoid(desiredAngle,turnSpeed,false);
        if (check) {
            thrustScale *= .7f;
            check();
        }
    }
    const float previousHeading = pilot.direction;
    turnToward(desiredAngle, turnSpeed, deltaTime);

    float angleDiff = AngleDifference(pilot.direction, desiredAngle);
    float thrust = speed * 0.72f * thrustScale;
    float turnPenalty = 1.0f - fminf(fabsf(angleDiff) / 160.0f, 1.0f) * 0.2f;

    pilot.thrustIntensity = fmaxf(pilot.thrustIntensity, 0.55f + 0.3f * thrustScale);
    pilot.thrustBoost = fmaxf(pilot.thrustBoost, thrustScale > 1.0f ? thrustScale : 1.0f);

    const float degrees = AngleDifference(previousHeading,pilot.direction);
    flight::advance(position,flight::velocity(pilot.direction,degrees,thrust*turnPenalty,1.f,false,false),deltaTime);
}

void FighterAI::straight(float deltaTime, float thrustScale, bool lockHeading) {
    float heading = pilot.runHeading;
    float turnSpeed = 0;
    auto check = !lockHeading && avoid ? avoid(heading,turnSpeed,true) : ThreatCheck{};
    float degrees = 0;
    if (check) {
        thrustScale *= .7f;
        const float previousHeading = pilot.direction;
        turnToward(heading, turnSpeed, deltaTime);
        degrees = AngleDifference(previousHeading,pilot.direction);
        pilot.runHeading = pilot.direction;
        check();
    } else {
        pilot.direction = heading;
    }
    float thrust = speed * 0.85f * thrustScale;
    pilot.thrustIntensity = fmaxf(pilot.thrustIntensity, 0.65f + 0.35f * thrustScale);
    pilot.thrustBoost = fmaxf(pilot.thrustBoost, thrustScale > 1.0f ? thrustScale : 1.0f);
    flight::advance(position,flight::velocity(pilot.direction,degrees,thrust,1.f,false,false),deltaTime);
}

void FighterAI::reposition(float deltaTime, float angleToPlayer) {
    pilot.repositionTimer -= deltaTime;
    float peelAmount = 130.0f + (1.0f - fmaxf(pilot.repositionTimer, 0.0f) / REPOSITION_DURATION) * 40.0f;
    float desiredAngle = NormalizeAngle(angleToPlayer + pilot.breakDirection * peelAmount);
    move(desiredAngle, deltaTime, 1.05f);
}

void FighterAI::startTelegraph(float fireDirection) {
    if (pilot.telegraphTimer > 0.0f) return;

    pilot.telegraphTimer = telegraphDuration;
    pilot.pendingFireDirection = fireDirection;
}

void FighterAI::endCommit() {
    pilot.commitTimer = 0.0f;
    pilot.repositionTimer = REPOSITION_DURATION + (float)random(0, 8) / 10.0f;
}

void FighterAI::stalk(float deltaTime, float distance, float angleToPlayer, const Target& target) {
    if (pilot.telegraphTimer > 0.0f) return;

    pilot.timeSinceLastShot += deltaTime;

    if (pilot.repositionTimer > 0.0f) {
        reposition(deltaTime, angleToPlayer);
        return;
    }

    float desiredAngle = angleToPlayer;

    if (distance < 200.0f) {
        float breakAmount = 70.0f + 40.0f * (1.0f - distance / 200.0f);
        desiredAngle = NormalizeAngle(angleToPlayer + pilot.breakDirection * breakAmount);
    } else if (distance < 340.0f) {
        desiredAngle = NormalizeAngle(angleToPlayer + pilot.breakDirection * 50.0f);
    } else {
        Vector2 leadPos = Vector2Add(target.position, Vector2Scale(target.travelVelocity, 0.25f));
        desiredAngle = atan2f(leadPos.y - position.y, leadPos.x - position.x) * RAD2DEG + 90.0f;
        desiredAngle = NormalizeAngle(desiredAngle);
    }

    move(desiredAngle, deltaTime);

    float aimDiff = fabsf(AngleDifference(pilot.direction, angleToPlayer));
    float angleDiff = AngleDifference(pilot.direction, desiredAngle);
    float aimPenalty = fminf(fabsf(angleDiff) / 30.0f, 1.0f);
    if (aimDiff < 24.0f && distance < 400.0f && distance > 120.0f &&
        pilot.timeSinceLastShot >= shotCooldown * 1.5f &&
        random(0, 100) > (int)(20.0f + aimPenalty * 30.0f)) {
        float fireDirection = pilot.direction + (float)random(-12, 12);
        startTelegraph(fireDirection);
    }
}

void FighterAI::firingRun(float deltaTime, float distance, float angleToPlayer, const Target& target,
                          Vector2 livePosition) {
    pilot.timeSinceLastShot += deltaTime;

    if (pilot.repositionTimer > 0.0f) {
        reposition(deltaTime, angleToPlayer);
        return;
    }

    if (pilot.commitTimer > 0.0f) {
        pilot.commitTimer -= deltaTime;
        straight(deltaTime, 1.1f);

        const Vector2 runForward = flight::forward(pilot.runHeading);
        const auto ahead = [&](Vector2 point) {
            return Vector2DotProduct(runForward, Vector2Normalize(Vector2Subtract(point,position))) > .2f;
        };
        const bool playerStillAhead = ahead(target.position);

        // The guns can withhold a shot at a target that passed behind us.
        // Only the delayed estimate can change the course or length of the run.
        if (playerStillAhead && pilot.timeSinceLastShot >= shotCooldown * 1.1f && ahead(livePosition)) {
            fire(pilot.runHeading + (float)random(-8, 8), false);
        } else if (!playerStillAhead && pilot.commitTimer > 1.0f) {
            pilot.commitTimer = 1.0f;
        }

        if (pilot.commitTimer <= 0.0f) {
            endCommit();
        }
        return;
    }

    float desiredAngle = angleToPlayer;
    if (distance > 280.0f) {
        Vector2 leadPos = Vector2Add(target.position, Vector2Scale(target.travelVelocity, 0.35f));
        desiredAngle = atan2f(leadPos.y - position.y, leadPos.x - position.x) * RAD2DEG + 90.0f;
        desiredAngle = NormalizeAngle(desiredAngle);
    }

    move(desiredAngle, deltaTime, 0.95f);

    float aimDiff = fabsf(AngleDifference(pilot.direction, angleToPlayer));
    if (aimDiff < 18.0f && distance < engagementRange && distance > 100.0f) {
        pilot.commitTimer = FIRING_RUN_DURATION + random(0,15) / 10.f;
        pilot.runHeading = pilot.direction;
    }
}

void FighterAI::pursue(float deltaTime, float distance, float angleToPlayer, const Target& target) {
    pilot.timeSinceLastShot += deltaTime;

    if (pilot.repositionTimer > 0.0f) {
        reposition(deltaTime, angleToPlayer);
        return;
    }

    if (pilot.commitTimer > 0.0f) {
        pilot.commitTimer -= deltaTime;

        Vector2 leadPos = Vector2Add(target.position, Vector2Scale(target.travelVelocity, 0.2f));
        float desiredAngle = atan2f(leadPos.y - position.y, leadPos.x - position.x) * RAD2DEG + 90.0f;
        desiredAngle = NormalizeAngle(desiredAngle);
        move(desiredAngle, deltaTime, 1.05f);

        float aimDiff = fabsf(AngleDifference(pilot.direction, angleToPlayer));
        if (pilot.telegraphTimer <= 0.0f &&
            aimDiff < 32.0f && distance < 280.0f && distance > 70.0f &&
            pilot.timeSinceLastShot >= shotCooldown * 1.35f &&
            random(0, 100) > 35) {
            float fireDirection = pilot.direction + (float)random(-10, 10);
            startTelegraph(fireDirection);
        }

        if (pilot.commitTimer <= 0.0f) {
            endCommit();
        }
        return;
    }

    float flankOffset = 35.0f;
    if (distance < 320.0f) {
        flankOffset = fmaxf(0.0f, 35.0f * (distance - 130.0f) / 190.0f);
    }
    float desiredAngle = NormalizeAngle(angleToPlayer + pilot.breakDirection * flankOffset);
    move(desiredAngle, deltaTime, 0.85f);

    if (distance < 300.0f && distance > 130.0f && random(0, 100) > 50) {
        pilot.commitTimer = PURSUE_DURATION + random(0,12) / 10.f;
    }
}

bool FighterAI::peelAway(float dt, const Target& target, float distance, float angleToPlayer, float radius) {
    if (distance <= .01f || distance >= radius + target.radius + 85.f) return false;
    const Vector2 toward = Vector2Scale(Vector2Subtract(target.position,position), 1.f/distance);
    if (Vector2DotProduct(flight::forward(pilot.direction),toward) <= .45f) return false;
    move(NormalizeAngle(angleToPlayer + pilot.breakDirection*100.f), dt, .55f);
    return true;
}

void FighterAI::update(float dt, const Target& sighting, std::optional<Vector2> waypoint, float radius) {
    const Target target = pilot.track(dt,sighting);
    const Vector2 gap = Vector2Subtract(target.position,position);
    const float distance = Vector2Length(gap);
    // Break a tight orbit between passes, using the same delayed sighting as steering.
    if (distance < breakOffRange && !pilot.committed()) pilot.repositionTimer = REPOSITION_DURATION;
    // Keep tracking while navigating, so a range crossing also takes time to register.
    if (waypoint && !pilot.committed() && distance > engagementRange) {
        const Vector2 route = Vector2Subtract(*waypoint,position);
        move(atan2f(route.y,route.x)*RAD2DEG+90.f,dt);
        pilot.timeSinceLastShot += dt;
        return;
    }
    // Resolve the bearing committed at the start of the telegraph. Never
    // recalculate it from the target's new position as the shot leaves.
    if (pilot.telegraphTimer>0 && pilot.playstyle!=EnemyPlaystyle::FIRING_RUN) {
        pilot.telegraphTimer = fmaxf(0, pilot.telegraphTimer-dt);
        if (pilot.telegraphTimer==0)
            fire(pilot.pendingFireDirection, pilot.playstyle==EnemyPlaystyle::STALKER);
    }
    const float bearing = NormalizeAngle(atan2f(gap.y,gap.x)*RAD2DEG+90.f);
    if (peelAway(dt, target, distance, bearing, radius)) return;
    switch (pilot.playstyle) {
        case EnemyPlaystyle::FIRING_RUN: firingRun(dt,distance,bearing,target,sighting.position); break;
        case EnemyPlaystyle::PURSUE: pursue(dt,distance,bearing,target); break;
        default: stalk(dt,distance,bearing,target); break;
    }
}
}
