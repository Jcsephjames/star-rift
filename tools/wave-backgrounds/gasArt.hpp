#pragma once
#include "orbit.hpp"

// Offline artwork in longitude/latitude texels. The dark jets, gold belts
// and large vortices travel together under a faster layer of cloud streamers.
namespace gasArt {
namespace detail {
constexpr int width=1024, height=256;

// Wrap the lattice as well as the map so the weather crosses the seam.
inline float noise(float x,float y,int cells,float spacing) {
    using orbit::detail::hash;
    using orbit::detail::smooth;
    using orbit::detail::mix;
    x*=float(cells)/width;
    y/=spacing;
    int a=int(std::floor(x)), b=int(std::floor(y));
    const float u=smooth(x-a), v=smooth(y-b);
    a=(a%cells+cells)%cells;
    const int c=(a+1)%cells;
    return mix(mix(hash(a,b),hash(c,b),u),mix(hash(a,b+1),hash(c,b+1),u),v)*2-1;
}

inline int belt(float y) {
    struct Band { int end, tone; };
    constexpr Band bands[]={
        {15,1},{23,2},{28,3},{30,5},{38,3},{43,2},{46,1},{48,4},
        {57,5},{60,6},{66,4},{69,3},{75,1},{77,7},{83,2},{85,4},
        {95,5},{99,4},{102,2},{105,1},{111,3},{113,5},{118,4},
        {129,5},{132,6},{138,4},{143,3},{145,1},{154,2},{157,7},
        {161,1},{164,3},{172,5},{176,6},{184,4},{188,2},{196,3},
        {198,5},{205,4},{208,3},{211,1},{217,2},{222,4},{229,3},
        {232,4},{241,2}
    };
    for (auto b:bands) if (y<b.end) return b.tone;
    return 1;
}

inline int surface(float x,float y) {
    // Elliptical storms wind the surrounding jet into a pair of trailing arms.
    // Their narrow eyes and rim highlights stay intact as the globe turns.
    struct Storm { float x,y,rx,ry,spin; };
    constexpr Storm storms[]={
        {449,69,55,12,1},{613,51,32,7,-1},{699,97,26,6,1},
        {195,48,33,6,1},{96,88,46,9,-1},{900,68,49,10,1},
        {333,108,22,5,-1},{531,156,49,10,-1},{407,187,31,7,1},
        {172,153,41,8,-1},{754,195,56,11,1},{1019,169,39,7,-1}
    };
    const float ripple=noise(x,y,39,4)+.45f*noise(x,y,89,2.2f);
    for (const Storm& s:storms) {
        if (std::abs(y-s.y)>2*s.ry) continue;
        const float dx=std::remainder(x-s.x,float(width))/s.rx;
        const float dy=(y-s.y+.5f*ripple)/s.ry;
        const float r=std::sqrt(dx*dx+dy*dy);
        if (r>=2) continue;
        const float turn=s.spin*6.5f*orbit::detail::smooth(1-r*.5f);
        const float a=dx*std::cos(turn)-dy*std::sin(turn);
        const float b=dy*std::cos(turn)+dx*std::sin(turn);
        const float edge=r+.12f*b+.045f*ripple;
        // Small eddies only twist the belts. Counter-rotating storms have
        // a pale cloud cap instead of the main cyclone's copper eye.
        if (s.ry>6 && s.spin<0) {
            if (edge<.49f) return 6;
            if (edge<.67f) return b<0 ? 4 : 5;
            if (edge<.82f) return a<0 ? 1 : 3;
        } else if (s.ry>8) {
            if (edge<.19f) return 1;
            if (edge<.54f) return b<-.05f ? 3 : 7;
            if (edge<.76f) return a<.05f ? 4 : 1;
            if (edge<1.f) return b<.1f ? 6 : 5;
        }
        x+=(a-dx)*s.rx;
        y+=(b-dy)*s.ry;
        break;
    }
    const float jet=y+3.2f*noise(x,y,6,22)+1.6f*noise(x,y,17,9)+.85f*ripple;
    const int tone=belt(jet);
    if (tone==7) return tone;
    const float grain=noise(x,jet,24,3.5f)+.55f*noise(x,jet,69,1.8f);
    return std::clamp(tone+(grain>.61f)-(grain<-.65f),0,6);
}

} // namespace detail

inline std::vector<unsigned char> generate() {
    using namespace detail;
    std::vector<unsigned char> map(width*height);
    for (int j=0;j<height;++j) for (int i=0;i<width;++i) {
        const float x=i+.5f, y=j+.5f;
        const float v=y+1.7f*noise(x,y,13,16)+noise(x,y,33,6);
        const float wisps=noise(x,v,11,4)+.7f*noise(x,v,32,2)+.25f*noise(x,v,77,1);
        const int cloud=wisps>.83f ? std::min(6,belt(y)+1) : 0;
        map[j*width+i]=surface(x,y)|(cloud<<3);
    }
    return map;
}
} // namespace gasArt
