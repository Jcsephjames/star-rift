#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Offline generator for the fractured ice moon. Sample a sphere in 3D, so
// plates, craters and auroral ribbons meet at the longitude seam and poles.
namespace iceArt {
namespace detail {
constexpr float pi = 3.14159265358979323846f;
struct Point {
    float x,y,z;
    Point operator+(Point b) const { return {x+b.x,y+b.y,z+b.z}; }
    Point operator-(Point b) const { return {x-b.x,y-b.y,z-b.z}; }
    Point operator*(float k) const { return {x*k,y*k,z*k}; }
    float squared() const { return x*x+y*y+z*z; }
};

inline Point globe(float longitude,float latitude) {
    const float r=std::cos(latitude);
    return {r*std::sin(longitude),std::sin(latitude),r*std::cos(longitude)};
}

inline float hash(int x,int y,int z) {
    std::uint32_t h=x*0x8da6b343u ^ y*0xd8163841u ^ z*0xcb1ab31fu;
    h ^= h>>16;
    h *= 0x7feb352du;
    h ^= h>>15;
    return float(h>>8)/16777216.f;
}

inline float noise(Point p) {
    const int x=int(std::floor(p.x)), y=int(std::floor(p.y)), z=int(std::floor(p.z));
    auto smooth=[](float t) { return t*t*(3-2*t); };
    auto mix=[](float a,float b,float t) { return a+(b-a)*t; };
    const float f=smooth(p.x-x), g=smooth(p.y-y);
    auto row=[&](int j,int k) { return mix(hash(x,j,k),hash(x+1,j,k),f); };
    auto plane=[&](int k) { return mix(row(y,k),row(y+1,k),g); };
    return mix(plane(z),plane(z+1),smooth(p.z-z))-.5f;
}

struct Basin {
    Point centre;
    float radius;
};

inline int ice(Point p,const std::vector<Point>& sites,float detail) {
    // A fractured ice shelf above a dark ocean. Perturb the distance field,
    // keeping straight facets along long faults and rough edges up close.
    const Point q=p+Point{noise(p*8),noise(p*9),noise(p*8.5f)}*.083f+
                    Point{detail,noise(p*49),noise(p*38)}*.022f;
    float first=10,second=10;
    int plate=0;
    for (int i=0;i<int(sites.size());++i) {
        const float d=(q-sites[i]).squared();
        if (d<first) { second=first; first=d; plate=i; }
        else if (d<second) second=d;
    }
    const float gap=std::sqrt(second)-std::sqrt(first);
    const float ridgeLine=noise({p.x*10,p.y*9,(p.y-.45f*p.x+.24f*p.z)*61});
    const float height=noise(p*3.2f)+.44f*noise(p*8)+.18f*noise(p*19)+.24f*ridgeLine+.06f*detail;
    const float ridge=(q-sites[plate]).y+.48f*(q-sites[plate]).x;
    const float uplift=.35f*(hash(plate,5,17)-.5f)-ridge*.49f+height;
    int material=uplift<-.26f ? 5 : uplift<-.095f ? 1 : uplift<.07f ? 2 : uplift<.23f ? 3 : 4;
    const float active=noise(p*3+Point{4,3,11})+.54f*noise(p*12);
    if (gap<.042f && ridge<-.02f && active>-.1f) material=4;
    if (gap<.028f && active>-.2f) material=active<-.03f ? 0 : 5;
    if (gap<.014f && active>-.03f) material=active>.26f ? 7 : 6;
    // A long stress fault cuts through the smaller polygonal rafts of ice.
    const float fault=std::fabs(q.y-.46f*q.x+.05f*q.z+.13f*noise(p*4));
    if (fault<.058f && gap>.014f) material=5;
    if (fault<.033f) material=0;
    if (fault<.014f) material=noise(p*11)+detail*.3f>.16f ? 7 : 6;

    // Impact rings overprint the older fracture network. Sunken ice at the
    // centre has the reverse light direction to the raised outer rim.
    static const Basin bowls[] = {
        {globe(-.69f,-.29f),.238f},{globe(-.28f,-.54f),.068f},
        {globe(.65f,.33f),.174f},{globe(.81f,.54f),.061f},
        {globe(1.85f,-.18f),.265f},{globe(-2.52f,.53f),.196f},
        {globe(2.93f,-.59f),.165f}
    };
    for (const Basin& bowl:bowls) {
        const Point d=p-bowl.centre;
        if (d.squared()>1.8f*bowl.radius*bowl.radius) continue;
        const float ring=std::sqrt(d.squared())/bowl.radius+noise(p*26)*.12f+detail*.08f;
        const float sun=(-d.y-.55f*d.x)/bowl.radius;
        if (ring>1.13f) continue;
        if (ring>.97f) material=sun+detail>.05f ? 4 : 1;
        else if (ring>.83f) material=sun+detail*.5f>.1f ? 0 : 3;
        else if (ring>.74f) material=sun>.03f ? 1 : 4;
        else if (ring>.64f && active>-.08f) material=6;
        else if (ring<.19f && detail>-.19f) material=sun>0 ? 4 : 2;
        else if (gap>.013f) material=noise(p*15)+detail*.3f>.1f ? 2 : 5;
    }
    return material;
}

inline int aurora(Point p,float longitude,float latitude,float detail) {
    const float ribbon=latitude+1.01f+.087f*std::sin(4*longitude)+.043f*std::sin(9*longitude)+
                       .036f*noise(p*13);
    const float veil=noise(p*5+Point{8,4,13})+.3f*detail;
    if (veil<-.14f) return 0;
    if (std::fabs(ribbon)<.022f) return veil>.08f ? 7 : 6;
    if (ribbon<-.022f && ribbon>-.09f && veil>.04f) return 5;
    if (std::fabs(ribbon+.126f)<.015f && veil>0) return 6;
    return 0;
}
} // namespace detail

inline std::vector<unsigned char> generate() {
    using namespace detail;
    constexpr int w=1024,h=256;
    std::vector<unsigned char> map(w*h);
    std::vector<Point> sites;
    for (int i=0;i<148;++i) {
        float angle=2.39996323f*i+.37f*(hash(i,3,7)-.5f);
        float latitude=std::asin((i+.5f)*2/148-1);
        sites.push_back(globe(angle,latitude+.22f*(hash(i,7,3)-.5f)));
    }
    for (int j=0;j<h;++j) for (int i=0;i<w;++i) {
        const float u=((i+.5f)/w-.5f)*2*pi,v=((j+.5f)/h-.5f)*pi;
        const Point p=globe(u,v);
        const float grain=noise(p*71);
        map[j*w+i]=static_cast<unsigned char>(ice(p,sites,grain) | (aurora(p,u,v,grain)<<3));
    }
    return map;
}
} // namespace iceArt
