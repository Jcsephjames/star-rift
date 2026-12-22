#include "arcadeText.hpp"
#include "effects.hpp"
#include "particleArt.hpp"
#include "particlePool.hpp"
#include "engineExhaust.hpp"
#include "bombs.hpp"
#include "combatScore.hpp"
#include "globals.hpp"
#include "audio.hpp"
#include "textures.hpp"
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

enum class ParticleKind : std::uint8_t { Round, Spark, Fragment, Smoke };

struct SparkTrail { Color near, far; };
struct FlashColors { Color core, rim, rays; };
struct BurstPalette {
    Color fragments[3];
    Color sparks[3] = {{255,245,199,255}, {255,198,81,255}, {255,110,39,255}};
    Color smoke[3] = {{110,96,99,255}, {91,83,97,255}, {123,104,92,255}};
    Color rounds[4] = {WHITE, YELLOW, ORANGE, {255,120,40,255}};
    SparkTrail trail = {{255,146,56,255}, {239,84,37,255}};
    FlashColors flash = {{255,248,213,255}, {255,190,89,255}, {255,147,58,255}};
};

static constexpr BurstPalette metal = {{{205,123,71,255}, {148,79,56,255}, {114,103,102,255}}};
static constexpr BurstPalette rock = {{{155,162,185,255}, {107,117,144,255}, {76,85,113,255}}};
static constexpr BurstPalette goldBlast = {
    {{255,224,58,255}, {247,181,32,255}, {200,135,30,255}},
    {{255,255,185,255}, {255,241,88,255}, BOMB_GOLD},
    {{122,101,54,255}, {93,78,50,255}, {152,122,55,255}},
    {{255,251,157,255}, YELLOW, BOMB_GOLD, {255,193,25,255}},
    {BOMB_GOLD, {250,173,21,255}},
    {{255,255,192,255}, {255,244,90,255}, BOMB_GOLD}
};
static constexpr BurstPalette redBlast = {
    {{255,58,58,255}, {229,28,45,255}, {178,21,43,255}},
    {{255,158,140,255}, HOSTILE_BOMB_RED, {255,32,39,255}},
    {{124,50,62,255}, {88,42,56,255}, {151,54,59,255}},
    {{255,133,116,255}, HOSTILE_BOMB_RED, {255,35,40,255}, {219,14,31,255}},
    {{255,38,47,255}, {201,15,45,255}},
    {{255,193,177,255}, HOSTILE_BOMB_RED, {255,36,42,255}}
};

static const BurstPalette& MaterialPalette(ImpactMaterial material) {
    return material == ImpactMaterial::Rock ? rock : metal;
}

static constexpr const BurstPalette* effectPalettes[] = {&metal, &rock, &goldBlast, &redBlast};
void LoadEffectTextures() { particleArt::load(effectPalettes); }
void UnloadEffectTextures() { particleArt::unload(); }

struct Particle {
    Vector2 position;
    Vector2 velocity;
    float lifetime;
    float maxLifetime;
    float radius;
    Color color;
    float angle;
    float spin;
    ParticleKind kind;
    std::int8_t sparkX = 0, sparkY = 0;
    std::uint8_t variant = 0;
};

struct ImpactFlash {
    bool active;
    Vector2 position;
    float lifetime;
    float maxLifetime;
    float radius;
    bool pixel;
    FlashColors colors;
};

struct BlastWave {
    Vector2 position;
    float radius;
    float remaining;
    Color color, highlight;
};

static constexpr float blastWaveLifetime = 0.38f;
static ParticlePool<Particle,256> particles;
static ImpactFlash impactFlashes[32];
static BlastWave blastWaves[12];
static FloatingText floatingTexts[MAX_FLOATING_TEXTS];

static float shakeTimer = 0.0f;
static float shakeDuration = 0.0f;
static float shakeIntensity = 0.0f;

static struct EmpPulse {
    bool active;
    Vector2 origin;
    float radius;
    float maxRadius;
    float lifetime;
    float maxLifetime;
} empPulse = { false };

void InitEffects() {
    InitEngineExhaust();
    particles.clear();
    for (ImpactFlash& flash : impactFlashes) flash = {};
    for (BlastWave& wave : blastWaves) wave = {};
    for (int i = 0; i < MAX_FLOATING_TEXTS; i++) {
        floatingTexts[i] = { false };
    }
    shakeTimer = 0.0f;
    shakeDuration = 0.0f;
    shakeIntensity = 0.0f;
    empPulse = { false };
}

