#pragma once
#include "arcadeText.hpp"
#include <initializer_list>
#include <raymath.h>

// Shared by the campaign instruments and the compact Arcade readouts.
namespace flightHud {
inline constexpr Color navy{6,13,27,255}, frost{236,250,255,255}, soft{158,183,203,255};
inline constexpr Color hull{255,103,131,255}, boost{96,218,255,255}, gold{255,204,125,255};
inline constexpr Color title{185,209,224,255};

inline void hullIcon(Vector2 p) {
    constexpr Vector2 shield[]={{-7,-6},{0,-8},{7,-6},{6,2},{4,5},{0,8},{-4,5},{-6,2},{-7,-6}};
    for (int i=0;i<8;++i) DrawLineEx(Vector2Add(p,shield[i]),Vector2Add(p,shield[i+1]),2.2f,hull);
    DrawLineEx({p.x,p.y-4},{p.x,p.y+3},1.8f,hull);
}

inline void boostIcon(Vector2 p, Color energy) {
    constexpr Vector2 bolt[]={{0,-9},{6,-9},{1,-1},{7,-1},{-4,10},{-1,2},{-7,2},{0,-9}};
    for (int i=0;i<7;++i) DrawTriangle(p,Vector2Add(p,bolt[i+1]),Vector2Add(p,bolt[i]),energy);
}

inline void heading(const char* name, int centreX, int y, int size, float spacing, Color colour=title) {
    const float width=MeasureTextEx(ArcadeFont(),name,size,spacing).x;
    const float midY=y+std::ceil(size*.5f);
    for (int side : {-1,1}) {
        const float start=centreX+side*(width*.5f+14);
        DrawLineEx({start,midY},{start+side*40,midY},1,Fade(soft,.5f));
        DrawPoly({start+side*43,midY},4,2.4f,0,soft);
    }
    DrawTextEx(ArcadeFont(),name,{centreX-width*.5f,float(y)},size,spacing,colour);
}
}
