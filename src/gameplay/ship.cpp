#include "campaignFaction.hpp"
#include "campaignDraw.hpp"
#include "repairDrones.hpp"
#include "ship.hpp"
#include "contact.hpp"
#include "textures.hpp"
#include "globals.hpp"
#include "laserManager.hpp"
#include "playtestLog.hpp"
#include <cmath>
#include <raymath.h>

// Constructor definition
Ship::Ship(const std::string& name, ShipAllegiance allegiance, Texture2D texture, int type, float speed, float boost,
           int damage, float shotSpeed, float shotCooldown, float laserRange,
           Vector2 laserSize, float maxBoost,
           float playerCollisionReductionArc, float enemyCollisionReductionArc,
           bool playerCollisionReductionFromFront, bool enemyCollisionReductionFromFront,
           float playerCollisionDamageReduction, float enemyCollisionDamageReduction,
           bool flipOnControl, bool hasLasers, float meleeDamageMultiplier)
    : name(name), allegiance(allegiance), texture(texture), type(type), speed(speed), boost(boost),
      damage(damage), shotSpeed(shotSpeed), laserRange(laserRange), shotCooldown(shotCooldown),
      maxBoost(maxBoost), boostTimer(maxBoost), laserSize(laserSize),
      playerCollisionReductionArc(playerCollisionReductionArc),
      enemyCollisionReductionArc(enemyCollisionReductionArc),
      playerCollisionReductionFromFront(playerCollisionReductionFromFront),
      enemyCollisionReductionFromFront(enemyCollisionReductionFromFront),
      playerCollisionDamageReduction(playerCollisionDamageReduction),
      enemyCollisionDamageReduction(enemyCollisionDamageReduction),
      flipOnControl(flipOnControl),
      hasLasers(hasLasers),
      meleeDamageMultiplier(meleeDamageMultiplier) {}

static bool IsInProtectedArc(float arc, bool fromFront, float facingDirection, Vector2 targetPos, Vector2 hitterPos) {
    if (arc <= 0.0f) return false;
    if (arc >= 360.0f) return true;

    float rad = (facingDirection - 90.0f) * (PI / 180.0f);
    Vector2 forward = { cosf(rad), sinf(rad) };
    Vector2 hitDir = Vector2Normalize(Vector2Subtract(hitterPos, targetPos));
    float dot = Vector2DotProduct(forward, hitDir);

    if (fromFront) {
        float halfArc = arc * 0.5f;
        return dot >= cosf(halfArc * DEG2RAD);
    }

    float vulnerableHalfArc = (360.0f - arc) * 0.5f;
    return dot <= cosf(vulnerableHalfArc * DEG2RAD);
}

static float GetCollisionDamageMultiplier(float reductionArc, bool fromFront, float damageReduction,
                                          float facingDirection, Vector2 targetPos, Vector2 hitterPos) {
    if (damageReduction <= 0.0f) return 1.0f;
    if (!IsInProtectedArc(reductionArc, fromFront, facingDirection, targetPos, hitterPos)) return 1.0f;
    if (damageReduction >= 1.0f) return 0.0f;
    return 1.0f - damageReduction;
}

float Ship::GetPlayerCollisionDamageMultiplier(float facingDirection, Vector2 targetPos, Vector2 hitterPos) const {
    return GetCollisionDamageMultiplier(
        playerCollisionReductionArc, playerCollisionReductionFromFront, playerCollisionDamageReduction,
        facingDirection, targetPos, hitterPos);
}

float Ship::GetEnemyCollisionDamageMultiplier(float facingDirection, Vector2 targetPos, Vector2 hitterPos) const {
    return GetCollisionDamageMultiplier(
        enemyCollisionReductionArc, enemyCollisionReductionFromFront, enemyCollisionDamageReduction,
        facingDirection, targetPos, hitterPos);
}

Vector2 ContactOffset(Vector2 from, Vector2 to, bool wrap) {
    Vector2 d = Vector2Subtract(to, from);
    if (wrap) {
        // Objects are already inside the arena or crossing one seam.
        if (d.x>gameWidth*.5f) d.x-=gameWidth;
        else if (d.x<-gameWidth*.5f) d.x+=gameWidth;
        if (yWrapping && d.y>gameHeight*.5f) d.y-=gameHeight;
        else if (yWrapping && d.y<-gameHeight*.5f) d.y+=gameHeight;
    }
    return d;
}

float Ship::ComputeMeleeDamage(float approachSpeed, float tierMultiplier) const {
    return HullDamage(approachSpeed,damage,tierMultiplier) * meleeDamageMultiplier;
}