void TriggerEmpPulse(Vector2 origin) {
    PlaySfx(SfxId::EMP_PULSE);
    empPulse.active = true;
    empPulse.origin = origin;
    empPulse.radius = 0.0f;
    empPulse.maxRadius = hypotf((float)gameWidth, (float)gameHeight) * 0.85f;
    empPulse.lifetime = 0.55f;
    empPulse.maxLifetime = 0.55f;
}

static Particle* AcquireParticle(ParticleKind kind) {
    if (auto* particle = particles.acquire()) return particle;
    if (kind == ParticleKind::Smoke) return nullptr;
    // Reuse the most faded smoke first when an impact fills the pool.
    Particle* fadingSmoke = nullptr;
    particles.forEach([&](Particle& particle) {
        if (particle.kind == ParticleKind::Smoke &&
            (!fadingSmoke || particle.lifetime < fadingSmoke->lifetime)) {
            fadingSmoke = &particle;
        }
    });
    return fadingSmoke;
}

static void AddFlash(Vector2 position, float radius, float lifetime, bool pixel, FlashColors colors) {
    for (ImpactFlash& flash : impactFlashes) {
        if (flash.active) continue;
        flash = {true, position, lifetime, lifetime, radius * COMBAT_SIZE_SCALE, pixel, colors};
        return;
    }
}

void TriggerScreenShake(float intensity, float duration) {
    if (intensity > shakeIntensity) {
        shakeIntensity = intensity;
    }
    if (duration > shakeDuration) {
        shakeDuration = duration;
    }
    shakeTimer = shakeDuration;
}

void TriggerPlayerHitShake(float damage) {
    PlaySfx(SfxId::PLAYER_HIT);
    float intensity = fminf(4.0f + damage * 0.18f, flight::maxHitShake);
    float duration = 0.1f + fminf(damage * 0.004f, 0.12f);
    TriggerScreenShake(intensity, duration);
}

Vector2 GetShakeOffset() {
    if (shakeTimer <= 0.f || shakeDuration <= 0.f) return {};
    const float magnitude = shakeIntensity * (shakeTimer / shakeDuration);
    return {(GetRandomValue(-100, 100) / 100.f) * magnitude,
            (GetRandomValue(-100, 100) / 100.f) * magnitude};
}

static void EmitPixelBurst(Vector2 position, ParticleKind kind, int count, float speed, float size,
                           const BurstPalette& colors, Vector2 incoming = {}) {
    const Color* palette = kind == ParticleKind::Spark ? colors.sparks :
        (kind == ParticleKind::Smoke ? colors.smoke : colors.fragments);
    const auto scheme = std::find(std::begin(effectPalettes), std::end(effectPalettes), &colors);
    const int firstVariant = int(scheme - effectPalettes)*6 + (kind == ParticleKind::Fragment ? 3 : 0);
    const bool directional = Vector2LengthSqr(incoming) > 0.0f;
    const float outward = atan2f(-incoming.y, -incoming.x) * RAD2DEG;

    for (int i = 0; i < count; ++i) {
        Particle* particle = AcquireParticle(kind);
        if (!particle) break;
        const float degrees = directional
            ? outward + GetRandomValue(-70, 70)
            : 360.0f * i / count + GetRandomValue(-18, 18);
        const Vector2 heading = {cosf(degrees * DEG2RAD), sinf(degrees * DEG2RAD)};
        Vector2 velocity = Vector2Scale(heading, speed * GetRandomValue(55, 125) / 100.0f);
        if (kind == ParticleKind::Smoke) velocity.y -= 15.0f;
        const float baseLife = kind == ParticleKind::Spark ? 0.17f : (kind == ParticleKind::Fragment ? 0.38f : 0.52f);
        const float life = baseLife * GetRandomValue(80, 135) / 100.0f;
        *particle = {
            position, velocity, life, life, size * COMBAT_SIZE_SCALE * GetRandomValue(75, 115) / 100.0f,
            {}, degrees, 0, kind
        };
        const int shade = GetRandomValue(0, 2);
        particle->color = palette[shade];
        particle->spin = float(GetRandomValue(-560, 560));
        particle->variant = std::uint8_t(firstVariant + shade);
        if (kind == ParticleKind::Spark) {
            particle->sparkX = std::int8_t(roundf(heading.x));
            particle->sparkY = std::int8_t(roundf(heading.y));
        }
    }
}

