#include "arcadeText.hpp"
#include "effects.hpp"
#include "globals.hpp"
#include "audio.hpp"
#include "textures.hpp"
#include <raymath.h>
#include <cmath>
#include <cstdio>

enum class ParticleKind { Round, Spark, Fragment, Smoke };

struct Particle {
    bool active;
    Vector2 position;
    Vector2 velocity;
    float lifetime;
    float maxLifetime;
    float radius;
    Color color;
    ParticleKind kind;
    float angle;
    float spin;
};

struct ImpactFlash {
    bool active;
    Vector2 position;
    float lifetime;
    float maxLifetime;
    float radius;
    bool pixel;
};

struct BlastWave {
    Vector2 position;
    float radius;
    float remaining;
};

static constexpr float blastWaveLifetime = 0.38f;
static Particle particles[256];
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
    for (Particle& particle : particles) particle = {};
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
    Particle* fadingSmoke = nullptr;
    for (Particle& particle : particles) {
        if (!particle.active) return &particle;
        if (particle.kind == ParticleKind::Smoke &&
            (!fadingSmoke || particle.lifetime < fadingSmoke->lifetime)) {
            fadingSmoke = &particle;
        }
    }
    return kind == ParticleKind::Smoke ? nullptr : fadingSmoke;
}

static void AddFlash(Vector2 position, float radius, float lifetime, bool pixel) {
    for (ImpactFlash& flash : impactFlashes) {
        if (flash.active) continue;
        flash = {true, position, lifetime, lifetime, radius, pixel};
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
    float intensity = fminf(4.0f + damage * 0.18f, 11.0f);
    float duration = 0.1f + fminf(damage * 0.004f, 0.12f);
    TriggerScreenShake(intensity, duration);
}

Camera2D GetShakeCamera() {
    Camera2D camera = { 0 };
    camera.offset = { gameWidth / 2.0f, gameHeight / 2.0f };
    camera.target = { gameWidth / 2.0f, gameHeight / 2.0f };
    camera.rotation = 0.0f;
    camera.zoom = 1.0f;

    if (shakeTimer > 0.0f && shakeDuration > 0.0f) {
        float decay = shakeTimer / shakeDuration;
        float magnitude = shakeIntensity * decay;
        camera.target.x += (GetRandomValue(-100, 100) / 100.0f) * magnitude;
        camera.target.y += (GetRandomValue(-100, 100) / 100.0f) * magnitude;
    }

    return camera;
}

static void EmitPixelBurst(Vector2 position, ParticleKind kind, int count, float speed, float size,
                           ImpactMaterial material, Vector2 incoming = {}) {
    constexpr Color sparks[] = {{255, 245, 199, 255}, {255, 198, 81, 255}, {255, 110, 39, 255}};
    constexpr Color metal[] = {{205, 123, 71, 255}, {148, 79, 56, 255}, {114, 103, 102, 255}};
    constexpr Color rock[] = {{155, 162, 185, 255}, {107, 117, 144, 255}, {76, 85, 113, 255}};
    constexpr Color soot[] = {{110, 96, 99, 255}, {91, 83, 97, 255}, {123, 104, 92, 255}};
    const Color* palette = kind == ParticleKind::Spark ? sparks :
        (kind == ParticleKind::Smoke ? soot : (material == ImpactMaterial::Rock ? rock : metal));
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
            true, position, velocity, life, life, size * GetRandomValue(75, 115) / 100.0f,
            palette[GetRandomValue(0, 2)], kind, degrees, float(GetRandomValue(-560, 560))
        };
    }
}

static void SpawnPixelExplosion(Vector2 position, int count, float speed, float size, ImpactMaterial material) {
    AddFlash(position, size * 2.25f, 0.14f, true);
    EmitPixelBurst(position, ParticleKind::Spark, count + 3, speed * 1.2f, 2.0f, material);
    EmitPixelBurst(position, ParticleKind::Fragment, count / 2 + 2, speed * 0.72f, size * 0.85f, material);
    EmitPixelBurst(position, ParticleKind::Smoke, count / 2 + 2, speed * 0.34f, size * 1.6f, material);
}

