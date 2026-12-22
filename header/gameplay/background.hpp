#ifndef BACKGROUND_HPP
#define BACKGROUND_HPP

#include "raylib.h"
#include <vector>

void LoadStarTexture();
void UnloadStarTexture();

struct Star {
    float x, y;
    float speed;
    float size;
};

class Stars {
private:
    std::vector<Star> stars;
    const int starCount = 320;

public:
    Stars();
    void Update(float deltaTime, Vector2 cameraDelta = {});
    void Draw(float waveTime = -1.f) const;
};

#endif
