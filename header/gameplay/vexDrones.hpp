#pragma once
#include "playfield.hpp"
#include <array>

class Laser;
struct Enemy;

namespace campaign::vex {
inline constexpr int droneCount=2;
inline constexpr float radius=13.f, weldDuration=.48f;

struct Drone {
    Vector2 position{}, direction{0,-1};
    int hp=0, cargo=0;
    float weld=0, flash=0;
};

struct Salvage {
    std::array<Drone,droneCount> drones{};
    int lost=0, scrapUsed=0;
    float repaired=0, elapsed=0;
    bool deployed=false, guardsDown=false;
};

const Salvage& status();
void reset();
void launch(::Enemy& captain);
void update(float dt);
bool hitDrone(const Laser& laser,float first);
bool touchesDrone(Vector2 centre,float range);
void blastDrones(Vector2 centre,float range,float damage);
void draw(flight::View view);
}
