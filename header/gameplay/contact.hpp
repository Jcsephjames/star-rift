#pragma once
#include <cmath>
#include <raymath.h>
#include "globals.hpp"

// Normal points from the other body towards the player. Respect arena wrapping.
inline Vector2 ContactOffset(Vector2 from, Vector2 to, bool wrap = true) {
    Vector2 d = Vector2Subtract(to, from);
    if (wrap) {
        if (gameWidth > 0) d.x = std::remainder(d.x, (float)gameWidth);
        if (yWrapping && gameHeight > 0) d.y = std::remainder(d.y, (float)gameHeight);
    }
    return d;
}
inline float ContactClosingSpeed(Vector2 playerVelocity, Vector2 otherVelocity, Vector2 normal) {
    return fmaxf(0.0f, -Vector2DotProduct(Vector2Subtract(playerVelocity, otherVelocity), normal));
}
// Speed unlocks damage, but stops increasing it at 300 pixels/second.
inline float ContactSpeedFactor(float closing) {
    return Clamp((closing - 20.0f) / 280.0f, 0.0f, 1.0f);
}
inline float ContactBounceSpeed(float closing) {
    return fminf(closing * 0.15f, 45.0f);
}
