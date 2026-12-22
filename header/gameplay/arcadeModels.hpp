#pragma once
#include "arcadeMotion.hpp"

class FlightDeck;
struct Enemy;
namespace arcade3d {
// Keep the arena's 2D camera (including shake and the Vita zoom) around a
// depth-tested pass. World X/Z project to screen X/Y. Positive Y is up.
class Overhead {
    Matrix previous;
public:
    explicit Overhead(float layer=0);
    ~Overhead();
    Overhead(const Overhead&)=delete;
    Overhead& operator=(const Overhead&)=delete;
};

bool enabled();
// FlightDeck owns the meshes and textures. This renderer only borrows them.
void prepare(FlightDeck& deck);
void unload();
Vector3 mountPoint(int shipId, Vector2 spritePoint, float glbY);
bool recordTrail(int id,const flight::hull::Pose& body,Attitude& attitude,float dt,
                 bool wraps,const flight::Roll& roll={},bool flip=false);

bool drawPlayer(const flight::hull::Pose& body, const Attitude& attitude,
                const flight::Roll& roll, Color tint, bool hazard);
bool drawEnemy(const Enemy& enemy, const flight::hull::Pose& body);
bool drawEscort(int shipId, const flight::hull::Pose& body, const Attitude& attitude,
                float health, float flash, Color tint);

void breakApart(int shipId, const flight::hull::Pose& body, Vector2 velocity);
void resetDebris();
void updateDebris(float dt);
void drawDebris();
bool drawWreck(int id, const flight::hull::Pose& body, float age, float alpha);
bool drawFinale(int id, Vector2 centre, float size, float angle, float age, float fade, bool exposed);
}
