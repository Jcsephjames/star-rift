#pragma once
#include <raylib.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// A rotating globe sampled at sprite resolution. Land, lamps and a faster
// cloud layer move in longitude, while the sun stays fixed in camera space.
namespace orbit {
namespace detail {
constexpr int side = 416, radius = 200;
inline Texture2D disc{};
inline std::vector<Color> pixels;

inline float hash(int x, int y) {
    uint32_t h = uint32_t(x)*0x12fa73u + uint32_t(y)*0x45d9f3bu;
    h = ((h>>16)^h)*0x7feb352du;
    h = ((h>>15)^h)*0x846ca68bu;
    return float(h>>16)/65535.f;
}
inline float smooth(float x) { return x*x*(3-2*x); }
inline float mix(float a, float b, float f) { return a+(b-a)*f; }
inline float noise(float x, float y) {
    const int a = int(std::floor(x)), b = int(std::floor(y));
    const float u = smooth(x-a), v = smooth(y-b);
    return mix(mix(hash(a,b),hash(a+1,b),u),mix(hash(a,b+1),hash(a+1,b+1),u),v);
}
inline float terrain(float x, float y) {
    float n = 0;
    for (float amplitude : {.49f,.26f,.14f,.075f,.035f}) {
        n += amplitude*noise(x,y);
        float nx = 1.71f*x+1.25f*y+15;
        y = 1.71f*y-1.25f*x+47;
        x = nx;
    }
    return n;
}

struct Sample {
    int index;
    float u,v, sun, z;
};
inline std::vector<Sample> map;
inline Color surface(const Sample& p, float t) {
    const float u = p.u+t*.029f, v=p.v;
    const float cut = noise(u*6+71,v*6);
    float land = terrain(u*5+7.6f+cut*.9f,v*5.2f+4.9f+noise(u*4,v*5));
    land += .05f*(noise(u*57,v*57)-.5f);
    // Sweep cloud bands across the equator, curling them behind weather fronts.
    const float w = u+t*.012f, f = noise(w*3.7f+25,v*5);
    float cloud = terrain(w*3.8f+f,v*10+f*1.95f+.7f*std::sin(w*5));
    const float light = p.sun + .021f*(hash(p.index%side,p.index/side)-.5f);
    const int band = light<-.08f ? 0 : light<.035f ? 1 : light<.15f ? 2 : light<.35f ? 3 : 4;
    static constexpr Color sea[]={{9,14,27,255},{10,20,37,255},{13,29,51,255},
                                  {16,42,66,255},{19,52,79,255}};
    static constexpr Color coast[]={{12,21,32,255},{14,31,47,255},{17,46,64,255},
                                    {22,63,78,255},{32,83,93,255}};
    static constexpr Color forest[]={{13,22,31,255},{17,30,37,255},{25,45,49,255},
                                     {36,62,61,255},{45,75,73,255}};
    static constexpr Color peaks[]={{18,26,34,255},{24,36,42,255},{36,51,55,255},
                                    {49,66,66,255},{60,79,74,255}};
    static constexpr Color vapor[]={{19,25,39,255},{23,33,50,255},{33,49,67,255},
                                    {47,68,87,255},{62,88,104,255}};
    static constexpr Color ice[]={{27,33,47,255},{32,44,59,255},{46,64,84,255},
                                  {63,88,107,255},{82,110,124,255}};
    Color c = land<.48f ? sea[band] : land<.505f ? coast[band] : land<.59f ? forest[band] : peaks[band];
    if (band<=1 && land>.507f && land<.625f) {
        const float town = noise(u*30,v*30);
        const float lamp = hash(int((u+6)*182),int((v+3)*182));
        if (town + lamp*.37f > 1.06f)
            c = lamp>.92f ? Color{192,139,77,255} : Color{111,77,49,255};
    }
    if (cloud>.574f) c = cloud>.664f ? ice[band] : vapor[band];
    // Stepped atmospheric scattering is strongest on the sunward limb.
    if (p.z<.28f && light>-.08f) {
        if (p.z<.115f) c = light>.21f ? Color{100,177,191,255} : Color{52,93,129,255};
        else if (p.z<.18f) c = light>.21f ? Color{47,126,157,255} : Color{31,68,104,255};
        else if (p.z<.225f) c = ColorLerp(c,{30,94,136,255},.53f);
        else c = ColorLerp(c,{18,75,116,255},.3f);
    }
    return c;
}
} // namespace detail

inline void load() {
    using namespace detail;
    pixels.assign(side*side,BLANK);
    map.clear();
    for (int j=0;j<side;++j) for (int i=0;i<side;++i) {
        float x=(i+.5f-side/2)/radius, y=(j+.5f-side/2)/radius;
        float d2=x*x+y*y, sun=-.52f*x-.68f*y;
        if (d2<=1.f) {
            const float z=std::sqrt(1.f-d2);
            const float u=std::atan2(.942f*x+.335f*y,z), v=std::asin(.942f*y-.335f*x);
            map.push_back({j*side+i,u,v,sun-.515f*z,z});
        } else if(d2<1.075f && sun>0) {
            const float falloff=1-(d2-1.f)/.075f;
            pixels[j*side+i]=Fade({44,116,164,255},sun*falloff*falloff*.72f);
        }
    }
    Image im{pixels.data(),side,side,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    disc=LoadTextureFromImage(im);
}
inline void draw(float t) {
    using namespace detail;
    for(const auto& p:map) pixels[p.index]=surface(p,t);
    UpdateTexture(disc,pixels.data());
    const Vector2 centre{1772-26*t,1012-21*t};
    DrawTextureEx(disc,{std::round(centre.x)-side*2,std::round(centre.y)-side*2},0,4,{221,228,233,255});
}
inline void unload() {
    if(detail::disc.id) UnloadTexture(detail::disc);
    detail::disc={};
    detail::pixels.clear();
    detail::map.clear();
}
} // namespace orbit