void Ship::TryAutoFire(float& timeSinceLastShot, float effectiveCooldown, const flight::hull::Pose& body,
                       float shotSpeed, int damage, float effectiveRange, int extraDamage) const {
    // Rivet Sickle can fire a fitted expansion bolt without gaining stock guns.
    if (!hasLasers && !extraDamage) return;
    if (timeSinceLastShot < effectiveCooldown) return;

    timeSinceLastShot = 0.0f;
    const auto first = activeLasers.size();
    FireVolley(body, body.forward, shotSpeed, laserSize, hasLasers ? damage : 0, effectiveRange, false, "", extraDamage);
    for (auto i = first; i < activeLasers.size(); ++i) activeLasers[i].fromPrimary = true;
    RecordPrimaryBolts(unsigned(activeLasers.size() - first));
    if (type == campaign::sootMoth.id && hasLasers && damage > 0 && body.guns() == 2) {
        // Tag the two stock barrels only. Expansion bolts, reflections and
        // equipment fire can never complete a pair.
        static unsigned nextVolley = 0;
        activeLasers[first].flashpointVolley = activeLasers[first + 1].flashpointVolley = ++nextVolley;
    }
}

ShipAllegiance Ship::GetAllegianceForType(int shipType) {
    switch (shipType) {
        case 0: case 1: case 4: case 5: case 8: case campaign::lifelineId: return ShipAllegiance::REBELLION;
        case 2: case 3: case 6: case 7: return ShipAllegiance::EMPIRE;
        case campaign::shrike.id: case campaign::magpie.id:
        case campaign::jackdaw.id: case campaign::rook.id: return ShipAllegiance::OUTCASTS;
        default: return ShipAllegiance::NEUTRAL;
    }
}

// Globals
Ship XWingShip;
Ship YWingShip;
Ship TieFighterShip;
Ship DeathFighterShip;
Ship StarWarsFighterOneShip;
Ship ShlasherShip;
Ship FalconShip;
Ship TieBomberShip;
Ship ShipTwoShip;
Ship DeathStarShip;
Ship LastLightShip;
static Ship shrikeShip, magpieShip, jackdawShip, rookShip, lifelineShip;

const Ship* GetShipForType(int type) {
    static const Ship* const ships[] = {
        &XWingShip, &YWingShip, &TieFighterShip, &TieBomberShip, &StarWarsFighterOneShip,
        &ShipTwoShip, &DeathFighterShip, &ShlasherShip, &FalconShip,
        &shrikeShip, &magpieShip, &jackdawShip, &rookShip, &lifelineShip
    };
    constexpr int count = sizeof(ships) / sizeof(ships[0]);
    static_assert(count == MAX_SHIPS);
    return type >= 0 && type < count ? ships[type] : nullptr;
}

void DrawFlightShip(Texture2D art, const flight::hull::Pose& body, float direction,
                    float hitFlash, Color tint, float zoom) {
    const auto& sprite = body.model.sprite;
    const Rectangle source{0,0,body.across<0 ? -float(art.width) : float(art.width),float(art.height)};
    const Rectangle dest{body.centre.x,body.centre.y,sprite.width*std::abs(body.across)*zoom,
                         sprite.height*body.along*zoom};
    if (hitFlash>0) tint = Fade(tint,.4f + .6f*hitFlash/.15f);
    DrawTexturePro(art,source,dest,{dest.width*.5f,dest.height*.5f},direction,tint);
}

void DrawCrossThrust(const flight::hull::Pose& body, const flight::Roll& slide) {
    if (!slide.sliding()) return;
    const float side = Vector2DotProduct(body.right, slide.velocity) > 0 ? -1.f : 1.f;
    const auto nozzle = body.world(side < 0 ? 1.f : 43.f, 21.5f);
    const auto exhaust = Vector2Scale(body.right, side * body.scale);
    const float length = 5.f + 10.f * slide.remaining / flight::Roll::duration;
    DrawLineEx(nozzle, Vector2Add(nozzle, Vector2Scale(exhaust, length)),
               3.4f * body.scale, {231,119,49,210});
    DrawLineEx(nozzle, Vector2Add(nozzle, Vector2Scale(exhaust, length * .6f)),
               1.4f * body.scale, {255,229,161,255});
}

namespace {
void extraLaser(const flight::hull::Pose& body,float angle,float shrink) {
    // Use the simulation's muzzle and the sprite's roll and rift transforms.
    const Vector2 tip=Vector2Lerp(body.centre,campaign::laserMuzzle(body),shrink);
    const float width=std::abs(body.across)*shrink, length=body.along*shrink;
    auto strip=[&](float start,float w,float h,Color colour) {
        DrawRectanglePro({tip.x,tip.y,w*width,h*length},{.5f*w*width,-start*length},angle,colour);
    };
    strip(0,2.4f,6,campaign::dark);
    strip(3.5f,3.8f,2.8f,campaign::dark);
    strip(1,1.1f,4,campaign::paper);
    strip(3.8f,2.9f,1.4f,campaign::amber);
    strip(0,1.7f,1.5f,{255,101,83,255});
}

// A circular field must clear the outermost painted wingtip, even on the
// square Soot Moth. Use the unbanked silhouette so rolling keeps it steady.
float fieldRadius(const flight::hull::Pose& body) {
    const auto& art=body.model.sprite;
    float squared=0;
    for (int i=0;i<art.count;++i) {
        const auto& b=art.blocks[i];
        const float x=std::max(art.width*.5f-b.x,b.x+b.w-art.width*.5f);
        const float y=std::max(art.height*.5f-b.y,b.y+b.h-art.height*.5f);
        squared=std::max(squared,x*x+y*y);
    }
    return std::sqrt(squared)*body.scale+4;
}
}

