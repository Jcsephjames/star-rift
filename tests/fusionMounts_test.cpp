#include "fusionMounts.hpp"
#include <cassert>
#include <string_view>

int main() {
    using namespace fusion;
    // The first fourteen entries of the flight-deck model registry are playable.
    constexpr std::string_view assets[]{
        "cinder-kestrel", "boiler-lance", "soot-moth", "cinder-hauler",
        "star-fighter", "quick-draft", "black-draft", "rivet-sickle",
        "iron-caravan", "shrike", "magpie", "jackdaw", "rook", "lifeline"
    };
    static_assert(mounts.size() == std::size(assets));
    static_assert(&mountsFor(-1) == &mounts.front());
    static_assert(&mountsFor(int(mounts.size())) == &mounts.front());
    for (int id = 0; id < int(mounts.size()); ++id) {
        const auto& m = mountsFor(id);
        assert(assets[id] == m.asset && m.name[0]);
        assert(m.singleEngine() == (id == 6 || id == 7 || id == 13));
        for (int side : {-1, 1}) {
            const auto wing = m.wingFor(side);
            const auto engine = m.engineFor(side);
            assert(side * wing.x > 0 && side * wing.x <= m.span);
            assert(wing.y > 0 && m.nose.z < wing.z && wing.z < engine.z);
            assert(m.nose.z < m.deck.z && m.deck.z < engine.z);
            assert(m.singleEngine() || side * engine.x > 0);
        }
    }
    // The Sickle's single engine sits off centre, and Caravan's pair is staggered.
    static_assert(mountsFor(7).engineFor(-1).x == .73f);
    static_assert(mountsFor(8).engineFor(-1).x == -1.05f);
    static_assert(mountsFor(8).engineFor(1).x == .75f);
}
