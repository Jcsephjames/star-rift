#include <raylib.h>
#include <vector>
#include "player.hpp"
#include "laser.hpp"
#include "globals.hpp"

bool Laser::IsOffScreen() const {
    return position.x < 0 || position.x > screenWidth ||
           position.y < 0 || position.y > screenHeight;
}

#include "textures.hpp"

void Laser::Draw() const {
    const Texture2D bolt = fromEnemy ? enemyBoltTexture : playerBoltTexture;
    const float drawnWidth = size.x * 2.0f;
    const Rectangle dest = {position.x, position.y, drawnWidth, size.y};
    const Vector2 origin = {drawnWidth / 2, size.y / 2};
    const float angle = atan2f(direction.y, direction.x) * RAD2DEG - 90.0f;
    const float opacity = FadeOpacity();
    if (bolt.id) DrawTexturePro(bolt, {0, 0, float(bolt.width), float(bolt.height)}, dest, origin, angle, Fade(WHITE, opacity));
    else DrawRectanglePro(dest, origin, angle, Fade(color, opacity));
}
