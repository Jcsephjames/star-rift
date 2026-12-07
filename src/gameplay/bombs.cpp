#include "playtestLog.hpp"
#include "bombs.hpp"
#include "arcadeText.hpp"
#include "textures.hpp"
#include "arcadeInput.hpp"
#include "asteroids.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "game.hpp"
#include "globals.hpp"
#include "player.hpp"
#include "runModifiers.hpp"
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace {
constexpr float fuse = 2.0f, armTime = 0.25f, triggerRadius = 10.0f, blastRadius = 115.0f;
constexpr float targetDamage = 40.0f, selfDamage = 20.0f;
constexpr Color gold = BOMB_GOLD;
struct Bomb { Vector2 position; float age = 0; };
std::vector<Bomb> bombs;
// 1.25 times the midpoint of health (12s) and scrap (14s).
constexpr float pickupLifetime = 16.25f;
constexpr float pickupFadeTime = 2.0f;
struct BombPickup { Vector2 position; float remaining = pickupLifetime; };
std::vector<BombPickup> pickups;
int ammo, capacity;

bool Within(Vector2 a, Vector2 b, float radius) {
    const float dx = a.x - b.x, dy = a.y - b.y;
    return dx * dx + dy * dy <= radius * radius;
}

// Fraction of the circular hitbox covered by the blast.
float BlastCoverage(Vector2 origin, Vector2 centre, float radius) {
    if (radius <= 0.0f) return Within(origin, centre, blastRadius) ? 1.0f : 0.0f;
    const double d = std::hypot(double(origin.x) - centre.x, double(origin.y) - centre.y);
    const double r = radius, R = blastRadius;
    if (d >= R + r) return 0.0f;
    if (d <= std::abs(R - r)) return float(std::min(1.0, R * R / (r * r)));
    const double a = std::clamp((d*d + r*r - R*R) / (2*d*r), -1.0, 1.0);
    const double b = std::clamp((d*d + R*R - r*r) / (2*d*R), -1.0, 1.0);
    const double area = r*r * (std::acos(a) - a * std::sqrt(1 - a*a))
                      + R*R * (std::acos(b) - b * std::sqrt(1 - b*b));
    return float(std::clamp(area / (std::acos(-1.0) * r*r), 0.0, 1.0));
}

bool Contact(Vector2 position) {
    if (enemiesOn) for (const auto& enemy : enemies)
        if (enemy.active && Within(position, enemy.position, triggerRadius + enemy.radius)) return true;
    if (asteroidsOn) for (const auto& asteroid : asteroids)
        if (asteroid.active && AsteroidOverlapsCircle(asteroid, position, triggerRadius)) return true;
    return false;
}

void Detonate(Vector2 position) {
    SpawnBombDetonation(position, blastRadius);
    SpawnFloatingText(position, "BLAST!", gold);
    LogPlaytestEvent("bomb_detonated");
    const float playerDamage = GetEffectiveBlastDamageTaken(
        selfDamage * BlastCoverage(position, player.position, player.radius));
    const float outgoingDamage = GetEffectiveOutgoingBlastDamage(targetDamage);
    if (playerDamage > 0.0f) {
        ApplyLoggedDamage("own_bomb", "Player bomb", selfDamage, playerDamage,
                          BlastCoverage(position, player.position, player.radius));
        TriggerPlayerHitShake(playerDamage);
    }
    // Snapshot the targets so fragments created by a blast aren't hit by that same blast.
    std::vector<std::pair<int, float>> rocks;
    if (asteroidsOn) for (int i = 0; i < MAX_ASTEROIDS; ++i) {
        const auto& rock = asteroids[i];
        if (!rock.active || !AsteroidOverlapsCircle(rock, position, blastRadius)) continue;
        const float coverage = BlastCoverage(position, rock.position, rock.radius);
        if (coverage > 0.0f) rocks.emplace_back(i, coverage <= 0.5f ? outgoingDamage * 0.5f : outgoingDamage);
    }
    for (const auto& [index, damage] : rocks) DamageAsteroidWithBomb(index, damage);
    if (enemiesOn) for (auto& enemy : enemies) {
        if (!enemy.active) continue;
        const float damage = outgoingDamage * BlastCoverage(position, enemy.position, enemy.radius);
        if (damage > 0.0f) DamageEnemyWithBomb(enemy, damage);
    }
}
}

void InitBombs() {
    bombs.clear();
    pickups.clear();
    const auto& name = player.ship.name;
    capacity = (name == YWingShip.name || name == TieBomberShip.name || name == ShlasherShip.name) ? 4
             : (name == ShipTwoShip.name || name == TieFighterShip.name) ? 1 : 2;
    ammo = capacity;
}

