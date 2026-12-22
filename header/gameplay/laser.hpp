#pragma once
#include "shipCollision.hpp"
#include "playfield.hpp"
#include <string>
#include <vector>

class Laser {
public:
    Vector2 position, previousPosition;
    Vector2 direction;
    float speed;
    Vector2 size;
    int damage;
    bool fromEnemy;
    bool fromInterceptor = false;
    bool fromPrimary = false; // Direct pilot fire, excluding beams, reflections and passive turrets.
    unsigned sourceSpawnId = 0; // Keep the actual attacker even if several ships share a name.
    // Only the Soot Moth's two primary bolts share a volley. The survivor
    // remembers which ship the other bolt hit, even after the list is reordered.
    unsigned flashpointVolley = 0, flashpointTarget = 0;
    std::string sourceName;
    Color color;

    Laser(Vector2 pos, Vector2 dir, float shotSpeed, Vector2 laserSize, int dmg, float range,
          bool enemyLaser = false, const char* source = "")
        : position(pos), previousPosition(pos), direction(dir), speed(shotSpeed), size(laserSize),
          damage(dmg), fromEnemy(enemyLaser), sourceName(source),
          color(enemyLaser ? Color{255,140,0,255} : RED), rangeRemaining(range) {}

    // Keep the muzzle on the ship even when an AI or upgrade aims elsewhere.
    static void volley(std::vector<Laser>& bolts, const flight::hull::Pose& ship, Vector2 aim,
                       float speed, Vector2 size, int damage, float range, bool enemy, const char* source = "") {
        size = Vector2Scale(size,COMBAT_SIZE_SCALE);
        for (int i=0; i<ship.guns(); ++i)
            bolts.emplace_back(ship.muzzle(i),ship.shot(i,aim),speed,size,damage,range,enemy,source);
    }

    bool Update(float delta) {
        if (rangeRemaining <= 0.0f) return false;
        previousPosition = position;
        const float step = std::min(speed * delta, rangeRemaining);
        position.x += direction.x * step;
        position.y += direction.y * step;
        rangeRemaining -= step;
        // Leave the endpoint available for collision checks this frame.
        return true;
    }

    // The drawn bolt is two half-widths across and one full length long.
    flight::hull::Box beam() const { return {previousPosition,direction,size.y*.5f,size.x}; }
    Vector2 travel() const { return Vector2Subtract(position,previousPosition); }
    Vector2 at(float t) const { return Vector2Add(previousPosition,Vector2Scale(travel(),t)); }

    // Reject distant targets before building their rotating hull transforms.
    bool mayReach(Vector2 centre, float outer = flight::hull::maxRadius) const {
        const auto d = travel();
        const float reach = outer + size.y*.5f + size.x + std::abs(d.x) + std::abs(d.y);
        return Vector2DistanceSqr(previousPosition,centre) <= reach*reach;
    }
    bool nearer(const flight::hull::Pose& ship, float& first) const {
        const auto t = flight::hull::strike(ship,beam(),travel());
        if (!t || *t>=first) return false;
        first = *t;
        return true;
    }

    float FadeOpacity() const {
        constexpr float fadeDistance = 40.0f;
        const float t = std::min(rangeRemaining / fadeDistance, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }
    void Draw(flight::View view,Color weapon=BLANK) const;
    bool IsOffScreen() const;

private:
    float rangeRemaining;
};
