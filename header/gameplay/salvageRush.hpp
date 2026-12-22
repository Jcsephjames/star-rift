#pragma once
#include "playfield.hpp"
#include "ship.hpp"

struct Enemy;

namespace salvageRush {
inline constexpr int scrap = 60;

void load();
void unload();
void begin();
void update(float dt);
void fly(Enemy& ship, float dt);
flight::hull::Pose pose(const Enemy& ship);
void drawThrusters(const Enemy& ship);
void draw(const Enemy& ship);
void drawWarning(flight::View view);

// Reserve a normal enemy slot, including its contact state and spawn identity.
Enemy* spawn(const Ship& ship, Vector2 at, float heading, float hp);
}
