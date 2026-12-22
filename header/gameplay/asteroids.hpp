#pragma once
#ifndef ASTEROIDS_HPP
#define ASTEROIDS_HPP

#include <raylib.h>
#include <cstdint>
#include "contact.hpp"
#include "combatScore.hpp"
#include "playfield.hpp"
#include "waveEvents.hpp"

class Laser;

enum AsteroidSize { SMALL = 1, MEDIUM = 2, LARGE = 4 };
enum class AsteroidKind : std::uint8_t { Rock, Meteor, Wreck, Core };

#define ASTEROID_ROTATION_MAX 200
#define ASTEROID_ROTATION_MIN 5
#define MAX_ASTEROIDS 64
#define RIFT_ASTEROID_MAX 10
#define RIFT_ASTEROID_FIELD_MAX 24

inline constexpr int ASTEROIDS_SPRINT_CLEARS = 100;

struct Asteroid {
    bool active;
    float age;
    float health;
    float hitFlashTimer;
    float collisionDamageCooldown;

    Vector2 position;
    Vector2 velocity;
    AsteroidSize size;
    float radius;

    float rotation;
    float rotationSpeed;
    bool touchingPlayer = false;
    std::uint32_t touchingWings = 0, touchingEnemies = 0;
    float nextBladeHit = 0;
    float flameCooldown = 0, stickyBurn = 0;
    arcade::ClosePass closePass;
    AsteroidKind kind = AsteroidKind::Rock;
    std::uint8_t wreckPiece = 0;
    Vector2 driftDirection{}; // The field this body entered with, even after a wave change.
    bool leaving = false;

    // Event hazards make a single pass. A trailing wake can still be visible
    // after the solid body has left the arena.
    bool wraps() const { return kind == AsteroidKind::Rock && !leaving; }
    bool inPlay() const { return active && (wraps() || flight::arena.visible(position,radius)); }
};

extern Asteroid asteroids[MAX_ASTEROIDS];

int CountActiveAsteroids();
int GetAsteroidsCleared();

int GetAsteroids100TimeMs();
int GetAsteroidPressureTier();

void InitAsteroids();
void BeginAsteroidEvent(WaveEvent event, WaveEvent previous);
void DetonateGraveyardCore(Asteroid& core, bool pilot);
void LoadAsteroidTextures();
void UnloadAsteroidTextures();
void SpawnAsteroidFromEdge();

void AsteroidUpdate(Asteroid* asteroid, float deltaTime);
void AsteroidDraw(Asteroid asteroid);
void AddAsteroid(Vector2 position, Vector2 velocity, AsteroidSize size);
int AddAsteroidAt(Vector2 position, Vector2 velocity, AsteroidSize size, float rotationSpeed);

void AsteroidSpawnTimer(float deltaTime);
bool AsteroidOverlapsCircle(const Asteroid& asteroid, Vector2 center, float radius);

// Share the earliest hit time with the ship checks before consuming a bolt.
int NearestRock(const Laser& laser, float& first);
void DamageAsteroidFromShip(int index, float damage, const char* cause = "ram");
void HitRock(int index, const Laser& laser, float t, float damageScale = 1.f);
void CheckAsteroidAsteroidCollisions();
void CheckAsteroidPlayerCollisions(float deltaTime);
std::optional<HullContact> FindPlayerAsteroidOverlap();
void CheckAsteroidEnemyCollisions(float deltaTime);
void AsteroidUpdateLoop();
void AsteroidDrawAll();

#endif // ASTEROIDS_HPP
