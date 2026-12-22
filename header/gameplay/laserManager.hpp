#pragma once
#include "laser.hpp"

extern std::vector<Laser> activeLasers;

void InitLasers();
void FireVolley(const flight::hull::Pose& ship, Vector2 aim, float speed, Vector2 size,
                int damage, float range, bool enemy = false, const char* source = "", int extraDamage = 0,
                unsigned sourceSpawnId = 0);
void RemoveLaser(std::size_t i);
void UpdateLasers(float deltaTime);
void CheckLaserCollisions();
void UpdatePlasmaLaser(const flight::hull::Pose& body, float fireTime, int volleyDamage);
void FireSniperLaser(const flight::hull::Pose& body);
void FireRailCannon(const flight::hull::Pose& body);
void FireReflections(const flight::hull::Pose& body);
void DrawLasers(flight::View view);
void DestroyEnemyLasers();