void SpawnExplosion(Vector2 position, AsteroidSize size, bool playSfx, ImpactMaterial material) {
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
    if (shipStyle == ShipStyle::Steampunk) {
        SpawnPixelExplosion(position, particleCount, baseSpeed, maxRadius, material);
        return;
    }

    Color colors[] = { WHITE, YELLOW, ORANGE, (Color){255, 120, 40, 255} };

    for (int i = 0; i < particleCount; i++) {
        Particle* particle = AcquireParticle(ParticleKind::Round);
        if (!particle) break;

        float angle = DEG2RAD * (360.0f * i / particleCount + GetRandomValue(-18, 18));
        float speed = baseSpeed + GetRandomValue(-40, 80);
        const float life = 0.25f + GetRandomValue(0, 20) / 100.0f;
        *particle = {
            true, position, {cosf(angle) * speed, sinf(angle) * speed}, life, life,
            1.5f + GetRandomValue(0, int(maxRadius * 10)) / 10.0f, colors[GetRandomValue(0, 3)],
            ParticleKind::Round, 0.0f, 0.0f
        };
    }
}

void SpawnShipExplosion(Vector2 position) {
    PlaySfx(SfxId::SHIP_EXPLOSION);
    if (shipStyle == ShipStyle::Steampunk) {
        SpawnPixelExplosion(position, 13, 162.0f, 7.0f, ImpactMaterial::Metal);
    } else {
        SpawnExplosion(position, SMALL, false);
    }
    TriggerScreenShake(3.0f, 0.1f);
}

void SpawnBombDetonation(Vector2 position, float blastRadius) {
    SpawnExplosion(position, LARGE, true, ImpactMaterial::Metal);
    if (shipStyle != ShipStyle::Steampunk || blastRadius <= 0.0f) return;
    for (BlastWave& wave : blastWaves) {
        if (wave.remaining > 0.0f) continue;
        wave = {position, blastRadius, blastWaveLifetime};
        break;
    }
}

void SpawnLaserImpact(Vector2 position, Vector2 incoming, ImpactMaterial material) {
    PlaySfx(SfxId::LASER_IMPACT);
    TriggerScreenShake(1.5f, 0.05f);
    const bool pixel = shipStyle == ShipStyle::Steampunk;
    AddFlash(position, 10.0f, 0.08f, pixel);
    if (pixel) {
        EmitPixelBurst(position, ParticleKind::Spark, 6, 190.0f, 2.0f, material, incoming);
        EmitPixelBurst(position, ParticleKind::Fragment, 3, 115.0f, 3.7f, material, incoming);
        EmitPixelBurst(position, ParticleKind::Smoke, 2, 52.0f, 6.0f, material, incoming);
        return;
    }

    for (int i = 0; i < 4; i++) {
        Particle* particle = AcquireParticle(ParticleKind::Round);
        if (!particle) break;

        float angle = DEG2RAD * GetRandomValue(0, 360);
        float speed = GetRandomValue(60, 140);
        *particle = {
            true, position, {cosf(angle) * speed, sinf(angle) * speed}, 0.12f, 0.12f,
            2.0f, GetRandomValue(0, 1) == 0 ? WHITE : YELLOW, ParticleKind::Round, 0.0f, 0.0f
        };
    }
}

void SpawnHealingText(Vector2 position, float gainedHP) {
    if (gainedHP <= 0.0f) return;
    SpawnFloatingText(position, TextFormat("+%.3g HP", gainedHP), {105, 255, 159, 255});
}

static constexpr int FLOATING_TEXT_SIZE = 22;
static constexpr float FLOATING_TEXT_SPACING = 14.0f;

