#pragma once
#include <raylib.h>

class Opening {
public:
    // Returns true when the menu should take over on the next frame.
    bool DrawFrame(float dt);
private:
    float time = 0;
};

void DrawRiftTitle(int centreX, int centreY, int pixel, float opacity);
