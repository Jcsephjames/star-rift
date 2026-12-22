#pragma once
#include "fighterAI.hpp"
#include "playfield.hpp"

class Laser;

namespace riftGear {
void resetInterceptors();
void updateInterceptors(float dt);
rift::Target interceptorTarget(Vector2 position, rift::Target target);
int nearestInterceptor(const Laser& laser, float& first);
void hitInterceptor(int index, const Laser& laser, float t);
void drawInterceptors(flight::View view);
}
