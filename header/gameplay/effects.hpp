#pragma once
#ifndef EFFECTS_HPP
#define EFFECTS_HPP

#include <raylib.h>
#include "asteroids.hpp"
#include "fighterAI.hpp"

enum class ImpactMaterial { Metal, Rock };

void LoadEffectTextures();
void UnloadEffectTextures();
void InitEffects();
void UpdateEffects(float deltaTime);
void DrawEffects();

void TriggerScreenShake(float intensity, float duration);
void TriggerPlayerHitShake(float damage);
Vector2 GetShakeOffset();

void SpawnExplosion(Vector2 position, AsteroidSize size, bool playSfx = true,
                    ImpactMaterial material = ImpactMaterial::Rock);
void SpawnShipExplosion(Vector2 position);
void SpawnWreckSparks(Vector2 position, Vector2 rockNormal = {});
void SpawnPlayerDeathExplosion(Vector2 position, float hullRadius);
void SpawnShipKillText(Vector2 position, rift::Kill method, int points = 0);
void SpawnBombDetonation(Vector2 position, float blastRadius, bool hostile);
void SpawnLaserImpact(Vector2 position, Vector2 incoming = {}, ImpactMaterial material = ImpactMaterial::Metal);

#define MAX_FLOATING_TEXTS 12

struct FloatingText {
    bool active;
    Vector2 position;
    float lifetime;
    float maxLifetime;
    Color color;
    char text[32];
    char multiplier[8];
    int multiplierOffset;
    int stackWidth, drawWidth;
};

void SpawnHealingText(Vector2 position, float gainedHP);
void SpawnFloatingText(Vector2 position, const char* text, Color color, int multiplier = 0);
void UpdateFloatingTexts(float deltaTime);
void DrawFloatingTexts();

void TriggerEmpPulse(Vector2 origin);

#endif
