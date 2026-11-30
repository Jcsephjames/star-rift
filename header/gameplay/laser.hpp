#ifndef LASER_HPP
#define LASER_HPP

#include <raylib.h>
#include <algorithm>
#include <string>
#include <cmath>
#include <vector>
#include "ship.hpp"

class Laser {
    public:
        Vector2 position;
        Vector2 direction;
        float speed;
        Vector2 size;

        int damage;
        bool fromEnemy;
        std::string sourceName;
        Color color;

    private:
        float rangeRemaining;

    public:
    
        Laser(Vector2 pos, Vector2 dir, float shotSpeed, Vector2 laserSize, int dmg, float range, bool enemyLaser = false)
        : position(pos), direction(dir), speed(shotSpeed), size(laserSize), damage(dmg),
          fromEnemy(enemyLaser), color(enemyLaser ? (Color){255, 140, 0, 255} : RED), rangeRemaining(range) {}
    
        bool Update(float delta) {
            if (rangeRemaining <= 0.0f) return false;
            const float step = std::min(speed * delta, rangeRemaining);
            position.x += direction.x * step;
            position.y += direction.y * step;
            rangeRemaining -= step;
            // Leave the endpoint available for collision checks this frame.
            return true;
        }
    
        float FadeOpacity() const {
            constexpr float fadeDistance = 40.0f;
            const float t = std::min(rangeRemaining / fadeDistance, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }

        void Draw() const;
        bool IsOffScreen() const;
    };
    
#endif
