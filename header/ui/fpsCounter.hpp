#pragma once
#include "arcadeText.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

// Count the intervals between actual frames, including presentation and the
// frame limiter. Simulation time can be clamped, subdivided or paused.
class FpsCounter {
    double start = -1;
    int frames = 0;
    int rate = -1;
    char label[16] = "-- FPS";
    int fontSize = 0, textWidth = 0;

public:
    void reset() {
        start = -1;
    }

    int sample(double now) {
        if (start < 0 || now < start) {
            start = now;
            frames = 0;
            rate = -1;
            return rate;
        }
        ++frames;
        const double seconds = now - start;
        if (seconds >= .5) {
            rate = int(std::round(frames / seconds));
            start = now;
            frames = 0;
        }
        return rate;
    }

    void draw(int right, int top, float scale) {
        const int previous = rate;
        const int fps = sample(GetTime());
        const int size = std::max(12, int(std::round(21*scale)));
        if (previous != fps || fontSize != size) {
            if (fps < 0) std::snprintf(label, sizeof(label), "-- FPS");
            else std::snprintf(label, sizeof(label), "%d FPS", fps);
            fontSize = size;
            textWidth = ArcadeWidth(label, size);
        }
        const int width = std::max(int(108*scale), textWidth + size);
        const int height = size + 2*(size/4);
        DrawRectangle(right-width, top, width, height, {6,13,27,224});
        DrawArcadeText(label, right-(width+textWidth)/2, top+size/4, size, {128,242,205,255});
    }
};
