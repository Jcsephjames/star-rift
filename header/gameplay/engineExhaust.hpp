#pragma once
#ifndef ENGINE_EXHAUST_HPP
#define ENGINE_EXHAUST_HPP

#include <raylib.h>
#include "fighterAI.hpp"
#include "playfield.hpp"

struct EngineExhaustParams {
    Vector2 position;
    Vector2 forward;
    float scale;
    float intensity;
    float boostFactor;
    float turnRate;
    bool neonColors;
    bool ionColors;
    int particleMultiplier = 1;
    bool emberColors = false;
    bool modelTrail = false;
};

inline EngineExhaustParams PilotExhaust(Vector2 position, Vector2 forward, float scale, float turnRate,
                                        bool braking, bool boosting, bool neon=false, bool ion=false) {
    return {position,forward,scale,braking ? .35f : .85f,boosting ? 1.75f : 1.f,turnRate,
            neon,ion,boosting ? 3 : 1};
}

inline EngineExhaustParams FighterExhaust(Vector2 position, float scale, const rift::Pilot& pilot) {
    return {position,flight::forward(pilot.direction),scale,pilot.thrustIntensity,pilot.thrustBoost,
            pilot.rotationRate,false,false};
}

void InitEngineExhaust();
void UpdateEngineExhaust(float deltaTime);
void EmitEngineExhaust(const EngineExhaustParams& params);
void DrawAllEngineExhaust(flight::View view);
void ResetFlameTrail();
void UpdateFlameTrail(float dt);
void DrawBurningHulls(flight::View view);
void DrawFlameTrail(flight::View view);

#endif
