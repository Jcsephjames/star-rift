#include <raylib.h>
#include <vector>
#include "player.hpp"
#include "laser.hpp"
#include "globals.hpp"

bool Laser::IsOffScreen() const {
    return position.x < 0 || position.x > screenWidth ||
           position.y < 0 || position.y > screenHeight;
}
