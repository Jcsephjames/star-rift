#pragma once
#include "background.hpp"
#include "flyby.hpp"
#include "orbit.hpp"
#include <cmath>

// The two illustrated scenes sit behind the live starfield. The globe and
// convoy are nearer, so their silhouettes occlude the moving stars naturally.
namespace scenes {
enum Scene { LowOrbit, Convoy, GlassTide, CinderGate, OrbitalConvoy, Starfield };
inline Texture2D glass{}, cinder{};

inline bool load(Scene scene) {
    if (scene==GlassTide) return (glass=LoadTexture("art/glass-tide.png")).id!=0;
    if (scene==CinderGate) return (cinder=LoadTexture("art/cinder-gate.png")).id!=0;
    if (scene==LowOrbit || scene==OrbitalConvoy) orbit::load();
    if (scene==Convoy || scene==OrbitalConvoy) flyby::load();
    return true;
}
inline void unload() {
    if (glass.id) UnloadTexture(glass);
    if (cinder.id) UnloadTexture(cinder);
    glass=cinder={};
    orbit::unload();
    flyby::unload();
}

inline bool occluded(Scene scene, float x, float y) {
    // Normalized positions on the painted skies. Keep stars off the planets
    // and the large girder in the foreground of Cinder Gate.
    auto disc = [=](float cx,float cy,float r) {
        const float dx=(x-cx)*16/9, dy=y-cy;
        return dx*dx+dy*dy < r*r;
    };
    if (scene==GlassTide)
        return disc(-.022f,1.022f,.616f) || disc(.151f,.346f,.019f);
    if (scene==CinderGate)
        return disc(.851f,.257f,.162f) || x<.059f || y>.67f+.14f*x+1.16f*x*x;
    return false;
}

inline void draw(Scene scene, float seconds, const std::vector<Star>& stars) {
    const bool painted=scene==GlassTide || scene==CinderGate;
    // Leave enough overscan for the combat camera's shake.
    const Rectangle frame{-16-std::round(4*seconds),-24+std::round(seconds*1.5f),1984,1116};
    if (painted) {
        const auto art=scene==GlassTide ? glass : cinder;
        DrawTexturePro(art,{0,0,float(art.width),float(art.height)},frame,{},0,{185,185,185,255});
    }
    for (const Star& s:stars) {
        if (scene==Starfield) {
            DrawCircle(int(s.x),int(s.y),s.size,WHITE);
            continue;
        }
        if (painted && occluded(scene,(s.x-frame.x)/frame.width,(s.y-frame.y)/frame.height)) continue;
        float opacity=.45f+.15f*std::sin(.91f*seconds+.17f*s.x)+s.size*.061f;
        if (painted) opacity*=.79f;
        DrawCircle(int(s.x),int(s.y),s.size*.84f,Fade({210,227,255,255},opacity));
    }
    if (scene==LowOrbit || scene==OrbitalConvoy) orbit::draw(seconds);
    if (scene==Convoy || scene==OrbitalConvoy) flyby::draw(seconds);
}
} // namespace scenes
