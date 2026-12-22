#pragma once

#include "../../tools/cosmox/designs.hpp"

// The current pilot's equipped designs. Renderers only read this in memory.
// The standalone workshop keeps its own profile and never reaches this state.
namespace arcadeCosmox {
inline cosmox::Profile stock() {
    cosmox::Profile p;
    for (int i=0;i<cosmox::shipCount;++i) p.designs[i].paint=cosmox::factoryPaint(i);
    return p;
}
inline cosmox::Profile profile=stock();
bool commit(const cosmox::Profile& next);

inline const cosmox::Paint* equipped(int ship) {
    if (ship<0 || ship>=cosmox::shipCount || profile.equipped[ship]<0) return nullptr;
    return &profile.designs[ship].paint;
}

inline const std::string& nickname(int ship) {
    static const std::string empty;
    return ship>=0 && ship<cosmox::shipCount ? profile.designs[ship].name : empty;
}
}