static void SpawnPixelExplosion(Vector2 position, int count, float speed, float size, const BurstPalette& colors) {
    AddFlash(position, size * 2.25f, 0.14f, true, colors.flash);
    EmitPixelBurst(position, ParticleKind::Spark, count + 3, speed * 1.2f, 2.0f, colors);
    EmitPixelBurst(position, ParticleKind::Fragment, count / 2 + 2, speed * 0.72f, size * 0.85f, colors);
    EmitPixelBurst(position, ParticleKind::Smoke, count / 2 + 2, speed * 0.34f, size * 1.6f, colors);
}

static void SpawnExplosion(Vector2 position, AsteroidSize size, bool playSfx, const BurstPalette& colors) {
    int particleCount = 0;
    float baseSpeed = 0.0f;
    float maxRadius = 0.0f;
    float shakePower = 0.0f;
    float shakeTime = 0.0f;

    switch (size) {
        case SMALL:
            particleCount = 8;
            baseSpeed = 120.0f;
            maxRadius = 4.0f;
            shakePower = 2.5f;
            shakeTime = 0.08f;
            break;
        case MEDIUM:
            particleCount = 14;
            baseSpeed = 160.0f;
            maxRadius = 6.0f;
            shakePower = 5.0f;
            shakeTime = 0.12f;
            break;
        case LARGE:
            particleCount = 22;
            baseSpeed = 220.0f;
            maxRadius = 9.0f;
            shakePower = 8.0f;
            shakeTime = 0.18f;
            break;
    }

    TriggerScreenShake(shakePower, shakeTime);
    if (playSfx) {
        PlaySfx(size == LARGE ? SfxId::EXPLOSION_LARGE : SfxId::EXPLOSION_SMALL);
    }
    if (UsesFleetEffects()) {
        SpawnPixelExplosion(position, particleCount, baseSpeed, maxRadius, colors);
        return;
    }

    for (int i = 0; i < particleCount; i++) {
        Particle* particle = AcquireParticle(ParticleKind::Round);
        if (!particle) break;

        float angle = DEG2RAD * (360.0f * i / particleCount + GetRandomValue(-18, 18));
        float speed = baseSpeed + GetRandomValue(-40, 80);
        const float life = 0.25f + GetRandomValue(0, 20) / 100.0f;
        *particle = {
            position, {cosf(angle) * speed, sinf(angle) * speed}, life, life,
            (1.5f + GetRandomValue(0, int(maxRadius * 10)) / 10.0f) * COMBAT_SIZE_SCALE, colors.rounds[GetRandomValue(0, 3)],
            0.0f, 0.0f, ParticleKind::Round
        };
    }
}

void SpawnExplosion(Vector2 position, AsteroidSize size, bool playSfx, ImpactMaterial material) {
    SpawnExplosion(position, size, playSfx, MaterialPalette(material));
}

void SpawnShipKillText(Vector2 position, rift::Kill method, int points) {
    // The kill payout captures the multiplier before any bonuses on this hit.
    constexpr int base = arcade::CombatScore::rules[arcade::CombatScore::ShipKill].base;
    auto show = [&](const char* text, Color colour) {
        SpawnFloatingText(position, points ? TextFormat("%s +%d", text, base) : text, colour, points / base);
    };
    switch (method) {
    case rift::Kill::Laser: show("BLASTED!",{125,225,255,255}); break;
    case rift::Kill::Bomb: show("DESTROYED!",BOMB_GOLD); break;
    case rift::Kill::Ram: show("RAMMED!",{255,192,109,255}); break;
    case rift::Kill::Blades: show("SLICED!",{255,192,109,255}); break;
    case rift::Kill::Equipment: show("OVERLOADED!",{146,235,255,255}); break;
    case rift::Kill::None: break;
    }
}

void SpawnShipExplosion(Vector2 position) {
    PlaySfx(SfxId::SHIP_EXPLOSION);
    if (UsesFleetEffects()) {
        SpawnPixelExplosion(position, 13, 162.0f, 7.0f, metal);
    } else {
        SpawnExplosion(position, SMALL, false);
    }
    TriggerScreenShake(3.0f, 0.1f);
}

