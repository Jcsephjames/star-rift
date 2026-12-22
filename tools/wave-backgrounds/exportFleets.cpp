// From the project root, build and run this once after editing the hulls.
// c++ -O2 -std=c++17 tools/wave-backgrounds/exportFleets.cpp $(pkg-config --cflags --libs raylib) -o /tmp/exportFleets
#include "foundryArt.hpp"
#include "outcastArt.hpp"

static bool save(Image hull, const char* path) {
    if (!hull.data) return false;
    const bool ok = ExportImage(hull, path);
    UnloadImage(hull);
    return ok;
}

int main() {
    flyby::detail::Yard carrier{GenImageColor(416,169,BLANK)};
    flyby::detail::Yard escort{GenImageColor(116,51,BLANK)};
    carrier.carrier();
    escort.frigate();
    bool ok = save(carrier.art, "texture/backgrounds/relay-carrier.png");
    ok &= save(escort.art, "texture/backgrounds/relay-escort.png");
    ok &= save(foundryArt::carrier(), "texture/backgrounds/foundry-carrier.png");
    ok &= save(foundryArt::escort(), "texture/backgrounds/foundry-escort.png");
    ok &= save(outcastArt::carrier(), "texture/backgrounds/outcast-carrier.png");
    ok &= save(outcastArt::escort(), "texture/backgrounds/outcast-escort.png");
    return ok ? 0 : 1;
}
