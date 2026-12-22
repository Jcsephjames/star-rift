#include "campaignFlight.hpp"
#include "playfield.hpp"
#include <cassert>
#include <cmath>

static void check(Vector2 actual, Vector2 expected) {
    assert(std::abs(actual.x - expected.x) < .001f);
    assert(std::abs(actual.y - expected.y) < .001f);
}

namespace sectorView = campaign::flightView;

int main() {
    static_assert(gameWidth == 1920 && gameHeight == 1080);
    static_assert(campaign::worldWidth == 3800 && campaign::worldHeight == 2600);
    static_assert(uiWidth == 1440 && uiHeight == 810);
    // Shot lifetime and spawn positions still use the complete map.
    constexpr auto view = flight::arena;
    for (float x : {0.f, 10.f, 960.f, 1910.f, 1920.f}) {
        for (float y : {0.f, 15.f, 540.f, 1070.f, 1080.f}) {
            const Vector2 p{x,y};
            assert(view.visible(p,0));
            check(GetWorldToScreen2D(p,view.camera()), p);
        }
    }
    assert(!view.visible({-48,540}, 30));
    assert(!view.visible({1968,540}, 30));
    assert(!view.visible({1931,540}, 10));

#ifdef STAR_RIFT_VITA
    const auto centre = flight::arcadeView({960,540});
    check({centre.width(),centre.height()}, {1600,900});
    check(centre.origin, {160,90});
    check(GetWorldToScreen2D({960,540},centre.camera()), {960,540});
    check(GetWorldToScreen2D({1060,640},centre.camera()), {1080,660});
    check(GetWorldToScreen2D({960,540},flight::arcadeView({960,540},{7,-5}).camera()), {953,545});

    // Each axis stops independently. Crossing the map jumps the view to
    // the opposite end without ever showing space beyond the arena.
    check(flight::arcadeView({0,540}).origin, {0,90});
    check(flight::arcadeView({1920,540}).origin, {320,90});
    check(flight::arcadeView({960,0}).origin, {160,0});
    check(flight::arcadeView({960,1080}).origin, {160,180});
    for (float x : {0.f, 800.f, 801.f, 1119.f, 1120.f, 1920.f})
        for (float y : {0.f, 450.f, 451.f, 629.f, 630.f, 1080.f})
            for (float kick : {-flight::maxHitShake, 0.f, flight::maxHitShake}) {
                const auto v = flight::arcadeView({x,y},{kick,kick});
                assert(v.origin.x >= 0 && v.origin.x + v.width() <= gameWidth);
                assert(v.origin.y >= 0 && v.origin.y + v.height() <= gameHeight);
                if (x <= 800) assert(v.origin.x == 0);
                if (x >= 1120) assert(v.origin.x == 320);
                if (y <= 450) assert(v.origin.y == 0);
                if (y >= 630) assert(v.origin.y == 180);
            }
    const Vector2 shot{1880,1050};
    assert(!centre.visible(shot,10) && flight::arena.visible(shot,10));
    assert(flight::arcadeView({1800,1040}).visible(shot,10));
    check(GetWorldToScreen2D({1920,1080},flight::arcadeView({1800,1040}).camera()), {1920,1080});
    check({sectorView::width,sectorView::height}, {1600,900});
#else
    check(flight::arcadeView({1910,1070}).origin, {0,0});
    check(GetWorldToScreen2D({10,15},flight::arcadeView({10,15},{7,-5}).camera()), {3,20});
    check({sectorView::width,sectorView::height}, {1920,1080});
#endif
    auto sector = [](Vector2 ship, Vector2 expectedHud) {
        const auto origin = sectorView::sectorOrigin(ship,campaign::worldWidth,campaign::worldHeight);
        const flight::View view{origin,sectorView::zoom};
        check(sectorView::hudPoint(Vector2Subtract(ship,origin)), expectedHud);
        check(GetWorldToScreen2D(ship,view.camera()), Vector2Scale(expectedHud, uiScale));
    };
    sector({1900,1300}, {720,405});
    sector({0,0}, {75,185});
    sector({3800,2600}, {1365,685});
}
