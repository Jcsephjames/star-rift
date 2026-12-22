#pragma once
#include "shipCollision.hpp"

namespace campaign::etherZombie {
inline constexpr int contactDamage = 6;
inline constexpr float contactInterval = 1.25f;
inline float speed(float elapsed) { return 90.f + std::min(1.f,elapsed/85)*18; }

// Solid sprite regions sampled from alpha on a 19 by 48 grid.
// The skull husk's fading mist below the cloth is decorative.
inline constexpr flight::art::Block crewmanBlocks[] = {
    {3,1,2,1}, {14,1,2,1}, {3,2,4,1}, {12,2,4,1}, {2,3,4,1},
    {13,3,4,1}, {3,4,5,1}, {11,4,5,1}, {3,5,4,1}, {12,5,4,1},
    {3,6,3,2}, {13,6,3,2}, {2,8,4,4}, {13,8,4,5}, {1,12,5,4},
    {13,13,5,3}, {7,15,5,1}, {1,16,4,1}, {6,16,11,1}, {1,17,17,8},
    {2,25,15,3}, {3,28,13,1}, {4,29,12,1}, {4,30,11,1}, {3,31,12,5},
    {4,36,11,1}, {4,37,5,1}, {10,37,4,2}, {5,38,4,1}, {5,39,9,1},
    {5,40,4,2}, {10,40,4,3}, {6,42,3,5}, {10,43,3,4}, {7,47,1,1},
    {11,47,1,1},
};
inline constexpr flight::art::Hull crewmanHull{19,48,crewmanBlocks,std::size(crewmanBlocks)};
inline constexpr flight::hull::Layout crewmanLayout{crewmanHull,{},0};

inline constexpr flight::art::Block skullBlocks[] = {
    {3,2,2,1}, {14,2,2,1}, {2,3,3,1}, {6,3,1,1}, {12,3,1,1},
    {14,3,3,1}, {1,4,5,1}, {13,4,5,1}, {2,5,4,1}, {7,5,1,1},
    {11,5,1,1}, {13,5,4,1}, {3,6,5,1}, {11,6,5,1}, {3,7,3,1},
    {13,7,3,1}, {3,8,2,2}, {14,8,2,2}, {3,10,1,1}, {15,10,1,1},
    {2,11,2,2}, {15,11,2,2}, {2,13,3,1}, {14,13,3,1}, {2,14,2,5},
    {15,14,2,5}, {9,16,1,1}, {7,17,5,2}, {2,19,3,2}, {6,19,7,2},
    {14,19,3,2}, {2,21,15,3}, {1,24,17,1}, {1,25,16,1}, {2,26,15,2},
    {3,28,13,1}, {3,29,12,1}, {3,30,13,3}, {3,33,11,1}, {5,34,9,1},
    {4,35,10,1}, {5,36,8,1}, {6,37,6,1}, {6,38,5,1},
};
inline constexpr flight::art::Hull skullHull{19,48,skullBlocks,std::size(skullBlocks)};
inline constexpr flight::hull::Layout skullLayout{skullHull,{},0};

inline flight::hull::Pose pose(Vector2 position, Vector2 facing, bool skullHusk, float time) {
    const auto& layout = skullHusk ? skullLayout : crewmanLayout;
    const float scale = 1.f + .04f*std::sin(time*5.f);
    return {layout,scale,position,facing};
}
} // namespace campaign::etherZombie
