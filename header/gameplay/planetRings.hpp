#pragma once
#include <raylib.h>
#include <algorithm>
#include <cmath>
#include <vector>

// Orthographic view of the equatorial plane. The same tilt drives the cloud
// belts, the near and far arcs and the shadows cast between ring and globe.
namespace planetRings {
constexpr float tiltX=.9455186f, tiltY=.3255682f;
constexpr float open=.28f, axial=.96f;
constexpr int radius=88;
inline float across(float x,float y) { return tiltX*x-tiltY*y; }
inline float down(float x,float y) { return tiltY*x+tiltX*y; }

// Broad dusty belts, a clear division and a pair of narrow outer strands.
inline float density(float r) {
    if (r<1.16f || r>1.9f) return 0;
    if (r<1.29f) return .15f+1.1f*(r-1.16f);
    if (r<1.34f) return .52f;
    if (r<1.37f) return .25f;
    if (r<1.55f) return .86f;
    if (r<1.59f) return .98f;
    if (r<1.65f) return 0;
    if (r<1.78f) return .68f;
    if (r<1.795f) return .2f;
    if (r<1.82f) return .82f;
    return r>1.875f && r<1.892f ? .5f : 0;
}

inline bool shadow(float x,float y,float z) {
    // Intersect the ray to the sun with the plane of the rings.
    const float height=axial*down(x,y)-open*z;
    const float t=height/(axial*down(.52f,.68f)-open*.515f);
    if (t<=0) return false;
    x-=t*.52f; y-=t*.68f; z-=t*.515f;
    return density(std::sqrt(x*x+y*y+z*z))>.4f;
}

inline Texture2D make(int step) {
    const int width=352/step,height=176/step;
    std::vector<Color> rgba(width*height,BLANK);
    for (int j=0;j<height;++j) for (int i=0;i<width;++i) {
        const float x=(i+.5f-width*.5f)*step/radius, y=(j+.5f-height*.5f)*step/radius;
        const float u=across(x,y), v=down(x,y)/open;
        if (v<0 && x*x+y*y<=1) continue; // The globe hides the far arc.
        const float r=std::sqrt(u*u+v*v);
        float alpha=density(r);
        if (!alpha) continue;
        // A fixed grain avoids shimmering at the subpixel gaps.
        const float dust=float((unsigned(i+j*width)*2654435761u)>>24)/255.f-.5f;
        const float streak=.5f+.23f*std::sin(251*r)+.13f*std::sin(127*r)+.22f*dust;
        Color c=ColorLerp({92,62,62,255},{207,168,105,255},streak);
        if (r>1.64f) c=ColorLerp(c,{143,128,121,255},.48f);
        if (r>1.55f && r<1.59f) c=ColorLerp(c,{212,174,119,255},.52f);
        // Project the ring particle towards the light. Points in the shadow
        // of the planet keep a little reflected violet light.
        const float toward=-.52f*x-.68f*y-.515f*axial*v;
        if (toward<0) c=ColorLerp(c,{29,23,39,255},.86f*std::clamp((1.05f-r*r+toward*toward)*9,0.f,1.f));
        rgba[j*width+i]=Fade(c,std::clamp(alpha*(.9f+.19f*dust),0.f,1.f));
    }
    return LoadTextureFromImage({rgba.data(),width,height,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
}
} // namespace planetRings
