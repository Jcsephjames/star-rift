#include "raylib.h"
#include "raymath.h"
#include "background.hpp"
#include "globals.hpp"

namespace {
Texture2D starTexture{};
constexpr int starRadius=32;
}

void LoadStarTexture()
{
    if (starTexture.id) return;
    // One point-sampled disc covers all three radii, including subpixel camera shake.
    constexpr int side=2*starRadius;
    Image disc=GenImageColor(side,side,BLANK);
    if (!disc.data) return;
    // Leave the two tangent rows clear to match DrawCircle at half resolution.
    for (int y=1; y<side-1; ++y) for (int x=0; x<side; ++x) {
        const float dx=x+.5f-starRadius, dy=y+.5f-starRadius;
        if (dx*dx+dy*dy<starRadius*starRadius) ImageDrawPixel(&disc,x,y,WHITE);
    }
    starTexture=LoadTextureFromImage(disc);
    UnloadImage(disc);
}

void UnloadStarTexture()
{
    if (starTexture.id) UnloadTexture(starTexture);
    starTexture={};
}

Stars::Stars()
{
    stars.resize(starCount);
    for (int i = 0; i < starCount; ++i) {
        stars[i].x = GetRandomValue(-5, gameWidth + 5);
        stars[i].y = GetRandomValue(0, gameHeight);
        stars[i].speed = GetRandomValue(200, 250) / 100.0f;
        stars[i].size = GetRandomValue(1, 3); // Size between 1 and 3
    }
}
void Stars::Update(float deltaTime, Vector2 cameraDelta)
{
    for (auto& star : stars) {
        star.y += star.speed * star.size * deltaTime;
        if (cameraDelta.x != 0 || cameraDelta.y != 0) {
            // Scroll nearer stars faster and keep their positions when turning back.
            const float parallax = .25f * star.size;
            star.x = Wrap(star.x - cameraDelta.x * parallax, 0, gameWidth);
            star.y = Wrap(star.y - cameraDelta.y * parallax, 0, gameHeight);
        } else if (star.y > gameHeight) {
            star.y = 0;
            star.x = GetRandomValue(0, gameWidth);
        }
    }
}
void Stars::Draw(float waveTime) const
{
    for (const auto& star : stars) {
        const int x=int(star.x), y=int(star.y);
        const bool distant = waveTime>=0;
        const float radius = distant ? star.size*.84f : star.size;
        const Color color = distant ? Fade({210,227,255,255},
            .45f+.15f*sinf(.91f*waveTime+.17f*star.x)+star.size*.061f) : WHITE;
        if (starTexture.id)
            DrawTextureEx(starTexture,{x-radius,y-radius},0,radius/starRadius,color);
        else DrawCircle(x,y,radius,color);
    }
}
