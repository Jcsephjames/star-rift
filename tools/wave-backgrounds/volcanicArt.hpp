#pragma once
#include <raylib.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace volcanicArt {
namespace detail {
// Evaluate in 3D on a sphere so longitude wraps without a seam and the
// fissures keep their scale even where the longitude lines converge.
struct V {
    float x,y,z;
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(float f) const { return {x*f,y*f,z*f}; }
    float squared() const { return x*x+y*y+z*z; }
};
inline V sphere(float u,float v) {
    float a=(u-.5f)*2*PI,b=(v-.5f)*PI;
    return {std::sin(a)*std::cos(b),std::sin(b),std::cos(a)*std::cos(b)};
}
inline float hash(int x,int y,int z) {
    std::uint32_t n=std::uint32_t(x)*0x12fa73u+std::uint32_t(y)*0x45d9f3bu+std::uint32_t(z)*0x7a4f135u;
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return float(n>>16)/65535.f;
}
inline float smooth(float t) { return t*t*(3-2*t); }
inline float noise(V p) {
    const int a=int(std::floor(p.x)),b=int(std::floor(p.y)),c=int(std::floor(p.z));
    const float u=smooth(p.x-a),v=smooth(p.y-b),w=smooth(p.z-c);
    auto row=[&](int y,int z){return (1-u)*hash(a,y,z)+u*hash(a+1,y,z);};
    return (1-w)*((1-v)*row(b,c)+v*row(b+1,c))+w*((1-v)*row(b,c+1)+v*row(b+1,c+1));
}
inline float rock(V p) {
    return .55f*noise(p)+.26f*noise(p*2.13f)+.13f*noise(p*4.3f)+.06f*noise(p*9.7f);
}
// Separation between the closest two warped plate centres drops to zero
// on connected faults. Magma breaks through the crust at wider hot spots.
inline float fault(V p) {
    float first=100,second=100;
    const int a=int(std::floor(p.x)), b=int(std::floor(p.y)), c=int(std::floor(p.z));
    for (int z=c-1;z<=c+1;++z) for (int y=b-1;y<=b+1;++y) for (int x=a-1;x<=a+1;++x) {
        const V center{x+.1f+.8f*hash(x,y,z),y+.1f+.8f*hash(x+62,y,z),z+.1f+.8f*hash(x,y-74,z)};
        float d=(p-center).squared();
        if (d<first) { second=first; first=d; }
        else if (d<second) second=d;
    }
    return std::sqrt(second)-std::sqrt(first);
}
// Broken caldera walls interrupt the plates along the most prominent faults.
// The high side catches light. The low shoulder lets lava spill back out.
inline int calderas(V p,float grain,int surface) {
    struct Vent { V center; float radius; };
    static const Vent vents[]={
        {sphere(.045f,.355f),.125f},{sphere(.164f,.565f),.105f},
        {sphere(.304f,.447f),.086f},{sphere(.404f,.793f),.115f},
        {sphere(.493f,.501f),.136f},{sphere(.547f,.617f),.078f},
        {sphere(.628f,.649f),.112f},{sphere(.682f,.348f),.16f},
        {sphere(.787f,.478f),.093f},{sphere(.924f,.451f),.137f}
    };
    for (auto vent:vents) {
        const V offset=p-vent.center;
        if (offset.squared()>1.6f*vent.radius*vent.radius) continue;
        const V slope=offset*(1/vent.radius);
        const float radius=std::sqrt(slope.squared())+.46f*(grain-.5f);
        const float face=slope.y+.55f*slope.x;
        if (radius<.14f) return 6;
        if (radius<.31f) return face>.03f ? 5 : 4;
        if (surface>4 && radius<.62f) return face>-.14f ? surface : 4;
        if (radius<.46f) return face>.06f ? 3 : 0;
        if (radius<.64f && surface<4) return face<-.1f ? 2 : 1;
        if (radius<.95f && surface<4) return face<-.25f ? 1 : 0;
    }
    return surface;
}
inline unsigned char terrain(V p) {
    const V q=p*3.18f;
    const V warp{rock(q+V{17,5,12}),rock(q+V{3,14,7}),rock(q+V{7,3,19})};
    const float d=fault(q+warp*1.38f);
    const float activity=rock(p*2.15f+V{54,5,7});
    const float grain=rock(p*19+V{9,14,3});
    const float ridges=rock(p*5+warp*2.2f);
    const float hot=std::clamp((activity-.383f)*4.1f,0.f,1.f);
    const float melt=hot*(.58f*grain+.69f)-d*9.9f;
    int m=ridges<.47f ? 0 : ridges<.62f ? 1 : 2;
    if (melt>-.65f && hot>.1f) m=3;
    if (melt>-.05f && hot>.16f) m=4;
    if (melt>.36f) m=5;
    if (melt>.72f) m=6;
    m=calderas(p,grain,m);

    // Wisps of high ash form a separate, faster-moving layer.
    V wind{p.x*3,p.y*14+warp.z*4,p.z*3};
    float ash=rock(wind+V{12,3,15});
    int cloud=ash>.72f ? 7 : 0;
    return static_cast<unsigned char>(m|(cloud<<3));
}
} // namespace detail

inline std::vector<unsigned char> generate() {
    constexpr int width=1024,height=256;
    std::vector<unsigned char> result(width*height);
    for (int y=0;y<height;++y) for (int x=0;x<width;++x)
        result[y*width+x]=detail::terrain(detail::sphere((x+.5f)/width,(y+.5f)/height));
    return result;
}
} // namespace volcanicArt
