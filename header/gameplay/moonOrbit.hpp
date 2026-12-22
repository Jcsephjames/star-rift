#pragma once
#include "waveBackground.hpp"
#include <array>
#include <cmath>
#include <iterator>

namespace moonOrbit {
using waveSky::World;

struct Path {
    World host;
    float diameter, radius, tilt, opening, speed, phase;
};

// In moonArt palette order. The outer moon takes longer to circle the giant.
// Tilt and phase are radians, speed is radians per second.
inline constexpr Path paths[]={
    {World::Giant,    84, 568, -.15f, .24f, .275f,  .05f},
    {World::Giant,    54, 690, -.51f, .28f, .205f, -1.55f},
    {World::Volcanic, 76, 445,  .36f, .39f, .315f, -1.2f}
};

struct Moon {
    int art;
    float x, y, depth;
};
struct Group {
    std::array<Moon,std::size(paths)> moons{};
    int count=0;
};

// Project tilted circles into the same view as the planet. Positive depth
// is towards the player. At the two layer changes the moon is clear of the rings.
inline Group at(World world,float seconds) {
    Group group;
    for (int i=0;i<int(std::size(paths));++i) {
        const Path& path=paths[i];
        if (path.host!=world) continue;
        const float phase=seconds*path.speed+path.phase;
        const float u=path.radius*std::cos(phase), v=path.radius*std::sin(phase);
        const float c=std::cos(path.tilt), s=std::sin(path.tilt);
        group.moons[group.count++]={i, c*u-s*v*path.opening, s*u+c*v*path.opening,
                                   v*std::sqrt(1-path.opening*path.opening)};
    }
    if (group.count==2 && group.moons[0].depth>group.moons[1].depth)
        std::swap(group.moons[0],group.moons[1]);
    return group;
}
} // namespace moonOrbit