void SpawnWreckSparks(Vector2 position, Vector2 rockNormal) {
    const bool rockHit = Vector2LengthSqr(rockNormal) > 0.0f;
    const bool pixel = UsesFleetEffects();
    AddFlash(position, rockHit ? 18.0f : 7.0f, 0.1f, pixel, metal.flash);
    if (!pixel) return;
    const Vector2 incoming = Vector2Negate(rockNormal);
    EmitPixelBurst(position, ParticleKind::Spark, rockHit ? 17 : 5, rockHit ? 285.0f : 134.0f, 2.0f, metal, incoming);
    EmitPixelBurst(position, ParticleKind::Smoke, 3, 70.0f, 8.0f, metal, incoming);
    if (rockHit) EmitPixelBurst(position, ParticleKind::Fragment, 12, 195.0f, 7.0f, rock, incoming);
}

void SpawnPlayerDeathExplosion(Vector2 position, float hullRadius) {
    PlaySfx(SfxId::SHIP_EXPLOSION);
    const bool pixel = UsesFleetEffects();
    if (pixel) {
        SpawnPixelExplosion(position, 34, 345.0f, 15.0f, metal);
    } else {
        SpawnExplosion(position, LARGE, false, metal);
    }
    AddFlash(position, std::clamp(hullRadius, 32.0f, 72.0f), 0.22f, pixel, metal.flash);
    TriggerScreenShake(flight::maxHitShake, 0.22f);
    if (!pixel) return;
    for (BlastWave& wave : blastWaves) {
        if (wave.remaining > 0.0f) continue;
        wave = {position, std::clamp(hullRadius * 2.6f, 88.0f, 160.0f), blastWaveLifetime,
                metal.flash.rays, metal.flash.rim};
        break;
    }
}

void SpawnBombDetonation(Vector2 position, float blastRadius, bool hostile) {
    const auto& colors = hostile ? redBlast : goldBlast;
    SpawnExplosion(position, LARGE, true, colors);
    SpawnFloatingText(position, "BLAST!", hostile ? HOSTILE_BOMB_RED : BOMB_GOLD);
    if (!UsesFleetEffects() || blastRadius <= 0.0f) return;
    for (BlastWave& wave : blastWaves) {
        if (wave.remaining > 0.0f) continue;
        wave = {position, blastRadius, blastWaveLifetime, colors.flash.rays, colors.flash.rim};
        break;
    }
}

void SpawnLaserImpact(Vector2 position, Vector2 incoming, ImpactMaterial material) {
    PlaySfx(SfxId::LASER_IMPACT);
    TriggerScreenShake(1.5f, 0.05f);
    const bool pixel = UsesFleetEffects();
    const auto& colors = MaterialPalette(material);
    AddFlash(position, 10.0f, 0.08f, pixel, colors.flash);
    if (pixel) {
        EmitPixelBurst(position, ParticleKind::Spark, 6, 190.0f, 2.0f, colors, incoming);
        EmitPixelBurst(position, ParticleKind::Fragment, 3, 115.0f, 3.7f, colors, incoming);
        EmitPixelBurst(position, ParticleKind::Smoke, 2, 52.0f, 6.0f, colors, incoming);
        return;
    }

    for (int i = 0; i < 4; i++) {
        Particle* particle = AcquireParticle(ParticleKind::Round);
        if (!particle) break;

        float angle = DEG2RAD * GetRandomValue(0, 360);
        float speed = GetRandomValue(60, 140);
        *particle = {
            position, {cosf(angle) * speed, sinf(angle) * speed}, 0.12f, 0.12f,
            2.0f * COMBAT_SIZE_SCALE, GetRandomValue(0, 1) == 0 ? WHITE : YELLOW, 0.0f, 0.0f, ParticleKind::Round
        };
    }
}

void SpawnHealingText(Vector2 position, float gainedHP) {
    if (gainedHP <= 0.0f) return;
    SpawnFloatingText(position, TextFormat("+%.3g HP", gainedHP), {105, 255, 159, 255});
}

static constexpr int FLOATING_TEXT_SIZE = 22;
static constexpr int FLOATING_DRAW_SIZE = int(FLOATING_TEXT_SIZE * COMBAT_SIZE_SCALE);
static constexpr int MULTIPLIER_SIZE = 17;
static constexpr float FLOATING_TEXT_SPACING = 14.0f;
static constexpr float FLOATING_LIFETIME = .9f, FLOATING_RISE_SPEED = 40.f;

