// Headless regression checks. Include the collision implementation to exercise contact state.
#include "../src/gameplay/enemies.cpp"
#include "../src/gameplay/asteroids.cpp"
#include <cassert>
#include <cstdio>

static bool Near(float a, float b) { return fabsf(a-b) < 0.001f; }
int main() {
    assert(Near(ContactOffset({(float)gameWidth-5, 400}, {5, 400}).x, 10));
    assert(Near(ContactOffset({400, (float)gameHeight-5}, {400, 5}).y, 10));
    assert(Near(ContactClosingSpeed({-100, 50}, {100, 50}, {1, 0}), 200));
    assert(Near(ContactClosingSpeed({100, 50}, {-100, 50}, {1, 0}), 0));
    assert(Near(ContactClosingSpeed({0, 200}, {0, 0}, {1, 0}), 0));
    Ship ship;
    ship.damage = 10; ship.meleeDamageMultiplier = 1;
    assert(Near(ship.ComputeMeleeDamage(0), 0));
    assert(Near(ship.ComputeMeleeDamage(20), 0));
    assert(ship.ComputeMeleeDamage(21) < 0.2f);
    assert(Near(ship.ComputeMeleeDamage(300), 38.8f));
    assert(Near(ship.ComputeMeleeDamage(3000), ship.ComputeMeleeDamage(300)));
    runMods = {};
    float base = ship.ComputeMeleeDamage(3000);
    runMods.meleeDamageMult = 1.2f; runMods.collisionDamageMult = 2;
    assert(Near(GetEffectiveOutgoingMeleeDamage(base), base * 2.4f));
    for (auto& e : enemies) e.active = false;
    auto& e = enemies[0];
    e = {}; e.active = true; e.health = 100; e.radius = 20;
    e.ship.meleeDamageMultiplier = 0; // Avoid visual effects in headless test.
    e.position = {100, 100}; e.velocity = {100, 0};
    player.position = {130, 100}; player.travelVelocity = {-100, 50};
    player.radius = 20; player.life = 100; player.damageCooldown = 1;
    player.ship.meleeDamageMultiplier = 0; player.velocity = {};
    CheckEnemyPlayerCollisions();
    assert(e.touchingPlayer && Near(player.life, 100));
    assert(player.velocity.x > 0 && Near(player.velocity.y, 0));
    assert(Vector2Length(ContactOffset(e.position, player.position)) > 40);
    Vector2 recoil = player.velocity;
    // Re-create an overlap after protection expires: it must not become a new hit.
    player.position = Vector2Add(e.position, {30, 0});
    player.damageCooldown = 0; e.ship.meleeDamageMultiplier = 1;
    CheckEnemyPlayerCollisions();
    assert(Near(player.life, 100));
    assert(Near(player.velocity.x, recoil.x));
    player.position = Vector2Add(e.position, {44, 0});
    CheckEnemyPlayerCollisions();
    assert(!e.touchingPlayer);
    assert(Near(ContactOffset({400, (float)gameHeight-5}, {400, 5}, false).y, 10-(float)gameHeight));
    runMods = {}; runMods.meleeDamageTakenMult = 1.6f;
    assert(Near(GetEffectiveMeleeDamageTaken(50), 80));
    e.active = false;
    for (auto& rock : asteroids) rock.active = false;
    auto& rock = asteroids[0];
    rock = {}; rock.active = true; rock.size = SMALL; rock.radius = 15; rock.health = 100;
    rock.position = {100, 100}; rock.velocity = {100, 0};
    player.position = {125, 100}; player.travelVelocity = {-100, 0};
    player.life = 100; player.damageCooldown = 1; player.velocity = {};
    CheckAsteroidPlayerCollisions(0.016f);
    assert(rock.touchingPlayer && Near(player.life, 100));
    assert(player.velocity.x > 0);
    player.position = Vector2Add(rock.position, {25, 0});
    player.damageCooldown = 0;
    CheckAsteroidPlayerCollisions(0.016f);
    assert(Near(player.life, 100));
    player.position = Vector2Add(rock.position, {40, 0});
    CheckAsteroidPlayerCollisions(0.016f);
    assert(!rock.touchingPlayer);
    puts("Contact tests passed");
}
