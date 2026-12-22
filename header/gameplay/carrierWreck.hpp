#pragma once
#include "ship.hpp"
#include <raylib.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace carrierWreck {
inline constexpr int count=9;
struct Piece {
    Rectangle source{};
    Vector2 center{}; // Centre of this crop in the unrotated carrier.
    std::array<Vector2,16> outline{}; // Local silhouette for foreground wrecks.
    int vertices = 0;
    float radius = 0;
};
struct Atlas {
    Texture2D texture{};
    std::array<Piece,count> pieces{};
};

namespace detail {
struct Point { int x,y; };
// Keep the drives, gun batteries and bridges recognisable. Each seed lies on
// surviving metal after both ruptures and gives its section a stable index.
inline constexpr std::array<Point,count> seeds(ShipAllegiance side) {
    switch (side) {
        case ShipAllegiance::REBELLION:
            return {{{45,23},{33,82},{48,149},{107,81},{140,29},{173,69},{225,96},{284,66},{357,90}}};
        case ShipAllegiance::EMPIRE:
            return {{{45,56},{61,82},{54,130},{139,49},{139,119},{211,34},{224,89},{329,39},{326,87}}};
        case ShipAllegiance::OUTCASTS:
            return {{{81,14},{57,65},{42,96},{118,90},{174,38},{208,78},{259,59},{305,132},{324,84}}};
        default: return {};
    }
}
} // namespace detail

// Load time only. Grow each section over contiguous hull pixels, never
// jumping the open gaps between spars. Occasional diagonal growth breaks up
// the fracture lines without cutting detached slivers off a section.
inline Atlas bake(const Image& damage2,ShipAllegiance side) {
    constexpr int width=416,height=169;
    if (!damage2.data || damage2.width!=width || damage2.height!=height ||
        damage2.format!=PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) return {};
    const auto* hull=static_cast<const Color*>(damage2.data);
    std::vector<unsigned char> owner(width*height,count);
    std::vector<int> queue;
    queue.reserve(width*height);
    struct Bounds { int left=width,top=height,right=0,bottom=0; };
    std::array<Bounds,count> bounds{};
    auto claim=[&](int x,int y,int piece) {
        if (x<0 || x>=width || y<0 || y>=height) return;
        const int k=y*width+x;
        if (owner[k]!=count || !hull[k].a) return;
        owner[k]=static_cast<unsigned char>(piece);
        queue.push_back(k);
        auto& b=bounds[piece];
        b.left=std::min(b.left,x); b.right=std::max(b.right,x);
        b.top=std::min(b.top,y); b.bottom=std::max(b.bottom,y);
    };
    auto starts=detail::seeds(side);
    for (int i=0;i<count;++i) claim(starts[i].x,starts[i].y,i);
    if (queue.size()!=count) return {};
    std::uint32_t state=32931;
    auto random=[&]() { state=state*1664525u+1013904223u; return state>>16; };
    for (std::size_t step=0;step<queue.size();++step) {
        const int k=queue[step],x=k%width,y=k/width;
        for (int sign:{-1,1}) {
            claim(x+sign,y,owner[k]);
            claim(x,y+sign,owner[k]);
            if (random()%3==0) claim(x+sign,y+1,owner[k]);
            if (random()%3==0) claim(x+sign,y-1,owner[k]);
        }
    }

    // Pack tight crops in descending height order, with transparent gutters
    // for independently rotated quads. Only one texture lives beyond bake().
    Atlas result;
    std::array<int,count> order{};
    for (int i=0;i<count;++i) order[i]=i;
    std::sort(order.begin(),order.end(),[&](int i,int j) {
        return bounds[i].bottom-bounds[i].top > bounds[j].bottom-bounds[j].top;
    });
    int u=1,v=1,rowHeight=0;
    for (int i:order) {
        auto b=bounds[i];
        const int w=b.right-b.left+1,h=b.bottom-b.top+1;
        if (u+w>width+1) { v+=rowHeight+2; u=1; rowHeight=0; }
        result.pieces[i]={{float(u),float(v),float(w),float(h)},
                          {b.left+w*.5f,b.top+h*.5f}};
        rowHeight=std::max(rowHeight,h);
        u+=w+2;
    }
    auto sheet=GenImageColor(width+2,v+rowHeight+1,BLANK);
    if (!sheet.data) return {};
    auto* pixels=static_cast<Color*>(sheet.data);
    // Extreme painted pixels in angular order form a compact hit polygon.
    // Adjacent directions often share a corner, so discard repeated points.
    constexpr Vector2 directions[]={{5,0},{5,2},{4,4},{2,5},{0,5},{-2,5},{-4,4},{-5,2},
                                    {-5,0},{-5,-2},{-4,-4},{-2,-5},{0,-5},{2,-5},{4,-4},{5,-2}};
    std::array<std::array<float,16>,count> reach;
    for (auto& row:reach) row.fill(-1e6f);
    for (int k:queue) {
        const int i=owner[k],x=k%width,y=k/width;
        const auto& b=bounds[i];
        auto& piece=result.pieces[i];
        const auto& src=piece.source;
        const Vector2 p{x+.5f-piece.center.x,y+.5f-piece.center.y};
        for (int j=0;j<16;++j) {
            const float d=p.x*directions[j].x+p.y*directions[j].y;
            if (d>reach[i][j]) { reach[i][j]=d; piece.outline[j]=p; }
        }
        // Char both mating faces. A neighbouring piece marks a new tear,
        // whereas transparent space marks the original silhouette.
        auto torn=[&](int px,int py) {
            if (px<0 || px>=width || py<0 || py>=height) return false;
            int id=owner[py*width+px];
            return id!=i && id!=count;
        };
        Color c=hull[k];
        for (int r:{1,2,4,6}) {
            if (!torn(x-r,y) && !torn(x+r,y) && !torn(x,y-r) && !torn(x,y+r)) continue;
            const unsigned n=random();
            if (r==1) c=n%5==0 ? Color{255,184,82,255} : Color{194,65,24,255};
            else if (r==2) c=n%6==0 ? Color{246,95,24,255} : Color{72,40,36,255};
            else if (r==4 && (x%9<2 || y%11<2)) c={113,104,99,255};
            else c=ColorLerp(c,{17,14,21,255},r==4 ? .83f : .25f+.1f*(n%4));
            break;
        }
        pixels[(int(src.y)+y-b.top)*sheet.width+int(src.x)+x-b.left]=c;
    }
    for (auto& piece:result.pieces) {
        auto last=piece.outline.back();
        for (auto p:piece.outline) {
            if (p.x==last.x && p.y==last.y) continue;
            piece.outline[piece.vertices++]=last=p;
            piece.radius=std::max(piece.radius,std::sqrt(p.x*p.x+p.y*p.y));
        }
    }
    result.texture=LoadTextureFromImage(sheet);
    UnloadImage(sheet);
    return result;
}
} // namespace carrierWreck
