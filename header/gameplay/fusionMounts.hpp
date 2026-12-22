#pragma once
#include <array>
#include <algorithm>

namespace fusion {
// Flight-deck GLB coordinates: +Y up, -Z forward. Wing and deck are surface
// contacts. Engine is the nozzle exit, nose is the prow of the central hull.
struct Point {
    float x, y, z;
};

struct Mounts {
    const char* asset;
    const char* name;
    Point wing, engine, nose, deck;
    float span; // Half the tip-to-tip width.

    // Most hulls are symmetric. Keep exceptions with the model, not the gear.
    Point portWing{-wing.x, wing.y, wing.z};
    Point portEngine{-engine.x, engine.y, engine.z};
    constexpr Point wingFor(int side) const { return side < 0 ? portWing : wing; }
    constexpr Point engineFor(int side) const { return side < 0 ? portEngine : engine; }
    // Clear forward-swept tips and the gap between the Magpie's open jaws.
    constexpr Point bow() const { return {nose.x,nose.y,std::min(nose.z,-.84f*span)}; }
    constexpr bool singleEngine() const { return portEngine.x == engine.x; }
};

// Arcade ship ID order. Coordinates refer to assets/flight-deck/<asset>.glb.
inline constexpr std::array<Mounts, 14> mounts{{
    {"cinder-kestrel", "Cinder Kestrel",
     {1.94f,.77f,.28f}, {1.20f,.40f,1.63f}, {0,.58f,-2.625f}, {0,1.06f,.86f}, 3.45f},
    {"boiler-lance", "Boiler Lance",
     {1.35f,.80f,.02f}, {1.35f,.54f,2.85f}, {0,.62f,-3.50f}, {0,1.04f,2.14f}, 1.67f},
    {"soot-moth", "Soot Moth",
     {2.03f,2.18f,0}, {2.03f,1.11f,2.21f}, {0,.95f,-1.555f}, {0,1.75f,.77f}, 2.395f},
    {"cinder-hauler", "Cinder Hauler",
     {1.28f,1.97f,.07f}, {1.28f,.83f,2.31f}, {0,.78f,-3.18f}, {0,1.30f,1.84f}, 2.41f},
    {"star-fighter", "Star Fighter",
     {1.62f,.77f,.78f}, {.74f,.58f,2.78f}, {0,.36f,-3.292f}, {0,1.06f,1.06f}, 2.85f},
    {"quick-draft", "Dispatch",
     {1.06f,.76f,.63f}, {.52f,.50f,2.71f}, {0,.58f,-3.50f}, {0,1.06f,1.08f}, 1.62f},
    {"black-draft", "Black Draft",
     {1.06f,.57f,1.44f}, {0,.61f,2.995f}, {0,.62f,-3.54f}, {0,1.14f,.90f}, 1.57f},
    // The Sickle has one offset engine and a port blade in place of a wing.
    {"rivet-sickle", "Rivet Sickle",
     {1.65f,.67f,.94f}, {.73f,.54f,2.93f}, {.69f,.65f,-3.05f}, {.69f,1.20f,1.01f}, 2.58f,
     {-2.26f,1.03f,.91f}, {.73f,.54f,2.93f}},
    {"iron-caravan", "Iron Caravan",
     {1.12f,1.35f,-.03f}, {.75f,.55f,2.93f}, {-.55f,.74f,-2.66f}, {0,1.38f,1.13f}, 1.91f,
     {-1.12f,1.37f,-.03f}, {-1.05f,.55f,2.93f}},
    {"shrike", "Shrike",
     {1.43f,.74f,.51f}, {.52f,.54f,2.305f}, {0,.62f,-3.04f}, {0,.95f,.91f}, 3.08f},
    // The Magpie's open jaws extend ahead of the cab.
    {"magpie", "Magpie",
     {1.36f,1.46f,.56f}, {1.36f,.65f,3.035f}, {0,.61f,-.38f}, {0,1.62f,1.23f}, 2.96f},
    {"jackdaw", "Jackdaw",
     {2.05f,.78f,.38f}, {.72f,.56f,2.105f}, {0,.63f,-1.55f}, {0,1.02f,.92f}, 3.30f},
    // Each Rook pod carries two bells. Use the inner pair for equipment.
    {"rook", "Rook",
     {1.83f,1.525f,.39f}, {1.37f,.68f,2.805f}, {0,.79f,-3.10f}, {0,1.42f,.94f}, 2.85f},
    {"lifeline", "Lifeline",
     {2.13f,1.01f,.02f}, {0,.61f,2.29f}, {0,.65f,-2.25f}, {0,1.07f,.69f}, 2.89f},
}};

constexpr const Mounts& mountsFor(int shipId) {
    return mounts[shipId >= 0 && shipId < int(mounts.size()) ? shipId : 0];
}
} // namespace fusion
