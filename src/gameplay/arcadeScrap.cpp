#include "arcadeScrap.hpp"
#include "arcadeSolids.hpp"
#include <cmath>
#include <iterator>

namespace arcade3d {
namespace {
constexpr Color iron{77,70,65,255}, steel{159,157,143,255}, soot{37,25,22,255};
constexpr Color rust{125,47,23,255}, copper{191,83,38,255}, brass{223,146,64,255};
constexpr Color worn{246,197,121,255};

// A cut piece of ship skin. The jagged trailing edge and folded leading
// edge give it a recognisable silhouette even underneath the gear.
constexpr Vector2 skin[]={{-1.09f,.4f},{-.79f,.75f},{-.43f,.68f},{.5f,.52f},
                         {.19f,.4f},{.69f,.22f},{.31f,.15f},{.71f,-.29f},
                         {-.03f,-.56f},{-.21f,-.48f},{-.39f,-.63f}};
constexpr Vector2 fold[]={{-.37f,.5f},{-.21f,.61f},{.35f,-.35f},{.31f,-.56f}};
constexpr Vector2 tear[]={{-.13f,.04f},{.05f,.11f},{.52f,-.12f},
                         {.01f,-.025f},{-.17f,-.08f},{-.39f,.09f}};
constexpr Vector2 spar[]={{-.22f,-.99f},{-.22f,.73f},{-.1f,1.08f},{.01f,.84f},
                         {.14f,1.02f},{.22f,-.78f},{.11f,-1.11f}};

void salvagedGear(const Solid& root,bool rich) {
    // Four crossbars form eight teeth under the intact part of the rim.
    auto m=MatrixMultiply(MatrixRotateX(-.25f),MatrixTranslate(.37f,.20f,-.28f));
    const Solid wheel{MatrixMultiply(m,root.transform),root.opacity};
    const Color metal=rich ? worn : brass;
    for (int i=0;i<4;++i) {
        const Solid bar{MatrixMultiply(MatrixRotateY(.16f+i*PI/4),wheel.transform),wheel.opacity};
        bar.plate({0,0,0},.26f,.22f,1.41f,.025f,metal);
    }
    wheel.disc({0,.01f,0},.56f,.25f,12,metal);
    wheel.disc({0,.14f,0},.39f,.035f,10,rust);
    wheel.disc({0,.18f,0},.30f,.13f,8,rich ? brass : worn);
    wheel.disc({0,.248f,0},.165f,.028f,8,soot);
}
}

void drawScrap(Vector2 centre, float size, float rotationDegrees,
               float ageSeconds, float alpha, int amount) {
    // Keep the broad side visible at normal pickup scale. The simulation
    // controls the spin and the clock so the whole pile freezes on pause.
    const float phase=ageSeconds*1.82f+amount*.63f;
    auto m=MatrixScale(size,size,size);
    m=MatrixMultiply(m,MatrixRotateZ(.48f*std::sin(phase)));
    m=MatrixMultiply(m,MatrixRotateX(.48f*std::cos(.73f*phase)));
    m=MatrixMultiply(m,MatrixRotateY(-rotationDegrees*DEG2RAD));
    m=MatrixMultiply(m,MatrixTranslate(centre.x,0,centre.y));

    const Solid beam{MatrixMultiply(MatrixRotateY(.72f),m),alpha};
    beam.fragment({0,-.24f,0},spar,std::size(spar),.27f,iron);
    beam.plate({-.14f,-.10f,-.06f},.13f,.08f,1.72f,0,steel);
    if (amount>=11) {
        const Solid rib{MatrixMultiply(MatrixRotateY(-.12f),m),alpha};
        rib.fragment({-.26f,-.21f,0},spar,std::size(spar),.21f,rust);
        rib.plate({-.26f,-.09f,-.73f},.46f,.09f,.12f,0,brass);
    }
    const Solid hull{m,alpha};
    hull.fragment({0,-.02f,0},skin,std::size(skin),.24f,copper);
    hull.fragment({-.65f,.12f,-.04f},fold,std::size(fold),.13f,brass);
    hull.fragment({-.04f,.10f,.29f},tear,std::size(tear),.03f,rust);
    hull.disc({-.78f,.128f,.51f},.083f,.08f,6,soot);
    hull.disc({-.57f,.12f,.54f},.052f,.08f,6,worn);
    if (amount>=20) {
        // A snapped exhaust pipe with the dark bore showing at its mouth.
        hull.disc({.48f,-.14f,.59f},.35f,.39f,8,rust);
        hull.disc({.48f,.08f,.59f},.34f,.15f,8,copper);
        hull.disc({.48f,.16f,.59f},.22f,.04f,8,soot);
    }
    salvagedGear(hull,amount>=44);
}
}
