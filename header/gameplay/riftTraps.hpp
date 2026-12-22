#pragma once
#include "playfield.hpp"

struct Enemy;
namespace riftGear {
void deployTraps(bool gravity);
void implodeSingularity();
void pullIntoWell(Enemy& enemy, float dt);
void updateMines(float dt);
void drawMineBody(Vector2 p, float size, float power);
void drawProjector(Vector2 p, float size, float t);
void drawTraps(flight::View view);
}
