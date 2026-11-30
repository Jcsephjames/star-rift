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
#include <algorithm>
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

bool Contact(Vector2 position) {
    if (enemiesOn) for (const auto& enemy : enemies)
        if (enemy.active && Within(position, enemy.position, triggerRadius + enemy.radius)) return true;
    if (asteroidsOn) for (const auto& asteroid : asteroids)
        if (asteroid.active && Within(position, asteroid.position, triggerRadius + asteroid.radius)) return true;
    return false;
}

void Detonate(Vector2 position) {
    SpawnExplosion(position, LARGE);
    SpawnFloatingText(position, "BLAST!", gold);
    if (Within(position, player.position, blastRadius)) {
        player.life = std::max(0.0f, player.life - selfDamage);
        TriggerPlayerHitShake(selfDamage);
    }
    // Snapshot the targets so fragments created by a blast aren't hit by that same blast.
    std::vector<int> rocks;
    if (asteroidsOn) for (int i = 0; i < MAX_ASTEROIDS; ++i) {
        const auto& rock = asteroids[i];
        if (rock.active && Within(position, rock.position, blastRadius + rock.radius)) rocks.push_back(i);
    }
    for (int i : rocks) DamageAsteroidWithBomb(i, targetDamage);
    if (enemiesOn) for (auto& enemy : enemies)
        if (enemy.active && Within(position, enemy.position, blastRadius + enemy.radius))
            DamageEnemyWithBomb(enemy, targetDamage);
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
            it = pickups.erase(it);
        } else ++it;
    }
}

void DrawBombs() {
    for (const auto& pickup : pickups) {
        const Vector2 position = pickup.position;
        const float alpha = std::min(pickup.remaining / pickupFadeTime, 1.0f);
        constexpr float size = 8.0f;
        const float pulse = 0.75f + 0.25f * sinf(float(GetTime()) * 5.0f + position.x * 0.03f);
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
            constexpr float spriteWidth = 18.0f, spriteHeight = 9.0f;
            DrawTexturePro(sprite, {0, 0, float(sprite.width), float(sprite.height)},
                           {bomb.position.x, bomb.position.y, spriteWidth, spriteHeight},
                           {spriteWidth / 2, spriteHeight / 2}, 0, WHITE);
        } else {
            DrawPoly(bomb.position, 6, triggerRadius, 30, tint);
        }

    }
}

void DrawBombHud(float x, float y, float width, float height) {
    DrawRectangleRec({x, y, width, height}, {35, 35, 35, 150});
    DrawArcadeText(TextFormat("Bombs: %d / %d", ammo, capacity), x + 10, y + 5, 20, gold);
}
