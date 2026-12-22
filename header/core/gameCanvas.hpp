#pragma once
#include "globals.hpp"
#ifdef STAR_RIFT_VITA
#include <rlgl.h>
#endif

// Preserve game coordinates and 3D camera aspect while limiting Vita fill rate.
namespace gameCanvas {
#ifdef STAR_RIFT_VITA
inline constexpr int divisor = 2;
#else
inline constexpr int divisor = 1;
#endif
inline constexpr int width = screenWidth/divisor, height = screenHeight/divisor;
inline void begin(RenderTexture2D target) {
    BeginTextureMode(target);
#ifdef STAR_RIFT_VITA
    // Set the projection, so BeginMode2D can still replace the modelview matrix.
    rlMatrixMode(RL_PROJECTION);
    rlLoadIdentity();
    rlOrtho(0, screenWidth, screenHeight, 0, 0, 1);
    rlMatrixMode(RL_MODELVIEW);
#endif
}
}