void SpawnFloatingText(Vector2 position, const char* text, Color color, int multiplier) {
    // Keep nearby callouts in one tight stack, with at most 40% line overlap.
    // Every line drifts at the same speed, so this spacing stays intact.
    FloatingText* slot = nullptr;
    for (auto& label : floatingTexts) {
        if (!label.active) { slot = &label; break; }
    }
    if (!slot) return;
    snprintf(slot->text, sizeof(slot->text), "%s", text);
    slot->stackWidth = ArcadeWidth(slot->text, FLOATING_TEXT_SIZE);
    slot->drawWidth = ArcadeWidth(slot->text, FLOATING_DRAW_SIZE);
    slot->multiplier[0] = '\0';
    if (multiplier) {
        snprintf(slot->multiplier, sizeof(slot->multiplier), "×%d", multiplier);
        constexpr int gap = 5;
        const int extra = gap + ArcadeWidth(slot->multiplier, MULTIPLIER_SIZE);
        slot->multiplierOffset = slot->drawWidth + gap;
        slot->drawWidth += extra;
        slot->stackWidth += extra;
        // Leave the wreck and its scrap pickup visible as the score floats up.
        constexpr int clearance = 18;
        const float above = position.y - FLOATING_DRAW_SIZE - clearance;
        position.y = above >= FLOATING_LIFETIME * FLOATING_RISE_SPEED ? above : position.y + clearance;
        const float inset = slot->drawWidth * .5f + flight::maxHitShake;
        position.x = std::clamp(position.x, inset, gameWidth - inset);
    }
    for (int pass = 0; pass < MAX_FLOATING_TEXTS; ++pass) {
        bool moved = false;
        for (const auto& label : floatingTexts) {
            if (!label.active) continue;
            const float combinedWidth = (slot->stackWidth + label.stackWidth) * 0.5f;
            if (fabsf(position.x - label.position.x) >= combinedWidth + 2.0f) continue;
            if (fabsf(position.y - label.position.y) >= FLOATING_TEXT_SPACING) continue;
            position.y = label.position.y + FLOATING_TEXT_SPACING;
            moved = true;
        }
        if (!moved) break;
    }
    slot->active = true;
    slot->position = position;
    slot->lifetime = slot->maxLifetime = FLOATING_LIFETIME;
    slot->color = color;
}

void UpdateFloatingTexts(float deltaTime) {
    for (int i = 0; i < MAX_FLOATING_TEXTS; i++) {
        FloatingText* label = &floatingTexts[i];
        if (!label->active) continue;

        label->lifetime -= deltaTime;
        label->position.y -= FLOATING_RISE_SPEED * deltaTime;
        if (label->lifetime <= 0.0f) {
            label->active = false;
        }
    }
}

void DrawFloatingTexts() {
    for (int i = 0; i < MAX_FLOATING_TEXTS; i++) {
        FloatingText* label = &floatingTexts[i];
        if (!label->active) continue;

        float alpha = label->lifetime / label->maxLifetime;
        const int x = int(label->position.x - label->drawWidth / 2.0f);
        const int y = int(label->position.y);
        auto draw = [&](const char* text, int left, int size, Color color) {
            const int top = y + (FLOATING_DRAW_SIZE - size) / 2;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if (dx || dy) DrawArcadeText(text, left + dx, top + dy, size, Fade(BLACK, alpha));
                }
            }
            DrawArcadeText(text, left, top, size, Fade(color, alpha));
        };
        draw(label->text, x, FLOATING_DRAW_SIZE, label->color);
        if (label->multiplier[0])
            draw(label->multiplier, x + label->multiplierOffset, MULTIPLIER_SIZE, BOMB_GOLD);
    }
}

static void UpdateParticles(float deltaTime) {
    if (particles.empty()) return;
    const float frames = deltaTime * 60.0f;
    const float roundDrag = powf(0.92f, frames);
    const float smokeDrag = powf(0.965f, frames);
    const float debrisDrag = powf(0.985f, frames);
    particles.forEach([&](Particle& particle) {
        particle.lifetime -= deltaTime;
        if (particle.lifetime <= 0.0f) {
            particles.retire(particle);
            return;
        }

        particle.position = Vector2Add(particle.position, Vector2Scale(particle.velocity, deltaTime));
        particle.angle += particle.spin * deltaTime;
        const float drag = particle.kind == ParticleKind::Round ? roundDrag :
            (particle.kind == ParticleKind::Smoke ? smokeDrag : debrisDrag);
        particle.velocity = Vector2Scale(particle.velocity, drag);
    });
}

