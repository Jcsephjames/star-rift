#pragma once
#include "playfield.hpp"
#include "fusions/carrierGroup.hpp"

namespace riftGear {
void resetMissiles();
void launchEscortMissile(Owner owner, carrierGroup::Launcher& launcher, const flight::hull::Pose& pose, int index);
void updateMissiles(float dt);
void drawMissiles(flight::View view);
}
