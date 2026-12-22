#pragma once
#include <raylib.h>

namespace campaign::drones { struct Unit; }

namespace arcade3d {
// Submit inside an Overhead pass. Flash and grip are fractions of the
// corresponding repair pulse and pickup animation still remaining.
void drawRepairDrone(const campaign::drones::Unit& unit,float flash);
void drawCollectorDrone(Vector2 centre,Vector2 direction,float time,float grip,bool salvageBay,float scale=1);
}
