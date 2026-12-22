#pragma once
#include <raylib.h>
#include <rlgl.h>

namespace flight {
// Emit a complete sprite inside an RL_QUADS batch using the two half-axes
// we already know from the simulation. UV order matches DrawTexturePro.
inline void quad(Vector2 centre, Vector2 right, Vector2 down, Color tint) {
    rlColor4ub(tint.r,tint.g,tint.b,tint.a);
    rlTexCoord2f(0,0);
    rlVertex2f(centre.x-right.x-down.x,centre.y-right.y-down.y);
    rlTexCoord2f(0,1);
    rlVertex2f(centre.x-right.x+down.x,centre.y-right.y+down.y);
    rlTexCoord2f(1,1);
    rlVertex2f(centre.x+right.x+down.x,centre.y+right.y+down.y);
    rlTexCoord2f(1,0);
    rlVertex2f(centre.x+right.x-down.x,centre.y+right.y-down.y);
}
}
