#pragma once

#include "types.hpp"
#include <algorithm>
#include <cmath>
#include <raymath.h>

namespace studio {
constexpr int width = 1440, height = 900, left = 990, stageHeight = 658;
constexpr Color ink{8,15,26,255}, panel{15,25,40,255}, raised{25,39,58,255};
constexpr Color border{49,68,89,255}, muted{157,179,201,255}, paper{237,246,250,255};
constexpr Color mint{102,241,212,255}, copper{255,193,113,255}, selected{24,61,66,255};
constexpr Color divider{38,55,74,255};
inline Font font{};
inline void loadFont() {
    font = LoadFontEx("assets/fonts/DejaVuSans-Bold.ttf",52,nullptr,0);
    SetTextureFilter(font.texture,TEXTURE_FILTER_BILINEAR);
}

inline void text(const std::string& value, float x, float y, float size, Color color,
                 float align = 0, float spacing = 0, float maxWidth = 1500) {
    const auto length = MeasureTextEx(font,value.c_str(),size,spacing).x;
    if (length > maxWidth) size *= maxWidth / length;
    Vector2 pos{roundf(x-MeasureTextEx(font,value.c_str(),size,spacing).x*align), roundf(y-size*.5f)};
    DrawTextEx(font,value.c_str(),pos,size,spacing,color);
}

inline void line(float x,float y,float x2,float y2,Color color,float thickness=1) {
    DrawLineEx({x,y},{x2,y2},thickness,color);
}
inline void box(Rectangle r,Color fill,Color edge=BLANK,float thickness=1) {
    const float roundness=std::min(1.f,12/std::min(r.width,r.height));
    DrawRectangleRounded(r,roundness,6,fill);
    if (edge.a) DrawRectangleRoundedLinesEx(r,roundness,6,thickness,edge);
}
inline void check(float x,float y,Color color) {
    line(x-7,y,x-2,y+5,color,2.5);
    line(x-3,y+5,x+7,y-6,color,2.5);
}
inline void arrow(float x,float y,int side,Color color) {
    line(x-side*3,y-7,x+side*4,y+.6f,color,2.3f);
    line(x-side*3,y+7,x+side*4,y-.6f,color,2.3f);
}
inline void emblem(float x,float y) {
    // Swept wings and a split chevron.
    for (int s : {-1,1}) {
        line(x+s*3,y-18,x+s*18,y+12,mint,5);
        line(x+s*3,y-4,x+s*9,y+10,paper,4);
        line(x+s*7,y+11,x+s*1,y+17,paper,4);
    }
}

struct Pointer {
    Vector2 pos{};
    bool click=false, down=false;
    int cursor=MOUSE_CURSOR_DEFAULT;
    bool inside(Rectangle r) const { return CheckCollisionPointRec(pos,r); }
    bool hot(Rectangle r,int style=MOUSE_CURSOR_POINTING_HAND) {
        if (!inside(r)) return false;
        cursor=style;
        return true;
    }
    bool button(Rectangle r,const char* value,bool primary=false,bool enabled=true) {
        bool hover=enabled && hot(r);
        Color fill=primary ? (hover ? paper : mint) : (hover ? border : raised);
        Color label=primary ? ink : paper;
        if (!enabled) { fill=panel; label=muted; }
        box(r,fill,primary && enabled ? BLANK : border);
        text(value,r.x+r.width*.5f,r.y+r.height*.5f,17,label,.5f);
        return hover && click;
    }
    bool chevron(Rectangle r,int side) {
        bool hover=hot(r);
        box(r,hover ? border : raised,border);
        arrow(r.x+r.width/2,r.y+r.height/2,side,hover ? mint : paper);
        return click && hover;
    }
};

inline void texture(RenderTexture2D target,Rectangle dst) {
    auto t=target.texture;
    DrawTexturePro(t,{0,0,float(t.width),-float(t.height)},dst,{},0,WHITE);
}
}
