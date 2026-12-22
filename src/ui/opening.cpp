#include "opening.hpp"
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {
// Positions on the game's 1440 x 810 menu canvas, measured from the first line.
struct Line { int offset; const char* text; };
constexpr Line lines[] = {
    {0, "Three hundred years ago, the sky tore open."},
    {146, "We called it the Fracture."},
    {306, "Worlds vanished. Civilisations fell."},
    {365, "Those who survived learned to live among the remains."},
    {530, "Then we discovered what lay beyond the tears."},
    {676, "A material called the Aether."},
    {854, "Some sought to share it."},
    {1000, "Others sought to control it."}
};
constexpr float speed = 68;
constexpr float titleStart = 22.5f;
constexpr float end = 28.5f;

float ease(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t*t*(3-2*t);
}

void sky(float t) {
    DrawRectangle(0, 0, 1440, 810, {4, 5, 14, 255});
    DrawCircleGradient(720, 930, 800, {60, 28, 100, 180}, {22, 12, 61, 0});
    // Local deterministic stars keep the intro independent of gameplay randomness.
    uint32_t seed = 317;
    auto random = [&]() {
        seed = seed * 1664525u + 1013904223u;
        return float(seed >> 8) / 16777216.f;
    };
    for (int i = 0; i < 390; ++i) {
        const float x = random()*1440, y = random()*810;
        const float depth = random();
        const int size = depth > .95f ? 3 : (depth > .65f ? 2 : 1);
        const int row = int(std::fmod(y + (1 + depth*depth*6)*t, 810.f));
        const float light = .25f + .49f*depth + .16f*std::sin(t + x);
        const Color tint = i%4 ? Color{206,221,255,255} : Color{196,151,255,255};
        DrawRectangle(int(x), row, size, size, Fade(tint, light));
    }
}

// Hand-lettered five-by-seven glyphs. Each row is a five-bit mask.
constexpr int words[2][4][7] = {
    {{30,27,27,30,28,30,27}, {31,14,14,14,14,14,31},
     {31,24,24,30,24,24,24}, {31,31,14,14,14,14,14}},
    {{17,17,17,21,21,31,10}, {14,27,27,31,27,27,27},
     {30,27,27,30,28,30,27}, {15,24,24,14,3,3,30}}
};
}

void DrawRiftTitle(int centreX, int centreY, int pixel, float opacity) {
    for (int w=0; w<2; ++w) {
        for (int letter=0; letter<4; ++letter) {
            for (int row=0; row<7; ++row) {
                int x = centreX - 12*pixel + letter*6*pixel + (6-row)*pixel/5;
                const int y = centreY + (w*9+row-8)*pixel;
                for (int col=0; col<5; ++col)
                    if (words[w][letter][row] & (16 >> col))
                        DrawRectangle(x+col*pixel, y, pixel, pixel, Fade({255,244,217,255}, opacity));
            }
        }
    }
    const Color seam = Fade({188,132,255,255}, opacity);
    DrawRectangle(centreX-12*pixel, centreY-1, 24*pixel, 3, seam);
    for (int i=-5; i<=5; ++i) {
        int width = (6-std::abs(i))*pixel/5;
        DrawRectangle(centreX-width+i*pixel/5, centreY+i*pixel/4, 2*width, pixel/4+1, seam);
    }
}

bool Opening::DrawFrame(float dt) {
    time += std::clamp(dt, 0.f, .1f);
    sky(time);
    for (const auto& line : lines) {
        const float y = 710 + line.offset - time*speed;
        const float alpha = ease((750-y)/125)*ease((y-65)/150);
        if (alpha <= 0) continue;
        const Color ink = line.offset == 676 ? Color{210,173,255,255} : Color{248,241,222,255};
        DrawArcadeText(line.text, 720-ArcadeWidth(line.text, 39)/2, int(y), 39, Fade(ink, alpha));
    }
    if (time > titleStart)
        DrawRiftTitle(720, 405, 19, ease((time-titleStart)/1.4f));
    const char* skip = ArcadePad() >= 0 ? PAD_SOUTH_TEXT "  /  SKIP" : "ENTER  /  SKIP";
    DrawArcadeText(skip, 1400-ArcadeWidth(skip, 16), 765, 16, Fade({182,185,210,255}, .7f*ease((6-time)/2)));
    DrawRectangle(0, 0, 1440, 810, Fade(BLACK, ease(time-end+1)));
    return time >= end || ConfirmPressed() || BackPressed() || IsKeyPressed(KEY_SPACE)
        || PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
