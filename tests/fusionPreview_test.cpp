// Preview controls and timing only. No window, textures or model loading.
#include "../tools/fusion/studio.hpp"
#include <cassert>
#include <cmath>

int main() {
    using namespace fusion;
    constexpr int hulls = int(mounts.size()), count = int(recipes.size());
    static_assert(hulls == 14 && count == 7);
    Preview p;
    assert(p.hull == 0 && p.view == View::Pair && p.usedSlots() == 2);
    p.select(-1);
    assert(p.recipe == count-1);
    p.select(p.recipe+1);
    assert(p.recipe == 0);
    p.switchHull(-1);
    assert(p.hull == hulls-1);
    p.switchHull(1);

    // Use the same entry points as the arrow keys for every ship and pairing.
    for (int h=0; h<hulls; ++h) {
        for (int r=0; r<count; ++r) {
            p.select(r);
            assert(p.hull == h && p.recipe == r);
            p.inspect(View::Stock);
            assert(p.usedSlots() == 0 && !p.animating);
            p.inspect(View::Pair);
            assert(p.usedSlots() == 2 && p.assembly() == 0);
            p.play();
            assert(p.animating && !p.tour && p.usedSlots() == 2);
            p.tick(Preview::fireAt*.5f);
            assert(p.assembly() > 0 && p.assembly() < 1 && p.effectAge() < 0);
            p.tick(Preview::fireAt*.5f);
            assert(p.assembly() == 1 && p.usedSlots() == 1 && p.effectAge() == 0);
            p.tick(3);
            assert(!p.animating && p.view == View::Fused && p.effectAge() < 0);
        }
        p.switchHull(1);
        assert(p.hull == (h+1)%hulls && p.recipe == count-1);
        assert(p.view == View::Fused && p.usedSlots() == 1);
    }

    p.inspect(View::Pair);
    p.play(false, true);
    assert(p.effectAge() == 0 && p.usedSlots() == 1 && !p.tour);
    p.tick(.25f);
    assert(std::abs(p.effectAge()-.25f) < .0001f);

    // Tour wraps the last recipe to the first and preserves fractional time.
    p.play(true);
    p.tick(Preview::cycle+.125f);
    assert(p.tour && p.animating && p.recipe == 0 && p.elapsed == .125f);
    for (int r=1; r<count; ++r) {
        p.tick(Preview::cycle);
        assert(p.recipe == r && p.hull == 0 && p.tour && p.animating);
    }
    p.inspect(View::Fused);
    p.tick(Preview::cycle);
    assert(!p.tour && !p.animating && p.recipe == count-1 && p.usedSlots() == 1);
}
