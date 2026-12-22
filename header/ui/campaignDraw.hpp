#pragma once
#include "arcadeText.hpp"
#include <algorithm>

namespace campaign {
inline constexpr Color ink{11,21,21,255}, paper{236,237,216,255}, mint{144,229,160,255},
    muted{166,188,178,255}, amber{255,183,105,255}, violet{207,160,255,255},
    steel{55,79,73,255}, ice{127,216,248,255}, dark{6,13,17,235};
inline void label(const char* s, int x, int y, int size, Color c=paper) {
    DrawArcadeText(s,x,y,size,c);
}
inline void right(const char* s, int x, int y, int size, Color c=paper) {
    label(s,x-ArcadeWidth(s,size),y,size,c);
}
inline void centre(const char* s, int x, int y, int size, Color c=paper) {
    label(s,x-ArcadeWidth(s,size)/2,y,size,c);
}
inline void cross(int x, int y, int r, Color c) {
    DrawRectangle(x-r,y-r/3,r*2,r*2/3,c);
    DrawRectangle(x-r/3,y-r,r*2/3,r*2,c);
}
inline void bar(int x,int y,int w,int h,float fill,Color c) {
    DrawRectangle(x,y,w,h,steel);
    DrawRectangle(x,y,int(w*std::clamp(fill,0.f,1.f)),h,c);
}
}
