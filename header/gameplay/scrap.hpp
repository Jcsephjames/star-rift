#pragma once
#ifndef SCRAP_HPP
#define SCRAP_HPP

#include <raylib.h>
#include <string>
#include "asteroids.hpp"
#include "playfield.hpp"
#include "riftCombat.hpp"

#define MAX_SCRAP_PICKUPS 64
#define EMBERS_PER_SCRAP 6

struct ScrapEmber {
    bool active;
    Vector2 position;
    Vector2 velocity;
    float lifetime;
    float maxLifetime;
};

struct ScrapPickup {
    bool active;
    Vector2 position;
    Vector2 velocity;
    int amount;
    const char* sourceKind;
    std::string sourceName;
    float lifetime;
    float rotation;
    float spinSpeed;
    float emberTimer;
    ScrapEmber embers[EMBERS_PER_SCRAP];
};

void InitScrapPickups();
const ScrapPickup* NearestScrapPickup(Vector2 position, float range, const ScrapPickup* exclude=nullptr);
int TakeLooseScrap(const ScrapPickup* pickup);
int CollectDroneScrap(const ScrapPickup* pickup);
void SpawnScrapPickup(Vector2 position, int amount, Vector2 driftVelocity, const char* sourceKind, const char* sourceName);
void UpdateScrapPickups(float deltaTime);
void DrawFalseWreck(flight::View view);
void DrawScrapPickups();
void DrawScrapIcon(Vector2 center, float size, float rotation, float alpha, int amount);

inline constexpr int GetEnemyScrapDrop(EnemyTier tier) { return rift::scrapDrop(tier); }
int GetAsteroidScrapDrop(AsteroidSize size);
void AddScrap(int amount);

#endif