void SpawnFloatingText(Vector2 position, const char* text, Color color) {
    // Keep nearby callouts in one tight stack, with at most 40% line overlap.
    // Every line drifts at the same speed, so this spacing stays intact.
    const float halfWidth = ArcadeWidth(text, FLOATING_TEXT_SIZE) * 0.5f;
    for (int pass = 0; pass < MAX_FLOATING_TEXTS; ++pass) {
        bool moved = false;
        for (const auto& label : floatingTexts) {
            if (!label.active) continue;
            const float combinedWidth = halfWidth + ArcadeWidth(label.text, FLOATING_TEXT_SIZE) * 0.5f;
            if (fabsf(position.x - label.position.x) >= combinedWidth + 2.0f) continue;
            if (fabsf(position.y - label.position.y) >= FLOATING_TEXT_SPACING) continue;
            position.y = label.position.y + FLOATING_TEXT_SPACING;
            moved = true;
        }
        if (!moved) break;
    }
    for (int i = 0; i < MAX_FLOATING_TEXTS; i++) {
        if (floatingTexts[i].active) continue;

        floatingTexts[i].active = true;
        floatingTexts[i].position = position;
        floatingTexts[i].lifetime = 0.9f;
        floatingTexts[i].maxLifetime = 0.9f;
        floatingTexts[i].color = color;
        snprintf(floatingTexts[i].text, sizeof(floatingTexts[i].text), "%s", text);
        return;
    }
}

void UpdateFloatingTexts(float deltaTime) {
    for (int i = 0; i < MAX_FLOATING_TEXTS; i++) {
        FloatingText* label = &floatingTexts[i];
        if (!label->active) continue;

        label->lifetime -= deltaTime;
        label->position.y -= 40.0f * deltaTime;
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
        const int fontSize = FLOATING_TEXT_SIZE;
        int textWidth = ArcadeWidth(label->text, fontSize);
        const int x = int(label->position.x - textWidth / 2.0f);
        const int y = int(label->position.y);
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx || dy) DrawArcadeText(label->text, x + dx, y + dy, fontSize, Fade(BLACK, alpha));
            }
        }
        DrawArcadeText(
            label->text,
            (int)(label->position.x - textWidth / 2.0f),
            (int)label->position.y,
            fontSize,
            Fade(label->color, alpha)
        );
    }
}

void UpdateEffects(float deltaTime) {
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

    const float frames = deltaTime * 60.0f;
    const float roundDrag = powf(0.92f, frames);
    const float smokeDrag = powf(0.965f, frames);
    const float debrisDrag = powf(0.985f, frames);
    for (Particle& particle : particles) {
        if (!particle.active) continue;
        particle.lifetime -= deltaTime;
        if (particle.lifetime <= 0.0f) {
            particle.active = false;
            continue;
        }

        particle.position = Vector2Add(particle.position, Vector2Scale(particle.velocity, deltaTime));
        particle.angle += particle.spin * deltaTime;
        const float drag = particle.kind == ParticleKind::Round ? roundDrag :
            (particle.kind == ParticleKind::Smoke ? smokeDrag : debrisDrag);
        particle.velocity = Vector2Scale(particle.velocity, drag);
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
    DrawRectangle(x - size / 2, y - size / 2, size, size, color);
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
            const float direction = atan2f(particle.velocity.y, particle.velocity.x);
            const int dx = int(roundf(cosf(direction))) * cell;
            const int dy = int(roundf(sinf(direction))) * cell;
            const int x = int(roundf(particle.position.x));
            const int y = int(roundf(particle.position.y));
            DrawCell(x - dx * 2, y - dy * 2, cell - 1, Fade({239, 84, 37, 255}, glow * 0.7f));
            DrawCell(x - dx, y - dy, cell, Fade({255, 146, 56, 255}, glow));
            DrawCell(x, y, cell, Fade(particle.color, glow));
            break;
        }
        case ParticleKind::Fragment: {
            constexpr const char* shape[] = {"023", "123", "110"};
            const int cell = int(fmaxf(1.0f, roundf(particle.radius * 0.5f)));
            const auto turn = static_cast<unsigned>(int(roundf(particle.angle / 90.0f))) % 4;
            const Color palette[] = {
                Fade(ColorBrightness(particle.color, -0.45f), alpha),
                Fade(particle.color, alpha),
                Fade(ColorBrightness(particle.color, 0.3f), alpha)
            };
            DrawPixelPattern(particle.position, shape, 3, cell, turn, palette);
            break;
        }
        case ParticleKind::Smoke: {
            constexpr const char* shape[] = {
                "0011000", "0122210", "1233220", "1233221", "0122221", "0112110", "0001100"
            };
            const float growth = 0.55f + (1.0f - alpha) * 0.85f;
            const int cell = int(fmaxf(1.0f, roundf(particle.radius * 0.28f * growth)));
            const float opacity = fminf(1.0f, (1.0f - alpha) * 7.0f) * alpha * 0.84f;
            const auto turn = static_cast<unsigned>(int(roundf(particle.angle / 90.0f))) % 4;
            const Color palette[] = {
                Fade(ColorBrightness(particle.color, -0.35f), opacity),
                Fade(particle.color, opacity),
                Fade(ColorBrightness(particle.color, 0.22f), opacity)
            };
            DrawPixelPattern(particle.position, shape, 7, cell, turn, palette);
            break;
        }
    }
}

