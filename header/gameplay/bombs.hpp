#pragma once
#include <raylib.h>

class Ship;
struct Enemy;

inline constexpr Color BOMB_GOLD = {255, 219, 59, 255};

void InitBombs();
void AddBombCapacity(int slots);
void UpdateBombs(float deltaTime);
void DrawBombs();
void DrawBombHud(float x, float y, float width, float height);
void SpawnBomberPickup(const Ship& ship, Vector2 position);
void SpawnBossBombRefill();
void DamageEnemyWithBomb(Enemy& enemy, float damage);
void DamageAsteroidWithBomb(int index, float damage);