EquippedHull::EquippedHull(const flight::hull::Pose& body, const campaign::ShipSystems& systems, float t)
    : gear(systems), time(t), shieldRadius(gear.maxShield ? fieldRadius(body) : 0),
      extent(std::max(shieldRadius,campaign::drones::extent(body,gear))) {}

void EquippedHull::draw(Texture2D art, const flight::hull::Pose& body, float angle,
                        float hitFlash, Color tint, float shrink) const {
    const float shield=shieldRadius*shrink;
    const auto p=body.centre;
    if (gear.shield>0) {
        const float charge=float(gear.shield)/gear.maxShield;
        DrawCircleV(p,shield,Fade(campaign::ice,.07f*charge));
        for (int i=0;i<6;++i) {
            const float start=angle+i*60+5;
            DrawRing(p,shield*.95f,shield,start,start+50,10,Fade(campaign::ice,.25f+.45f*charge));
        }
    }
    DrawFlightShip(art,body,angle,hitFlash,tint,shrink);
    if (gear.extraDamage) extraLaser(body,angle,shrink);
    campaign::drones::draw(body,gear,time,shrink);
}

void InitShips() {
    static_assert(MAX_SHIPS == flight::art::furnaceId);
    auto fighter = [](const char* name, Texture2D sprite, const campaign::CampaignCraft& craft) {
        const auto& rig = craft.stats;
        return Ship(name, Ship::GetAllegianceForType(craft.id), sprite, craft.id, rig.speed, rig.boost,
                    rig.power, rig.shotSpeed, rig.cooldown, rig.range, rig.size, rig.capacity);
    };
    shrikeShip = fighter("Shrike", outcastShrike, campaign::shrike);
    magpieShip = fighter("Magpie", outcastMagpie, campaign::magpie);
    jackdawShip = fighter("Jackdaw", outcastJackdaw, campaign::jackdaw);
    rookShip = fighter("Rook", outcastRook, campaign::rook);
    XWingShip = fighter("Cinder Kestrel", xWing, campaign::kestrel);
    YWingShip = fighter("Boiler Lance", yWing, campaign::boilerLance);
    TieFighterShip = fighter("Soot Moth", tieFighter, campaign::sootMoth);
    DeathFighterShip = fighter("Black Draft", deathFighter, campaign::blackDraft);
    TieBomberShip = fighter("Cinder Hauler", tieBomber, campaign::cinderHauler);
    ShipTwoShip = fighter("Dispatch", shiptwo, campaign::quickDraft);
    ShipTwoShip.flipOnControl = true;
    lifelineShip = Ship("Lifeline", ShipAllegiance::REBELLION, lifelineTexture, campaign::lifelineId,
                        190.f, 1.15f, 9, 620.f, .33f, 560.f, {3,10}, 360.f);

    StarWarsFighterOneShip = Ship("Star Fighter", ShipAllegiance::REBELLION, starWarsFighterOne, 4,
        180.0f, 1.2f, 16, 600.0f, 0.5f, 730.0f, {4, 8}, 225.0f);
    ShlasherShip = Ship("Rivet Sickle", ShipAllegiance::EMPIRE, shlasher, 7,
        210.0f, 1.5f, 10, 700.0f, 0.3f, 360.0f, {4, 12}, 400.0f, 180.0f, 180.0f, true, true, 0.8f, 0.8f,
        false, false, 1.35f);
    FalconShip = Ship("Iron Caravan", ShipAllegiance::REBELLION, falcon, 8,
        160.0f, 2.2f, 20, 850.0f, 0.4f, 890.0f, {5, 20}, 99999.9f);

    constexpr float flagshipRamReduction = 0.85f;
    DeathStarShip = Ship("Furnace", ShipAllegiance::EMPIRE, deathStar, flight::art::furnaceId,
        25.0f, 1.0f, 24, 500.0f, 2.8f, 3040.0f, {8, 28}, 99999.9f,
        360.0f, 360.0f, true, true, flagshipRamReduction, flagshipRamReduction);
    LastLightShip = Ship("Last Light", ShipAllegiance::REBELLION, lastLightTexture, flight::art::lastLightId,
        28.0f, 1.0f, 20, 560.0f, 1.65f, 3040.0f, {6, 22}, 99999.9f,
        360.0f, 360.0f, true, true, flagshipRamReduction, flagshipRamReduction);
}
