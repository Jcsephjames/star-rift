#include "bombs.hpp"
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
constexpr Color gold = {255, 205, 110, 255};
struct Bomb { Vector2 position; float age = 0; };
std::vector<Bomb> bombs;
std::vector<Vector2> pickups;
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
    capacity = (name == YWingShip.name || name == TieBomberShip.name) ? 4
             : (name == ShipTwoShip.name || name == TieFighterShip.name) ? 1 : 2;
    ammo = capacity;
}

void SpawnBomberPickup(const Ship& ship, Vector2 position) {
    if (ship.name == YWingShip.name || ship.name == TieBomberShip.name) {
        position.x = std::clamp(position.x, 20.0f, gameWidth - 20.0f);
        position.y = std::clamp(position.y, 20.0f, gameHeight - 20.0f);
        pickups.push_back(position);
    }
}

void SpawnBossBombRefill() {
    if (ammo == 0) pickups.push_back({gameWidth * 0.5f, gameHeight * 0.65f});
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
    for (auto it = pickups.begin(); it != pickups.end() && ammo < capacity;) {
        if (Within(*it, player.position, 28.0f)) {
            ++ammo;
            SpawnFloatingText(*it, "+1 BOMB", gold);
            it = pickups.erase(it);
        } else ++it;
    }
}

void DrawBombs() {
    for (Vector2 position : pickups) {
        DrawCircleV(position, 11, gold);
        DrawText("B", int(position.x) - 4, int(position.y) - 7, 14, BLACK);
    }
    for (const auto& bomb : bombs) {
        const float progress = std::min(bomb.age / fuse, 1.0f);
        const Color tint = ColorLerp(gold, RED, progress);
        DrawCircleLinesV(bomb.position, blastRadius, Fade(tint, 0.4f + progress * 0.45f));
        DrawCircleV(bomb.position, triggerRadius, tint);
        DrawRing(bomb.position, 12, 15, -90, -90 + progress * 360, 32, tint);
    }
}

void DrawBombHud() {
    const char* label = TextFormat("BOMBS %d/%d", ammo, capacity);
    DrawText(label, 20, gameHeight - 38, 20, gold);
}