static void DrawPixelFlash(const ImpactFlash& flash, float alpha) {
    const int x = int(roundf(flash.position.x));
    const int y = int(roundf(flash.position.y));
    const int core = int(fmaxf(2.0f, roundf(flash.radius * 0.7f * alpha)));
    const int reach = int(roundf(flash.radius * (1.5f - alpha * 0.4f)));
    const Color arms = Fade({255, 147, 58, 255}, alpha * 0.85f);
    DrawRectangle(x - reach, y - 1, reach * 2 + 1, 3, arms);
    DrawRectangle(x - 1, y - reach, 3, reach * 2 + 1, arms);
    DrawCell(x, y, core + 2, Fade({255, 190, 89, 255}, alpha));
    DrawCell(x, y, core, Fade({255, 248, 213, 255}, alpha));
}

static void DrawBlastWave(const BlastWave& wave) {
    const float remaining = wave.remaining / blastWaveLifetime;
    const float progress = 1.0f - remaining * remaining;
    const float radius = wave.radius * (0.14f + progress * 0.86f);
    const int points = int(24 + progress * 76);
    const Color copper = Fade({226, 104, 45, 255}, remaining * 0.72f);
    const Color hot = Fade({255, 205, 117, 255}, remaining * 0.94f);
    for (int i = 0; i < points; ++i) {
        if (remaining < 0.5f && i % 3 == 0) continue;
        const float angle = 2.0f * PI * (i + progress * 0.45f) / points;
        const float x = cosf(angle);
        const float y = sinf(angle);
        const int outerX = int(roundf(wave.position.x + x * radius));
        const int outerY = int(roundf(wave.position.y + y * radius));
        const int innerX = int(roundf(wave.position.x + x * (radius - 7.0f)));
        const int innerY = int(roundf(wave.position.y + y * (radius - 7.0f)));
        DrawCell(innerX, innerY, 3, copper);
        DrawCell(outerX, outerY, i % 4 == 0 ? 5 : 3, i % 4 == 0 ? hot : copper);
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

    for (const Particle& particle : particles) {
        if (particle.active && particle.kind == ParticleKind::Smoke) DrawParticle(particle);
    }
    for (const BlastWave& wave : blastWaves) {
        if (wave.remaining > 0.0f) DrawBlastWave(wave);
    }
    for (const Particle& particle : particles) {
        if (particle.active && particle.kind != ParticleKind::Smoke) DrawParticle(particle);
    }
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
