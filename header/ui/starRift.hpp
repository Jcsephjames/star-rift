#pragma once
#include <raylib.h>

namespace campaign {
struct Flight;

class StarRift {
public:
    void load();
    void unload();
    void drawTear(Vector2 centre, float t, float scale) const;
    void draw(Vector2 centre, const Flight& flight) const;
    void drawTransit(Vector2 centre, const Flight& flight) const;
private:
    Texture2D atlas{};
};
}
