#pragma once
#include "riftWaves.hpp"
#include <array>
#include <cstdint>
#include <utility>

enum class ShipAllegiance;
struct Vector2;
struct Color;
namespace carrierWreck { struct Atlas; }

namespace waveSky {
enum class Scene { Orbit, Convoy, Patrol, Battle, Flagship, Aftermath };
inline constexpr float departureSeconds = 10.f;
inline constexpr float wreckSeconds = 23.f;

enum class World { Earth, Giant, Ice, Volcanic };
enum class Course { East, West, Rising, Falling };

// Shuffle the routes separately so a familiar world can return from a new
// direction. Neither draw calls nor planet selection consume combat randomness.
struct Orbits {
    std::array<World,4> worlds{World::Earth,World::Giant,World::Ice,World::Volcanic};
    std::array<Course,4> courses{Course::East,Course::West,Course::Rising,Course::Falling};
    std::uint32_t state = 0;
    int index = 0;
    World world() const { return worlds[index]; }
    Course course() const { return courses[index]; }

    template<class T> void shuffle(std::array<T,4>& order,bool first) {
        const auto previous=order.back();
        for (unsigned i=4;i>1;--i) {
            state=state*1664525u+1013904223u;
            std::swap(order[i-1],order[(state>>8)%i]);
        }
        if (!first && order.front()==previous) std::swap(order[0],order[1]);
    }
    void start(std::uint32_t seed) {
        state=seed;
        shuffle(worlds,true);
        shuffle(courses,true);
    }
    void next() {
        if (++index<4) return;
        index=0;
        shuffle(worlds,false);
        shuffle(courses,false);
    }
};

struct Wreck {
    ShipAllegiance faction{};
    float carrierTime = 0, age = -1;
    bool active() const { return age >= 0 && age < wreckSeconds; }
};

// Advance during active flight only. The planet keeps turning during a handoff,
// while each formation gets a local clock and flies completely out of view.
struct Sequence {
    int wave = 0, battles = 0;
    float seconds = 0, orbitSeconds = 0, departure = 0;
    std::uint32_t seed = 0;
    ShipAllegiance rival{};
    std::array<int,3> rivalBattles{};
    Wreck wreck{};
    Orbits orbit{};

    bool active() const { return wave != 0; }
    Scene scene() const {
        if (GetRiftCycleWave(wave)==RIFT_FINALE_WAVE) return Scene::Flagship;
        if (wave>1 && GetRiftCycleWave(wave)==1) return Scene::Aftermath;
        if (wave < 6) {
            if (wave == 3) return Scene::Patrol;
            return wave % 2 ? Scene::Orbit : Scene::Convoy;
        }
        if (wave % 3 == 0) return Scene::Battle;
        // Between engagements, shuffle the two quieter scenes as a pair.
        const bool planetFirst = (seed >> 31) != 0;
        return (wave % 3 == 1) == planetFirst ? Scene::Orbit : Scene::Convoy;
    }
    void defeatCarrier(ShipAllegiance defeated) {
        if (!active() || scene()!=Scene::Flagship || wreck.active()) return;
        // The rival can be rerolled before the next draw, even on the same tick.
        wreck = {defeated,seconds,0};
        const auto i = static_cast<unsigned>(defeated);
        if (i < rivalBattles.size()) rivalBattles[i] = 0;
    }
    int rivalPasses() const {
        const auto i = static_cast<unsigned>(rival);
        return i < rivalBattles.size() ? rivalBattles[i] : 0;
    }
    void start(bool enabled, std::uint32_t visualSeed) {
        *this = {};
        if (enabled) wave = 1;
        seed = visualSeed;
        orbit.start(visualSeed);
    }
    void update(int nextWave, float dt, ShipAllegiance opponent) {
        if (!active()) return;
        if (wave != nextWave) {
            if (scene() == Scene::Battle) {
                ++battles;
                // Credit the fleet that actually fought, even if a flagship
                // defeat has already changed the rival for the next wave.
                const auto i = static_cast<unsigned>(rival);
                if (i < rivalBattles.size()) ++rivalBattles[i];
                seed = seed*1664525u + 1013904223u;
            }
            wave = nextWave;
            seconds = 0;
            if (scene()==Scene::Orbit) orbit.next();
        }
        rival = opponent;
        seconds += dt;
        if (wreck.active()) wreck.age += dt;
        if (scene()==Scene::Orbit) {
            orbitSeconds += dt;
            departure = 0;
        } else if (orbitSeconds > 0) {
            orbitSeconds += dt;
            departure += dt;
            if (departure >= departureSeconds) orbitSeconds = departure = 0;
        }
    }
};

void load();
void unload();
// Shared by the carrier wreck and the close-up of its flagship.
void halo(Vector2 p, float width, float height, Color tint);
void detonation(Vector2 p, float age, float radius, float phase);
const carrierWreck::Atlas& wreckAtlas(ShipAllegiance side);
void draw(const Sequence& sky, ShipAllegiance pilot);
}
