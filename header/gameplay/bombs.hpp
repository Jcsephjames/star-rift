#pragma once
#include <raylib.h>

class Ship;
struct Enemy;

void InitBombs();
void UpdateBombs(float deltaTime);
void DrawBombs();
void DrawBombHud();
void SpawnBomberPickup(const Ship& ship, Vector2 position);
void SpawnBossBombRefill();
void DamageEnemyWithBomb(Enemy& enemy, float damage);
void DamageAsteroidWithBomb(int index, float damage);
