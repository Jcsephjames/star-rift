#include "engineExhaust.hpp"
#include "flightQuad.hpp"
#include "particlePool.hpp"
#include "playfield.hpp"
#include <raymath.h>
#include <cmath>

struct ExhaustParticle {
    Vector2 position;
    Vector2 velocity;
    float lifetime;
    float maxLifetime;
    float size;
    Vector2 axis;
    Color color;
};

static ParticlePool<ExhaustParticle,2048> particles;

static Color PickExhaustColor(bool neon, bool ion, bool ember) {
    if (ember) {
        constexpr Color palette[] = {{255, 190, 72, 245}, {255, 101, 36, 230},
                                     {202, 58, 32, 220}, {102, 73, 66, 145}};
        return palette[GetRandomValue(0, 3)];
    }
    if (ion) {
        Color palette[] = {
            { 120, 220, 255, 230 },
            { 80, 180, 255, 220 },
            { 200, 240, 255, 210 },
            { 60, 140, 255, 200 }
        };
        return palette[GetRandomValue(0, 3)];
    }

    if (neon) {
        Color palette[] = {
            { 80, 255, 230, 230 },
            { 160, 60, 255, 210 },
            { 60, 200, 255, 200 },
            { 255, 80, 220, 190 }
        };
        return palette[GetRandomValue(0, 3)];
    }

    Color palette[] = {
        { 255, 250, 210, 230 },
        { 255, 220, 90, 220 },
        { 255, 150, 40, 200 },
        { 255, 90, 30, 180 }
    };
    return palette[GetRandomValue(0, 3)];
}

static void SpawnExhaustParticle(Vector2 origin, Vector2 direction, float scale,
                                 float intensity, float speed, bool neon, bool ion, bool ember) {
    ExhaustParticle* particle = particles.acquire(true);
    if (!particle) return;

    float spread = (float)GetRandomValue(-28, 28) * DEG2RAD;
    Vector2 dir = {
        direction.x * cosf(spread) - direction.y * sinf(spread),
        direction.x * sinf(spread) + direction.y * cosf(spread)
    };

    float lateral = (float)GetRandomValue(-12, 12);
    Vector2 perp = { -dir.y, dir.x };
    Vector2 velocity = Vector2Add(
        Vector2Scale(dir, speed),
        Vector2Scale(perp, lateral)
    );

    particle->position = origin;
    particle->velocity = velocity;
    particle->maxLifetime = 0.22f + (float)GetRandomValue(0, 35) / 100.0f;
    particle->lifetime = particle->maxLifetime;
    particle->size = (0.6f + (float)GetRandomValue(0, 8) / 10.0f) * scale * (0.55f + intensity * 0.35f);
    // Drag changes the speed but never rotates the particle.
    const float rotation = atan2f(velocity.y, velocity.x) * RAD2DEG + GetRandomValue(-25, 25);
    particle->axis = {cosf(rotation*DEG2RAD),sinf(rotation*DEG2RAD)};
    particle->color = PickExhaustColor(neon, ion, ember);
}

static void EmitFromPoint(Vector2 origin, Vector2 exhaustDir, Vector2 lateral,
                          const EngineExhaustParams& params, int count, float speedScale) {
    for (int i = 0; i < count; i++) {
        Vector2 jitter = Vector2Scale(lateral, (float)GetRandomValue(-2, 2) * params.scale);
        Vector2 spawnPos = Vector2Add(origin, jitter);
        float speed = (18.0f + (float)GetRandomValue(0, 28)) * params.intensity * speedScale;
        // The old particle pool shares a random stream with combat. Retain
        // its draws and slot lifetimes, but only render the model's wake.
        SpawnExhaustParticle(spawnPos, exhaustDir, params.modelTrail ? 0.f : params.scale, params.intensity, speed,
                             params.neonColors, params.ionColors, params.emberColors);
    }
}

void InitEngineExhaust() {
    particles.clear();
}

void EmitEngineExhaust(const EngineExhaustParams& params) {
    if (params.intensity < 0.04f) return;

    Vector2 forward = params.forward;
    Vector2 rear = Vector2Scale(forward, -1.0f);
    Vector2 right = { forward.y, -forward.x };

    int mainCount = (int)(1 + params.intensity * 1.6f * params.boostFactor);
    if (params.boostFactor > 1.15f) {
        mainCount += 1;
    }

    Vector2 mainOrigin = Vector2Add(params.position, Vector2Scale(rear, 6.0f * params.scale));
    EmitFromPoint(mainOrigin, rear, right, params, mainCount * params.particleMultiplier, params.boostFactor);

    float turnNorm = fmaxf(-1.0f, fminf(1.0f, params.turnRate / 220.0f));
    if (fabsf(turnNorm) > 0.07f) {
        float sideIntensity = fabsf(turnNorm) * params.intensity;
        int sideCount = (int)(sideIntensity * 1.5f);
        if (sideCount < 1) sideCount = 1;

        if (turnNorm > 0.0f) {
            Vector2 leftSide = Vector2Subtract(params.position, Vector2Scale(right, 5.0f * params.scale));
            leftSide = Vector2Add(leftSide, Vector2Scale(rear, 2.5f * params.scale));
            EmitFromPoint(leftSide, Vector2Scale(right, -1.0f), rear, params, sideCount, 0.75f);
        } else {
            Vector2 rightSide = Vector2Add(params.position, Vector2Scale(right, 5.0f * params.scale));
            rightSide = Vector2Add(rightSide, Vector2Scale(rear, 2.5f * params.scale));
            EmitFromPoint(rightSide, right, rear, params, sideCount, 0.75f);
        }
    }
}

void UpdateEngineExhaust(float deltaTime) {
    particles.forEach([&](ExhaustParticle& particle) {
        particle.lifetime -= deltaTime;
        if (particle.lifetime <= 0.0f) {
            particles.retire(particle);
            return;
        }
        if (!particle.size) return;
        particle.position.x += particle.velocity.x * deltaTime;
        particle.position.y += particle.velocity.y * deltaTime;
        particle.velocity = Vector2Scale(particle.velocity, 0.90f);
    });
}

void DrawAllEngineExhaust(flight::View view) {
    if (particles.empty()) return;
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    rlNormal3f(0,0,1);
    particles.forEach([&](const ExhaustParticle& particle) {
        if (!particle.size) return;
        const auto p = particle.position;
        if (!view.visible(p,3*particle.size+flight::maxHitShake)) return;
        const float alpha = particle.lifetime / particle.maxLifetime;
        const float size = particle.size * (0.5f + alpha * 0.5f);
        const Vector2 centre = {p.x-size,p.y-size};
        const Vector2 right = Vector2Scale(particle.axis,size);
        flight::quad(centre,right,{-right.y,right.x},Fade(particle.color,alpha*0.6f));
    });
    rlEnd();
    rlSetTexture(0);
}
