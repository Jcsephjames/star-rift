#include "riftTraps.hpp"
#include <cmath>

namespace riftGear {
namespace {
// Each row describes the left half and centre pixel of a symmetric metal casing.
constexpr const char* mine[] = {
    ".......###", "..##..#SSS", ".#YY###DDD", ".#AO#SLLLS",
    "..#DSD####", "..#SD#RRRR", ".#YD#RRWWW", ".#OD#RRWWW",
    ".#OD#RRRRR", "..#SD#RRRR", "..#DSD####", ".#AO#SDDDS",
    ".#YY###DDD", "..##..#OOO", ".......###"
};
constexpr const char* emitter[] = {
    ".##.......", "#LS#......", "#SC#......", "#DC##.....",
    "#DSC##....", ".#DSCC####", "..#DLLCCCC", "...#SDDDDD",
    "...#SSLLLS", "....##DDDD", "......#CC#",".......##."
};
template<int N>
void casing(Vector2 p, float unit, const char* const (&rows)[N], float power) {
    auto paint = [power](char c) -> Color {
        switch (c) {
            case 'L': return {226,236,241,255};
            case 'S': return {120,146,166,255};
            case 'D': return {55,67,86,255};
            case 'Y': return {255,224,99,255};
            case 'O': return {241,141,31,255};
            case 'A': return {169,75,18,255};
            case 'C': return {82,244,255,255};
            case 'R': return {static_cast<unsigned char>(95+160*power),28,18,255};
            case 'W': return {255,static_cast<unsigned char>(70+170*power),static_cast<unsigned char>(32+155*power),255};
            default: return {13,15,26,255};
        }
    };
    for (int y=0;y<N;++y) {
        const auto pixel = [&](int x){return rows[y][x<=9 ? x : 18-x];};
        for (int x=0;x<19;) {
            const char c = pixel(x);
            int end=x+1;
            while (end<19 && pixel(end)==c) ++end;
            if (c!='.') DrawRectangleRec({p.x+(x-9.5f)*unit,p.y+(y-N*.5f)*unit,(end-x)*unit,unit},paint(c));
            x=end;
        }
    }
}
}

void drawMineBody(Vector2 p, float size, float power) {
    casing(p,size/19.f,mine,power);
    if (power>0) DrawCircleV(p,size*.29f,Fade(RED,.28f*power));
}

void drawProjector(Vector2 p, float size, float t) {
    const float u=size/60.f;
    const Vector2 core{p.x,p.y-8*u};
    constexpr Color purple{156,81,255,255}, ice{129,243,255,255};
    for (int side : {-1,1}) {
        const Vector2 tip{p.x+side*18*u,p.y+8*u};
        DrawLineEx(tip,core,5*u,Fade(ice,.35f));
        DrawLineEx(tip,core,2*u,ice);
    }
    casing({p.x,p.y+17*u},2.1f*u,emitter,1);
    const float r = u*(12.5f+.6f*std::sin(t*7));
    for (int i=1;i<=5;++i) DrawCircleV(core,r+i*2*u,Fade(purple,.12f));
    DrawCircleV(core,r+2*u,{227,196,255,255});
    DrawCircleV(core,r,BLACK);
    // The back of the tilted accretion disc disappears behind the event horizon.
    for (int i=0;i<48;++i) {
        const auto point=[&](int n) {
            const float a=n*PI/24;
            return Vector2{core.x+29*u*std::cos(a),core.y+u*(5*std::sin(a)-7*std::cos(a))};
        };
        if (i>=24 && std::abs(std::cos((i+.5f)*PI/24))<.47f) continue;
        const auto a=point(i), b=point(i+1);
        DrawLineEx(a,b,5*u,Fade(purple,.7f));
        DrawLineEx(a,b,2*u,std::sin(i*.4f-t*10)>.1f ? WHITE : Color{218,154,255,255});
    }
}
}
