#ifndef SHIP_HPP
#define SHIP_HPP

#include <string>
#include <raylib.h>
#include "shipHull.hpp"

enum class ShipAllegiance {
    REBELLION,
    EMPIRE,
    OUTCASTS,
    NEUTRAL
};

class Ship {
public:
    std::string name;
    ShipAllegiance allegiance = ShipAllegiance::NEUTRAL;
    Texture2D texture;
    int type = -1; // Stable sprite ID shared with the campaign roster.
    float speed;
    float boost;
    int damage;
    float shotSpeed;
    float laserRange = 0.0f; // World units from the muzzle.
    float shotCooldown;
    float maxBoost;

    float boostTimer; // Amount of boost available
    float unlimitedBoost = 999999.9f;

    bool boostStaller = false;
    float boostResetTimer = 0.0f;

    Vector2 laserSize;

    float playerCollisionReductionArc = 0.0f;
    float enemyCollisionReductionArc = 0.0f;
    bool playerCollisionReductionFromFront = true;
    bool enemyCollisionReductionFromFront = true;
    // Physical collisions only — laser damage is never reduced by these values.
    float playerCollisionDamageReduction = 0.0f;
    float enemyCollisionDamageReduction = 0.0f;
    bool flipOnControl = false;
    bool hasLasers = true;
    float meleeDamageMultiplier = 1.0f;

    Ship() = default;

    Ship(const std::string& name, ShipAllegiance allegiance, Texture2D texture, int type, float speed, float boost,
         int damage, float shotSpeed, float shotCooldown, float laserRange,
         Vector2 laserSize, float maxBoost,
         float playerCollisionReductionArc = 0.0f, float enemyCollisionReductionArc = 0.0f,
         bool playerCollisionReductionFromFront = true, bool enemyCollisionReductionFromFront = true,
         float playerCollisionDamageReduction = 0.0f, float enemyCollisionDamageReduction = 0.0f,
         bool flipOnControl = false, bool hasLasers = true, float meleeDamageMultiplier = 1.0f);

    static ShipAllegiance GetAllegianceForType(int shipType);

    float GetPlayerCollisionDamageMultiplier(float facingDirection, Vector2 targetPos, Vector2 hitterPos) const;
    float GetEnemyCollisionDamageMultiplier(float facingDirection, Vector2 targetPos, Vector2 hitterPos) const;
    float ComputeMeleeDamage(float approachSpeed, float tierMultiplier = 1.0f) const;
    void TryAutoFire(float& timeSinceLastShot, float effectiveCooldown, const flight::hull::Pose& body,
                     float shotSpeed, int damage, float effectiveRange, int extraDamage = 0) const;
};

extern Ship XWingShip;
extern Ship TieFighterShip;
extern Ship StarWarsFighterOneShip;
extern Ship FalconShip;
extern Ship YWingShip;
extern Ship DeathFighterShip;
extern Ship ShlasherShip;
extern Ship TieBomberShip;
extern Ship ShipTwoShip;
extern Ship DeathStarShip;
extern Ship LastLightShip;

void DrawFlightShip(Texture2D art, const flight::hull::Pose& body, float direction,
                    float hitFlash = 0, Color tint = WHITE, float zoom = 1.f);
void DrawCrossThrust(const flight::hull::Pose& body, const flight::Roll& slide);
namespace campaign { struct ShipSystems; }

// Compute the fitted silhouette once per frame, including any copies at arena edges.
struct EquippedHull {
    const campaign::ShipSystems& gear;
    float time, shieldRadius, extent;
    EquippedHull(const flight::hull::Pose& body, const campaign::ShipSystems& systems, float time);
    void draw(Texture2D art, const flight::hull::Pose& body, float direction,
              float hitFlash = 0, Color tint = WHITE, float zoom = 1.f) const;
};

void InitShips();
const Ship* GetShipForType(int type);

#endif // SHIP_HPP
