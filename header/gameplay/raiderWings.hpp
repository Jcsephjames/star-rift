#pragma once
#include "fighterAI.hpp"
#include "playfield.hpp"
#include "shipHull.hpp"

class Laser;

namespace campaign {
struct Escort;

// The Hunt flies the campaign launch roster inside the wrapping Arcade arena.
void initRaiderWings();
void updateRaiderWings(float dt);
int raiderWingCount();
bool raiderFocusActive();
rift::Target raiderTarget(Vector2 from);
flight::hull::Pose raiderWingPose(const Escort& wing);
bool hitRaiderWing(const Laser& laser, float first=2.f);
void damageRaiderWings(Vector2 centre, float radius, int damage);
// True when the ship takes the impact (including a shielded hit).
bool damageRaiderWingContact(Escort& wing, int damage);
bool damageRaiderLeadContact(float raw, float finalDamage, const char* kind, const char* source, float closing);
void drawRaiderWings(flight::View view);
void drawRaiderWingHud();
}
