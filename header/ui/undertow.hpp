#pragma once
#include <raylib.h>

namespace campaign {

class Undertow {
public:
    void load();
    void unload();
    void drawZombie(Vector2 pos, Vector2 facing, bool skull, float time) const;
    void drawVolatile(Vector2 pos, float fuse, float time) const;

private:
    Texture2D atlas{}, crewman{}, skullHusk{};
};

} // namespace campaign