void UpdateEffects(float deltaTime) {
    UpdateParticles(deltaTime);
    UpdateFloatingTexts(deltaTime);

    if (empPulse.active) {
        empPulse.lifetime -= deltaTime;
        float progress = 1.0f - (empPulse.lifetime / empPulse.maxLifetime);
        empPulse.radius = empPulse.maxRadius * progress;
        if (empPulse.lifetime <= 0.0f) {
            empPulse.active = false;
        }
    }

    if (shakeTimer > 0.0f) {
        shakeTimer -= deltaTime;
        if (shakeTimer <= 0.0f) {
            shakeTimer = 0.0f;
            shakeDuration = 0.0f;
            shakeIntensity = 0.0f;
        }
    }

    for (ImpactFlash& flash : impactFlashes) {
        if (!flash.active) continue;
        flash.lifetime -= deltaTime;
        if (flash.lifetime <= 0.0f) {
            flash.active = false;
        }
    }
    for (BlastWave& wave : blastWaves) {
        if (wave.remaining > 0.0f) wave.remaining -= deltaTime;
    }
}

static void DrawCell(int x, int y, int size, Color color) {
    if (particleArt::atlas.id)
        DrawTexturePro(particleArt::atlas, particleArt::solid,
                       {float(x-size/2),float(y-size/2),float(size),float(size)}, {}, 0, color);
    else DrawRectangle(x - size / 2, y - size / 2, size, size, color);
}

static void DrawPixelPattern(Vector2 position, const char* const* rows, int side, int cell,
                             int quarterTurns, const Color (&palette)[3]) {
    constexpr int rightX[] = {1, 0, -1, 0};
    constexpr int rightY[] = {0, 1, 0, -1};
    const int rx = rightX[quarterTurns];
    const int ry = rightY[quarterTurns];
    const int x = int(roundf(position.x));
    const int y = int(roundf(position.y));
    const int center = side / 2;

    for (int row = 0; row < side; ++row) {
        for (int col = 0; col < side; ++col) {
            const int shade = rows[row][col] - '1';
            if (shade < 0) continue;
            const int u = (col - center) * cell;
            const int v = (row - center) * cell;
            DrawCell(x + u * rx - v * ry, y + u * ry + v * rx, cell, palette[shade]);
        }
    }
}

static void DrawParticle(const Particle& particle) {
    const float alpha = particle.lifetime / particle.maxLifetime;
    switch (particle.kind) {
        case ParticleKind::Round:
            DrawCircleV(particle.position, particle.radius * (0.5f + alpha * 0.5f), Fade(particle.color, alpha));
            break;
        case ParticleKind::Spark: {
            const int cell = alpha > 0.36f && particle.radius >= 1.6f ? 3 : 2;
            const float glow = sqrtf(alpha);
            const int dx = particle.sparkX * cell;
            const int dy = particle.sparkY * cell;
            const auto& trail = effectPalettes[particle.variant/6]->trail;
            const int x = int(roundf(particle.position.x));
            const int y = int(roundf(particle.position.y));
            DrawCell(x - dx * 2, y - dy * 2, cell - 1, Fade(trail.far, glow * 0.7f));
            DrawCell(x - dx, y - dy, cell, Fade(trail.near, glow));
            DrawCell(x, y, cell, Fade(particle.color, glow));
            break;
        }
        case ParticleKind::Fragment: {
            const int cell = int(fmaxf(1.0f, roundf(particle.radius * 0.5f)));
            const auto turn = static_cast<unsigned>(int(roundf(particle.angle / 90.0f))) % 4;
            if (particleArt::draw(particle.position,particle.variant,cell,turn,alpha)) break;
            const Color palette[] = {
                Fade(ColorBrightness(particle.color, -0.45f), alpha),
                Fade(particle.color, alpha),
                Fade(ColorBrightness(particle.color, 0.3f), alpha)
            };
            DrawPixelPattern(particle.position, particleArt::fragmentRows, 3, cell, turn, palette);
            break;
        }
        case ParticleKind::Smoke: {
            const float growth = 0.55f + (1.0f - alpha) * 0.85f;
            const int cell = int(fmaxf(1.0f, roundf(particle.radius * 0.28f * growth)));
            const float opacity = fminf(1.0f, (1.0f - alpha) * 7.0f) * alpha * 0.84f;
            const auto turn = static_cast<unsigned>(int(roundf(particle.angle / 90.0f))) % 4;
            if (particleArt::draw(particle.position,particle.variant,cell,turn,opacity)) break;
            const Color palette[] = {
                Fade(ColorBrightness(particle.color, -0.35f), opacity),
                Fade(particle.color, opacity),
                Fade(ColorBrightness(particle.color, 0.22f), opacity)
            };
            DrawPixelPattern(particle.position, particleArt::smokeRows, 7, cell, turn, palette);
            break;
        }
    }
}

