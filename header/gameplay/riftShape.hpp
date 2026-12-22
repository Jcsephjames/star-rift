#pragma once
#include <raylib.h>
#include <cmath>
#include <iterator>

namespace campaign::riftShape {
inline constexpr float halfHeight=184;
struct Section { float centre, halfWidth; };

// The two edges of the tear in world units. Keep the playable opening fixed
// while the strands of electricity around it flicker.
inline Section section(float y) {
    struct Cut { float y,left,right; };
    static constexpr Cut cuts[]={
        {-halfHeight, 53, 53}, {-150, 24, 40}, {-139, 28, 35}, {-134, 13, 48},
        {-106,  6, 33}, {-93, -9, 28}, {-90, -3, 43}, {-68, -9, 36},
        {-43,-28, 18}, {-39,-19, 34}, {-28,-24, 36}, { -6,-35, 26},
        {  2,-30, 15}, { 15,-42,  8}, { 20,-25, 25}, { 41,-31, 17},
        { 65,-52, -6}, { 69,-39,  4}, { 88,-40, -3}, {114,-57,-30},
        {119,-42,-20}, {146,-46,-37}, {halfHeight,-60,-60}
    };
    if (y<=-halfHeight) return {cuts[0].left,0};
    for (std::size_t i=1;i<std::size(cuts);++i) {
        const auto& b=cuts[i];
        if (y>b.y) continue;
        const auto& a=cuts[i-1];
        const float t=(y-a.y)/(b.y-a.y);
        const float left=a.left+(b.left-a.left)*t;
        const float right=a.right+(b.right-a.right)*t;
        return {(left+right)*.5f,(right-left)*.5f};
    }
    return {cuts[std::size(cuts)-1].left,0};
}

inline bool contains(Vector2 delta,float padding=0) {
    if (std::abs(delta.y)>halfHeight+padding) return false;
    const Section s=section(delta.y);
    return std::abs(delta.x-s.centre)<=s.halfWidth+padding;
}
}
