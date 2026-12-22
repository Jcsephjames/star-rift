#include "waveBackground.hpp"
#include "moonOrbit.hpp"
#include <cassert>
#include <cstdio>

static void checkMoons() {
    using waveSky::World;
    assert(moonOrbit::at(World::Earth,10).count==0);
    assert(moonOrbit::at(World::Ice,10).count==0);
    unsigned inFront=0, behind=0;
    for (World world:{World::Giant,World::Volcanic}) {
        const float radius=world==World::Giant ? 264.f : 315.f;
        for (int frame=0;frame<60*35;++frame) {
            const auto group=moonOrbit::at(world,frame/60.f);
            assert(group.count==(world==World::Giant ? 2 : 1));
            for (int i=0;i<group.count;++i) {
                const auto& m=group.moons[i];
                const auto& path=moonOrbit::paths[m.art];
                assert(path.host==world);
                if (i) assert(group.moons[i-1].depth<=m.depth);
                const float r2=m.x*m.x+m.y*m.y+m.depth*m.depth;
                assert(std::abs(std::sqrt(r2)-path.radius)<.01f);
                // Every satellite crosses the face and slips completely out of sight.
                if (std::hypot(m.x,m.y)+path.diameter/2<radius)
                    (m.depth>0 ? inFront : behind)|=1u<<m.art;
            }
        }
    }
    assert(inFront==7 && behind==7);
}

int main() {
    using namespace waveSky;
    checkMoons();
    constexpr auto foundry = static_cast<ShipAllegiance>(1);
    constexpr auto outcasts = static_cast<ShipAllegiance>(2);
    Sequence sky;
    unsigned seventhScenes = 0, firstPairs = 0;
    for (unsigned seed = 0; seed < 128; ++seed) {
        sky.start(true,seed*31013u);
        assert(sky.active() && sky.scene()==Scene::Orbit && sky.seconds==0);
        assert(sky.battles==0 && sky.rivalPasses()==0 && !sky.wreck.active());
        const auto openingWorld=sky.orbit.world();
        const auto openingCourse=sky.orbit.course();
        firstPairs |= 1u << (unsigned(openingWorld)*4+unsigned(openingCourse));
        unsigned worlds=1u<<unsigned(openingWorld), courses=1u<<unsigned(openingCourse);
        int visits=1;
        sky.update(1,15.f,foundry);
        sky.update(2,0,foundry);
        assert(sky.scene()==Scene::Convoy && sky.departure==0 && sky.orbitSeconds==15);
        sky.update(2,9.75f,foundry);
        assert(sky.departure==9.75f && sky.orbitSeconds==24.75f);
        assert(sky.orbit.world()==openingWorld && sky.orbit.course()==openingCourse);
        sky.update(2,.25f,foundry);
        assert(sky.orbitSeconds==0 && sky.departure==0);
        sky.update(3,15,foundry);
        assert(sky.scene()==Scene::Patrol && sky.orbitSeconds==0);
        sky.defeatCarrier(foundry);
        assert(!sky.wreck.active());

        int battles = 0, passes = 0;
        ShipAllegiance lastDefeated{};
        for (int wave=4;wave<=300;++wave) {
            // Test both a returning rival and a faction switch at the handoff.
            const auto rival = (wave-1)/(2*RIFT_FINALE_WAVE) % 2 ? outcasts : foundry;
            const auto prev = sky.scene();
            const float orbit = sky.orbitSeconds;
            const auto oldWorld=sky.orbit.world();
            const auto oldCourse=sky.orbit.course();
            sky.update(wave,0,rival);
            assert(sky.scene()!=prev && sky.seconds==0 && sky.orbitSeconds==orbit);
            if (sky.scene()==Scene::Orbit) {
                assert(sky.orbit.world()!=oldWorld && sky.orbit.course()!=oldCourse);
                worlds |= 1u<<unsigned(sky.orbit.world());
                courses |= 1u<<unsigned(sky.orbit.course());
                if (++visits%4==0) {
                    assert(worlds==15 && courses==15);
                    worlds=courses=0;
                }
            } else {
                assert(sky.orbit.world()==oldWorld && sky.orbit.course()==oldCourse);
            }
            assert(sky.rival==rival && sky.battles==battles && sky.rivalPasses()==passes);
            if (wave==7) seventhScenes |= 1u << unsigned(sky.scene());
            const bool finale = GetRiftCycleWave(wave)==RIFT_FINALE_WAVE;
            const bool aftermath = GetRiftCycleWave(wave)==1;
            const bool duel = wave>=6 && wave%3==0 && !finale && !aftermath;
            assert((sky.scene()==Scene::Battle)==duel);
            assert((sky.scene()==Scene::Flagship)==finale);
            assert((sky.scene()==Scene::Aftermath)==aftermath);
            sky.update(wave,15,rival);
            if (duel) { ++battles; ++passes; }
            if (finale) {
                // The wave timer and boss arrival alone must never trigger the blast.
                sky.update(wave,65,rival);
                assert(!sky.wreck.active());
                sky.defeatCarrier(rival);
                lastDefeated=rival;
                passes=0;
                assert(sky.wreck.active() && sky.wreck.age==0 && sky.wreck.carrierTime==80);
                sky.update(wave,.25f,rival);
                sky.defeatCarrier(outcasts);
                assert(sky.wreck.age==.25f && sky.wreck.faction==rival);
            }
            if (aftermath) {
                assert(sky.wreck.active() && sky.wreck.faction==lastDefeated);
                assert(sky.wreck.age==15.25f && sky.wreck.carrierTime==80);
            }
            if (GetRiftCycleWave(wave)==2) assert(!sky.wreck.active());
        }
        assert(sky.wreck.active());
        sky.start(false,seed);
        sky.update(20,7,foundry);
        sky.defeatCarrier(foundry);
        assert(!sky.active() && sky.seconds==0 && sky.battles==0 && !sky.wreck.active());
    }
    assert(seventhScenes==3u && firstPairs==0xffffu);
    std::puts("Moon orbits, planet and route shuffles, departures, battles, flagship breakups and survival passed");
}
