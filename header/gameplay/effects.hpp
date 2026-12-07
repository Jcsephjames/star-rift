#pragma once
#ifndef EFFECTS_HPP
#define EFFECTS_HPP

#include <raylib.h>
#include "asteroids.hpp"

enum class ImpactMaterial { Metal, Rock };

void InitEffects();
void UpdateEffects(float deltaTime);
void DrawEffects();

void TriggerScreenShake(float intensity, float duration);
void TriggerPlayerHitShake(float damage);
Camera2D GetShakeCamera();

void SpawnExplosion(Vector2 position, AsteroidSize size, bool playSfx = true,
                    ImpactMaterial material = ImpactMaterial::Rock);
void SpawnShipExplosion(Vector2 position);
void SpawnBombDetonation(Vector2 position, float blastRadius);
void SpawnLaserImpact(Vector2 position, Vector2 incoming = {}, ImpactMaterial material = ImpactMaterial::Metal);

#define MAX_FLOATING_TEXTS 12

struct FloatingText {
    bool active;
    Vector2 position;
    float lifetime;
    float maxLifetime;
    Color color;
    char text[32];
};

void SpawnHealingText(Vector2 position, float gainedHP);
void SpawnFloatingText(Vector2 position, const char* text, Color color);
void UpdateFloatingTexts(float deltaTime);
void DrawFloatingTexts();

void TriggerEmpPulse(Vector2 origin);

#endif