static void DrawPixelFlash(const ImpactFlash& flash, float alpha) {
    const int x = int(roundf(flash.position.x));
    const int y = int(roundf(flash.position.y));
    const int core = int(fmaxf(2.0f, roundf(flash.radius * 0.7f * alpha)));
    const int reach = int(roundf(flash.radius * (1.5f - alpha * 0.4f)));
    const Color arms = Fade(flash.colors.rays, alpha * 0.85f);
    DrawRectangle(x - reach, y - 1, reach * 2 + 1, 3, arms);
    DrawRectangle(x - 1, y - reach, 3, reach * 2 + 1, arms);
    DrawCell(x, y, core + 2, Fade(flash.colors.rim, alpha));
    DrawCell(x, y, core, Fade(flash.colors.core, alpha));
}

static void DrawBlastWave(const BlastWave& wave) {
    const float remaining = wave.remaining / blastWaveLifetime;
    const float progress = 1.0f - remaining * remaining;
    const float radius = wave.radius * (0.14f + progress * 0.86f);
    const int points = int(24 + progress * 76);
    const Color rim = Fade(wave.color, remaining * 0.72f);
    const Color hot = Fade(wave.highlight, remaining * 0.94f);
    for (int i = 0; i < points; ++i) {
        if (remaining < 0.5f && i % 3 == 0) continue;
        const float angle = 2.0f * PI * (i + progress * 0.45f) / points;
        const float x = cosf(angle);
        const float y = sinf(angle);
        const int outerX = int(roundf(wave.position.x + x * radius));
        const int outerY = int(roundf(wave.position.y + y * radius));
        const int innerX = int(roundf(wave.position.x + x * (radius - 7.0f)));
        const int innerY = int(roundf(wave.position.y + y * (radius - 7.0f)));
        DrawCell(innerX, innerY, 3, rim);
        DrawCell(outerX, outerY, i % 4 == 0 ? 5 : 3, i % 4 == 0 ? hot : rim);
    }
}

void DrawEffects() {
    if (empPulse.active) {
        float progress = 1.0f - (empPulse.lifetime / empPulse.maxLifetime);
        float fade = 1.0f - progress;
        Color empBlue = { 80, 180, 255, (unsigned char)(90 * fade) };
        Color empRing = { 120, 210, 255, (unsigned char)(160 * fade) };

        DrawCircleV(empPulse.origin, empPulse.radius, empBlue);
        DrawCircleLinesV(empPulse.origin, empPulse.radius, empRing);
        DrawCircleLinesV(empPulse.origin, empPulse.radius * 0.72f, Fade(empRing, fade * 0.6f));

        const char* label = "EMP";
        int fontSize = 22;
        int textW = MeasureText(label, fontSize);
        DrawText(
            label,
            (int)(empPulse.origin.x - textW / 2.0f),
            (int)(empPulse.origin.y - fontSize / 2.0f),
            fontSize,
            Fade((Color){ 180, 230, 255, 255 }, fade * 0.5f)
        );
    }

    particles.forEach([](const Particle& particle) {
        if (particle.kind == ParticleKind::Smoke) DrawParticle(particle);
    });
    for (const BlastWave& wave : blastWaves) {
        if (wave.remaining > 0.0f) DrawBlastWave(wave);
    }
    particles.forEach([](const Particle& particle) {
        if (particle.kind != ParticleKind::Smoke) DrawParticle(particle);
    });
    for (const ImpactFlash& flash : impactFlashes) {
        if (!flash.active) continue;
        const float alpha = flash.lifetime / flash.maxLifetime;
        if (flash.pixel) {
            DrawPixelFlash(flash, alpha);
        } else {
            DrawCircleV(flash.position, flash.radius * (1.2f - alpha * 0.5f), Fade(WHITE, alpha * 0.85f));
            DrawCircleV(flash.position, flash.radius * 0.45f * alpha, Fade(YELLOW, alpha));
        }
    }

    DrawFloatingTexts();
}
