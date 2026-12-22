#pragma once

class Laser;
namespace flight::hull { struct Pose; }

namespace riftGear {
void resetCaptainGear();
void updateCaptainGear(float dt);
void drawCaptainGear();
bool blockSiegeLaser(const Laser& laser, const flight::hull::Pose& pilot, float first);
}
