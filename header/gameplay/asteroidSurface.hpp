#pragma once
#include "asteroids.hpp"
#include <raymath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

namespace rockSurface {
// Simplified opaque outlines, in source pixels relative to each sprite's center.
inline constexpr Vector2 smallOutline[] = {
    {-16, 2}, {-14, -1}, {-12, -1}, {-12, -6}, {-10, -6}, {-5, -11},
    {0, -11}, {4, -17}, {9, -17}, {10, -7}, {16, -3}, {16, 2},
    {12, 8}, {10, 8}, {10, 11}, {4, 13}, {3, 15}, {-1, 15},
    {-2, 17}, {-8, 16}, {-8, 11}, {-14, 9}
};
inline constexpr Vector2 mediumOutline[] = {
    {-34, -3}, {-27, -12}, {-24, -12}, {-22, -18}, {-14, -20}, {-10, -28},
    {2, -34}, {9, -33}, {13, -23}, {24, -23}, {34, -12}, {30, 4},
    {16, 1}, {10, 4}, {7, 17}, {15, 19}, {18, 26}, {4, 31}, {3, 34},
    {-4, 34}, {-12, 26}, {-20, 28}, {-25, 23}, {-25, 19}, {-30, 16},
    {-28, 7}, {-34, 3}
};
inline constexpr Vector2 largeOutline[] = {
    {-71, 2}, {-49, -34}, {-26, -41}, {-23, -50}, {-2, -65}, {14, -60},
    {30, -63}, {35, -39}, {51, -30}, {64, -31}, {64, -21}, {71, -17},
    {68, 12}, {58, 24}, {58, 37}, {37, 51}, {24, 51}, {0, 69}, {-26, 69},
    {-38, 55}, {-58, 48}, {-58, 38}, {-71, 18}
};

// Face indices address the original rim first, then the ridges and crater
// floors. The mouth of the medium rock stays open even as the peaks tilt.
struct Face { unsigned char a,b,c; };
inline constexpr Vector3 smallRidges[] = {
    {-10,4,8},{-5,-4,10},{5,-9,7},{10,1,9},{4,7,10},{-4,11,7},{1,0,13},
};
inline constexpr Face smallFaces[] = {
    {18,19,27},{27,19,20},{24,8,9},{10,25,9},{28,24,9},{9,25,28},{7,8,24},{18,27,17},
    {26,27,28},{28,25,26},{11,25,10},{5,23,4},{23,2,4},{4,2,3},{1,2,0},{22,2,23},
    {22,23,28},{28,27,22},{22,27,20},{20,21,22},{0,2,22},{22,21,0},{6,7,24},{6,23,5},
    {28,23,6},{6,24,28},{14,26,13},{13,26,25},{15,17,27},{27,26,15},{15,16,17},{15,26,14},
    {25,11,12},{12,13,25},
};

inline constexpr Vector3 mediumRidges[] = {
    {-24,-4,11},{-15,-11,15},{1,-25,13},{15,-15,16},{24,-6,10},{5,-5,21},{0,12,17},
    {6,24,9},{-7,21,14},{-17,16,12},{-21,6,19},{-8,3,17},{-7,-11,21},{-16,2,22},
    {-12,-4,24},{-5,-4,25},{0,2,24},{-3,9,24},{-11,11,24},
};
inline constexpr Face mediumFaces[] = {
    {31,9,10},{30,9,31},{25,37,23},{19,17,18},{35,17,19},{35,19,20},{24,25,23},{8,9,30},
    {11,31,10},{4,5,29},{29,39,4},{29,5,6},{29,8,30},{35,33,14},{13,14,33},{44,33,35},
    {35,45,44},{44,45,38},{36,45,35},{35,20,36},{23,37,36},{37,45,36},{36,20,21},{23,36,22},
    {22,36,21},{7,29,6},{8,29,7},{4,39,28},{39,41,28},{34,17,35},{35,14,34},{34,14,15},
    {15,16,34},{16,17,34},{30,31,12},{31,11,12},{38,41,42},{42,41,39},{30,12,32},{32,12,13},
    {32,42,39},{32,29,30},{39,29,32},{4,28,3},{27,28,41},{0,1,27},{37,25,27},{27,26,0},
    {27,25,26},{43,32,13},{43,13,33},{33,44,43},{42,32,43},{43,44,38},{38,42,43},{2,3,28},
    {28,27,2},{2,27,1},{37,27,40},{40,27,41},{40,41,38},{38,45,40},{40,45,37},
};

inline constexpr Vector3 largeRidges[] = {
    {-55,2,25},{-39,-22,30},{-19,-34,27},{-5,-51,24},{17,-43,23},{28,-22,33},{50,-15,24},
    {54,5,20},{39,29,35},{23,39,26},{-2,51,27},{-21,55,20},{-36,38,28},{-48,26,32},
    {-28,7,44},{-6,-20,46},{12,-29,41},{26,-4,43},{13,17,48},{-14,31,42},{-13,0,40},
    {-29,-2,48},{-24,-10,52},{-8,-14,55},{3,-8,56},{6,3,55},{-2,13,54},{-16,16,53},
    {-26,9,51},{30,15,33},{20,13,47},{24,7,47},{34,8,44},{39,16,43},{31,24,43},
    {22,22,47},
};
inline constexpr Face largeFaces[] = {
    {50,42,35},{12,30,11},{19,20,35},{27,6,7},{24,1,2},{2,25,24},{2,3,25},{35,20,21},
    {14,15,31},{24,25,45},{49,41,42},{42,50,49},{48,41,49},{23,22,0},{0,1,23},{23,1,24},
    {11,30,29},{29,10,11},{18,19,34},{17,18,34},{35,42,34},{34,19,35},{26,3,4},{25,3,26},
    {6,27,5},{5,26,4},{27,26,5},{38,45,25},{25,26,38},{14,31,13},{30,12,13},{15,16,32},
    {32,31,15},{43,49,50},{48,49,43},{8,9,10},{10,29,8},{17,34,33},{33,34,42},{33,16,17},
    {33,32,16},{42,41,33},{41,32,33},{39,26,27},{39,38,26},{48,40,54},{55,29,30},{40,29,55},
    {55,54,40},{52,54,55},{31,32,57},{45,38,46},{46,43,45},{51,50,35},{51,43,50},{51,37,43},
    {23,37,36},{35,21,36},{36,51,35},{37,51,36},{36,21,22},{22,23,36},{44,37,23},{24,45,44},
    {44,23,24},{45,43,44},{43,37,44},{47,40,48},{38,39,47},{47,46,38},{48,43,47},{43,46,47},
    {28,29,40},{28,27,7},{28,39,27},{40,47,28},{28,47,39},{7,8,28},{28,8,29},{53,41,48},
    {48,54,53},{53,54,52},{52,55,56},{31,57,56},{56,57,52},{56,55,30},{30,13,56},{56,13,31},
    {58,32,41},{58,57,32},{41,53,58},{52,57,58},{58,53,52},
};

// A shallow orthographic tumble. Rim vertices have zero elevation so their
// projected coordinates follow the collision polygon exactly. Time comes
// from the body, so pausing and drawing a copy both freeze the same pose.
template<std::size_t N, std::size_t M>
inline auto project(const Asteroid& rock, float scale,
                    const Vector2 (&rim)[N], const Vector3 (&ridges)[M]) {
    const float spin=rock.rotation*DEG2RAD;
    const float c=std::cos(spin), s=std::sin(spin);
    const float phase=.73f*rock.radius+.22f*rock.rotationSpeed+
                      rock.age*(.64f+.003f*std::abs(rock.rotationSpeed));
    const float tx=.21f*std::sin(phase), ty=.16f*std::cos(phase);
    auto point=[&](float x,float y,float z) {
        const float u=x+tx*z, v=y+ty*z;
        return Vector3{rock.position.x+scale*(u*c-v*s),
                       rock.position.y+scale*(u*s+v*c),scale*(z-x*tx-y*ty)};
    };
    std::array<Vector3,N+M> vertices;
    for (std::size_t i=0;i<N;++i) vertices[i]=point(rim[i].x,rim[i].y,0);
    for (std::size_t i=0;i<M;++i) vertices[N+i]=point(ridges[i].x,ridges[i].y,ridges[i].z);
    return vertices;
}

template<std::size_t N, std::size_t M, typename Emit>
inline void light(const Asteroid& rock, const std::array<Vector3,N>& points,
                  const Face (&faces)[M], Emit emit) {
    const bool meteor=rock.kind==AsteroidKind::Meteor;
    const auto travel=meteor ? Vector2Normalize(rock.velocity) : Vector2{};
    const float flash=std::clamp(rock.hitFlashTimer/.15f,0.f,1.f);
    const float ore=.5f+.5f*std::sin(rock.radius*1.7f+rock.rotationSpeed);
    const Color stone=ColorLerp({164,178,206,255},{211,191,165,255},ore);
    for (auto face:faces) {
        const auto a=points[face.a], b=points[face.b], c=points[face.c];
        const auto n=Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b,a),Vector3Subtract(c,a)));
        // Fixed upper-left key light and cool bounce on the shadowed edge.
        const float key=std::max(0.f,-.54f*n.x-.69f*n.y+.48f*n.z);
        const float bounce=std::max(0.f,.81f*n.x+.58f*n.y-.28f*n.z);
        const Color shadow=ColorLerp({31,30,44,255},{52,69,92,255},bounce);
        Color tint=ColorLerp(shadow,stone,key);
        if (meteor) {
            const float heat=std::max(0.f,n.x*travel.x+n.y*travel.y);
            tint=ColorLerp(tint,{255,90,28,255},.18f+.82f*heat);
            tint=ColorLerp(tint,{255,228,141,255},std::max(0.f,heat-.66f)*2.9f);
        }
        if (flash>0) tint=ColorLerp(tint,WHITE,flash);
        tint.a=255; // ColorLerp can round an opaque alpha down by one.
        emit(a,b,c,tint);
    }
}

template<typename Emit>
inline void triangles(const Asteroid& rock, float scale, Emit emit) {
    switch (rock.size) {
    case SMALL:  return light(rock,project(rock,scale,smallOutline,smallRidges),smallFaces,emit);
    case MEDIUM: return light(rock,project(rock,scale,mediumOutline,mediumRidges),mediumFaces,emit);
    case LARGE:  return light(rock,project(rock,scale,largeOutline,largeRidges),largeFaces,emit);
    }
}
} // namespace rockSurface
