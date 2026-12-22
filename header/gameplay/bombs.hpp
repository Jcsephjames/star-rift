#pragma once
#include "bombModel.hpp"
#include "playfield.hpp"

class Ship;
struct Enemy;
enum class ShipStyle;

inline constexpr Color BOMB_GOLD = {255, 219, 59, 255};
inline constexpr Color HOSTILE_BOMB_RED = {255, 61, 86, 255};

namespace bomb {
inline constexpr float pickupRadius = 28.0f * COMBAT_SIZE_SCALE;
// Refills last 1.25 times the midpoint of the repair and scrap lifetimes.
inline constexpr float pickupLifetime = 32.5f;

// Each player explosion has its own tally, even within one chain reaction.
struct BlastKills {
    int count = 0;
    void record();
};
}

void InitBombs();
void ClearDeployedBombs();
void RemoveBombBay();
int GetBombAmmo();
int GetBombCapacity();
void AddBombCapacity(int slots);
void UpdateBombs(float deltaTime);
void DetonateTrojanBeacon();
void UpdateEscortBombs(bomb::Field& charges, float deltaTime);
void DrawBombs(flight::View view);
void DrawBombPickup(Vector2 position, float remaining, ShipStyle style);
enum class BombWarning { Fuse, Squadron, Hostile };
void DrawActiveBombs(const bomb::Field& loadout, ShipStyle style, BombWarning warning, flight::View view = flight::arena);
void SpawnBomberPickup(const Ship& ship, Vector2 position);
void SpawnBossBombRefill();
const Vector2* NearestBombRefill(Vector2 position);
const Vector2* NearestBombDrop(Vector2 position);
void CollectDroneBomb(const Vector2* position);
void DamageEnemyWithBomb(Enemy& enemy, float damage, bool hostile);
void DamageAsteroidWithBomb(int index, float damage);
