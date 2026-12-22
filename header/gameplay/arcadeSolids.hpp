#pragma once
#include "playfield.hpp"
#include <raymath.h>

namespace arcade3d {
// Small machined parts in local X/Y/Z. Give them the same placement matrix
// to turn and tilt an entire assembly under the arena's fixed sunlight.
struct Solid {
    Matrix transform;
    float opacity=1;
    void plate(Vector3 centre, float width, float height, float length, float chamfer, Color paint) const;
    // Counterclockwise outline, with every edge visible from the first vertex.
    void fragment(Vector3 centre, const Vector2* outline, int count, float thickness, Color paint) const;
    void disc(Vector3 centre, float radius, float height, int sides, Color paint) const;
    void light(Vector3 centre, float width, float height, float length, Color color) const;
};

// Pickup attraction already crosses arena boundaries. A drifting drop may
// have passed the edge, so normalise its draw position before copying it.
template<class Emit>
void pickupCopies(Vector2 p, float radius, Emit emit) {
    p.x=Wrap(p.x,0,gameWidth);
    if (yWrapping) p.y=Wrap(p.y,0,gameHeight);
    emit(p);
    const float dx=p.x<radius ? gameWidth : p.x>gameWidth-radius ? -gameWidth : 0;
    const float dy=!yWrapping ? 0 : p.y<radius ? gameHeight : p.y>gameHeight-radius ? -gameHeight : 0;
    if (dx) emit(Vector2{p.x+dx,p.y});
    if (dy) emit(Vector2{p.x,p.y+dy});
    if (dx && dy) emit(Vector2{p.x+dx,p.y+dy});
}
}
