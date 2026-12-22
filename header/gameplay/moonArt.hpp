#pragma once
#include <raylib.h>
#include <algorithm>
#include <cmath>

namespace moonArt {
namespace detail {
// Ice, ochre and ash, each with a cool reflected light on the night side.
constexpr Color tones[3][9]={
    {{16,20,34,255},{24,33,51,255},{33,50,72,255},{44,70,91,255},
     {59,91,111,255},{79,113,132,255},{101,138,153,255},{126,161,173,255},{154,188,196,255}},
    {{23,17,28,255},{39,27,37,255},{59,37,44,255},{81,48,44,255},
     {109,64,43,255},{136,83,49,255},{159,104,61,255},{181,128,79,255},{203,163,111,255}},
    {{19,18,29,255},{31,30,43,255},{46,45,59,255},{63,62,75,255},
     {80,80,92,255},{99,99,109,255},{119,118,125,255},{141,139,141,255},{167,163,159,255}}
};

struct Crater { float x,y,r; };
constexpr Crater craters[3][6]={
    {{11,10,4},{19.5f,6,2},{5.5f,16,2.5f},{17,14,1.6f},{21,20,3.7f},{11.5f,24,2.5f}},
    {{5,10,2.6f},{11.5f,5.5f,2},{14,12,3.4f},{8,16,1.5f},{16.5f,8,1.2f},{5,5,1.2f}},
    {{14,7,3.5f},{9,5,1.5f},{6.5f,16,3.7f},{20,9,1.8f},{17.5f,18.5f,3.7f},{9,21,1.3f}}
};

// Measure distance on the sphere so craters narrow towards the limb.
inline int relief(int kind,float r,float x,float y,float z) {
    for (const Crater& c:craters[kind]) {
        const float dx=x-c.x, dy=y-c.y;
        const float dz=z-std::sqrt(r*r-(c.x-r)*(c.x-r)-(c.y-r)*(c.y-r));
        const float d=std::sqrt(dx*dx+dy*dy+dz*dz)/c.r;
        if (d>1.12f) continue;
        const float sunward=(-.6f*dx-.8f*dy)/c.r;
        if (d>.8f) return sunward>0 ? 1 : -1;
        if (sunward<-.29f) return 1;
        return sunward>.25f ? -3 : -2;
    }
    // A narrow fault cuts through the ash plains. A pair of shallow
    // fractures in the ice catch the light on just one edge.
    if (kind==2) {
        const float fault=y-(.58f*x+6+std::floor(x/7));
        if (std::abs(fault)<.65f) return -2;
        if (std::abs(fault-1)<.5f) return 1;
    } else if (kind==0) {
        const float crack=x+.47f*y+.45f*std::floor(y/4);
        if (std::abs(crack-22)<.42f || std::abs(crack-25)<.36f) return 1;
    }
    return 0;
}
} // namespace detail

inline Image make(int kind) {
    if (kind<0 || kind>2) return {};
    constexpr int diameters[]={32,22,30};
    const int side=diameters[kind];
    const float r=.5f*side;
    Image image=GenImageColor(side,side,BLANK);
    auto* pixels=static_cast<Color*>(image.data);
    if (!pixels) return {};
    for (int j=0;j<side;++j) for (int i=0;i<side;++i) {
        const float x=i+.5f-r, y=j+.5f-r, d=x*x+y*y;
        if (d>r*r) continue;
        const float z=std::sqrt(r*r-d);
        const float dust=float((unsigned(i+j*side)*2654435761u)>>24)/255.f-.5f;
        const float light=(-.6f*x-.8f*y-.14f*z)/r+.075f*dust;
        int level=light<-.75f ? 0 : light<-.4f ? 1 : light<-.15f ? 2 :
                  light<0 ? 3 : light<.18f ? 4 : light<.4f ? 5 : light<.65f ? 6 : 7;
        if (d>(r-1)*(r-1)) {
            level=light>.44f ? 8 : light>.14f ? 6 : light>-.22f ? 4 : 2;
        } else {
            const int rise=detail::relief(kind,r,x+r,y+r,z);
            level+=light<-.15f ? std::clamp(rise,-1,1) : rise;
        }
        pixels[j*side+i]=detail::tones[kind][std::clamp(level,0,8)];
    }
    return image;
}
} // namespace moonArt