void AddBombCapacity(int slots) {
    capacity += slots;
    ammo += slots;
}

void SpawnBomberPickup(const Ship& ship, Vector2 position) {
    if (ship.name == YWingShip.name || ship.name == TieBomberShip.name) {
        position.x = std::clamp(position.x, 20.0f, gameWidth - 20.0f);
        position.y = std::clamp(position.y, 20.0f, gameHeight - 20.0f);
        pickups.push_back({position});
    }
}

void SpawnBossBombRefill() {
    if (ammo == 0) pickups.push_back({{gameWidth * 0.5f, gameHeight * 0.65f}});
}

void UpdateBombs(float deltaTime) {
    if ((PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || IsKeyPressed(KEY_SPACE)) && ammo > 0) {
        bombs.push_back({player.position});
        --ammo;
        LogPlaytestEvent("bomb_placed", "", "", ammo);
    }
    for (auto it = bombs.begin(); it != bombs.end();) {
        it->age += deltaTime;
        if (it->age >= fuse || (it->age >= armTime && Contact(it->position))) {
            const Vector2 position = it->position;
            it = bombs.erase(it);
            Detonate(position);
            if (game.gameOver) return;
        } else ++it;
    }
    for (auto it = pickups.begin(); it != pickups.end();) {
        it->remaining -= deltaTime;
        if (it->remaining <= 0.0f) {
            it = pickups.erase(it);
        } else if (ammo < capacity && Within(it->position, player.position, 28.0f)) {
            ++ammo;
            SpawnFloatingText(it->position, "+1 BOMB", gold);
            LogPlaytestEvent("bomb_pickup", "", "", ammo);
            it = pickups.erase(it);
        } else ++it;
    }
}

void DrawBombs() {
    const Texture2D pickupSprite = StyledBombPickupTexture();
    for (const auto& pickup : pickups) {
        const Vector2 position = pickup.position;
        const float alpha = std::min(pickup.remaining / pickupFadeTime, 1.0f);
        constexpr float size = 8.0f;
        const float pulse = 0.75f + 0.25f * sinf(float(GetTime()) * 5.0f + position.x * 0.03f);
        if (pickupSprite.id) {
            const float bob = (pulse - 0.75f) * 6.0f;
            DrawCenteredSprite(pickupSprite, {position.x, position.y + bob}, 24.0f, 0.0f, Fade(WHITE, alpha));
            continue;
        }
        const Vector2 corners[] = {{position.x, position.y - size}, {position.x + size, position.y},
                                   {position.x, position.y + size}, {position.x - size, position.y}};
        for (int i = 0; i < 4; ++i)
            DrawLineEx(corners[i], corners[(i + 1) % 4], 1.5f, Fade(gold, pulse * alpha));
        DrawArcadeText("B", position.x - ArcadeWidth("B", 8) / 2.0f, position.y - 4, 8, Fade(gold, alpha));
    }
    const Texture2D sprite = StyledBombTexture();
    for (const auto& bomb : bombs) {
        const float progress = std::min(bomb.age / fuse, 1.0f);
        const Color tint = ColorLerp(gold, RED, progress);
        constexpr int circleSegments = 96;
        const float sweep = progress * 360.0f;
        const int segments = int(std::ceil(progress * circleSegments));
        Vector2 previous = {bomb.position.x, bomb.position.y - blastRadius};
        for (int i = 1; i <= segments; ++i) {
            const float angle = (-90.0f + std::min(sweep, i * 360.0f / circleSegments)) * DEG2RAD;
            const Vector2 next = {bomb.position.x + cosf(angle) * blastRadius,
                                  bomb.position.y + sinf(angle) * blastRadius};
            DrawLineV(previous, next, tint);
            previous = next;
        }
        if (sprite.id) {
            if (shipStyle == ShipStyle::Steampunk) {
                const float blink = sinf(bomb.age * (9.0f + 18.0f * progress));
                const Color light = ColorLerp(WHITE, {255, 133, 100, 255}, blink > 0.3f ? progress : 0.0f);
                DrawCenteredSprite(sprite, bomb.position, 22.0f, 0.0f, light);
            } else {
                DrawCenteredSprite(sprite, bomb.position, 18.0f, 0.0f, WHITE);
            }
        } else {
            DrawPoly(bomb.position, 6, triggerRadius, 30, tint);
        }

    }
}

void DrawBombHud(float x, float y, float width, float height) {
    DrawRectangleRec({x, y, width, height}, {35, 35, 35, 150});
    DrawArcadeText(TextFormat("Bombs: %d / %d", ammo, capacity), x + 10, y + 5, 20, gold);
}
