#include "orbitHud.hpp"
#include <cassert>
#include <cstdio>

using namespace campaign::orbit;

static void liveFighters() {
    // An unswept fighter is already visible. Its marker follows both ships
    // between sweeps, using the same fixed world axes as the scope.
    const Vector2 player{1100,1300};
    const Vector2 ship{1100+range/2,1300};
    const Contact first=fighterContact(player,ship);
    assert(first.inRange && first.point.x==hub.x+plotRadius/2 && first.point.y==hub.y);
    const Contact turned=fighterContact(player,{1100,1300-range/2});
    assert(turned.inRange && turned.point.x==hub.x && turned.point.y==hub.y-plotRadius/2);
    const Contact moved=fighterContact({ship.x,ship.y-range/2},ship);
    assert(moved.inRange && moved.point.x==hub.x && moved.point.y==hub.y+plotRadius/2);

    // Incoming waves stay on the rim until they cross the sweep boundary.
    const Contact incoming=fighterContact(player,{2300,2900});
    assert(!incoming.inRange && incoming.point.x==hub.x+42 && incoming.point.y==hub.y+56);
    assert(fighterContact(player,{1100+range,1300}).inRange);
    assert(!fighterContact(player,{1101+range,1300}).inRange);
    const Contact close=fighterContact(player,{1099,1300});
    assert(close.inRange && close.point.x==hub.x-16 && close.point.y==hub.y);
    const Contact overlap=fighterContact(player,player);
    assert(overlap.inRange && overlap.point.x==hub.x && overlap.point.y==hub.y);
}

int main() {
    liveFighters();
    const Radar radar;
    assert(radar.angle(0)==-90 && radar.angle(1.25f)==0 && radar.angle(5)==-90);
    // A stationary contact should refresh exactly once per revolution, even
    // when the beam lands precisely on the contact at a frame boundary.
    for (int hz : {30,60,120}) {
        int hits=0;
        for (int frame=1;frame<=10*hz;++frame) {
            const Sweep step(radar,float(frame-1)/hz,float(frame)/hz);
            if (step.crosses({400,0},{400,0})) ++hits;
        }
        assert(hits==2);
    }
    const Sweep north(radar,4.99f,5.01f);
    assert(north.crosses({0,-range},{0,-range}));
    assert(!north.crosses({0,-range-1},{0,-range-1}));
    assert(!north.crosses({0,200},{0,200})); // opposite ray
    assert(north.crosses({-10,-100},{10,-100})); // contact overtaking the beam
    assert(!north.crosses({20,-100},{10,-100}));
    const Echo echo{{100,200},2};
    assert(radar.strength({},0)==0 && radar.strength(echo,2)==1);
    assert(radar.strength(echo,4)>radar.strength(echo,6) && radar.strength(echo,7)==0);
    const Radar faster{2.5f};
    assert(faster.angle(1.25f)==90 && faster.strength(echo,4.5f)==0);

    // Check the centre, contact clearance, true distances and off-scope bearings.
    const auto here=project({0,0});
    assert(here.inRange && here.point.x==hub.x && here.point.y==hub.y);
    const auto near=project({0,-30},12);
    assert(near.inRange && near.point.x==hub.x && near.point.y==hub.y-12);
    const auto halfway=project({-range/2,0});
    assert(halfway.inRange && halfway.point.x==hub.x-plotRadius/2);
    const auto rim=project({range,0});
    assert(rim.inRange && rim.point.x==hub.x+plotRadius);
    const auto far=project({1200,-1600});
    assert(!far.inRange && far.point.x==hub.x+42 && far.point.y==hub.y-56);

    assert(!edgeMarker({720,405}).visible);
    assert(!edgeMarker({141,685}).visible);
    assert(edgeMarker({141,685},646).visible);
    assert(edgeMarker(hub).visible);
    constexpr int fullRoster=squadronTop+rowPitch*3;
    assert(!edgeMarker({105,143},810,squadronTop+rowPitch).visible);
    assert(edgeMarker({105,143},810,fullRoster).visible);
    assert(hub.x+readoutWidth/2<1440);
    assert(edgeMarker({hub.x-readoutWidth/2+1,hub.y+100}).visible);
    for (int degrees=0;degrees<360;++degrees) {
        const float a=degrees*DEG2RAD;
        const auto arrow=edgeMarker({720+3000*std::cos(a),405+3000*std::sin(a)},810,fullRoster);
        assert(arrow.visible);
        assert(arrow.point.x>=159 && arrow.point.x<=1281);
        assert(arrow.point.y>=130 && arrow.point.y<=680);
        assert(arrow.point.x+79<=hub.x-readoutWidth/2 || arrow.point.y>=282);
        assert(arrow.point.x-79>=squadronRight || arrow.point.y>fullRoster+10);
        for (float top : {646.f,685.f,741.f,810.f}) {
            const auto mark=edgeMarker({720+3000*std::cos(a),405+3000*std::sin(a)},top);
            assert(mark.point.x>=289 || mark.point.y<=top-45);
        }
    }
    assert(scaleAt({720,405})==1 && scaleAt({1337,405})==1);
    // The closest the player can get to the top right at the camera limit.
    assert(scaleAt({1337,213})*260 < 213-32);
    std::puts("Orbit sweep, fading, live fighters, projection, navigation and corner clearance passed.");
}
