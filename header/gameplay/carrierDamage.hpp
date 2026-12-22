#pragma once
#include "ship.hpp"
#include <raylib.h>
#include <algorithm>
#include <cstdint>

namespace carrierDamage {
namespace detail {
struct Point { int x, y; };
struct Rupture { Point edge[9]; };

// The fifth point is the hot lip. Cuts run in from the upper edge first,
// then the lower edge. Follow the joins in each hull to leave the drives,
// bridge and working gun mounts attached.
inline constexpr Rupture damage(ShipAllegiance faction, int stage) {
    switch (faction) {
        case ShipAllegiance::REBELLION: // Flight pod, then the opposite outrigger.
            if (stage==1) return {{{53,5},{67,18},{72,16},{82,36},{94,43},
                                   {100,36},{109,39},{119,21},{128,5}}};
            return {{{62,166},{77,141},{95,136},{109,114},{134,102},
                     {150,111},{171,109},{184,124},{213,134}}};
        case ShipAllegiance::EMPIRE: // Piping aft of the crucible and the lower siege gun.
            if (stage==1) return {{{47,12},{65,28},{68,38},{81,39},{89,51},
                                   {99,44},{103,33},{111,36},{125,10}}};
            return {{{242,152},{260,125},{277,122},{285,110},{304,105},
                     {327,113},{339,108},{356,114},{399,110}}};
        case ShipAllegiance::OUTCASTS: // Hook above the harpoon, then a sheared wing.
            if (stage==1) return {{{250,19},{263,32},{270,30},{278,43},{293,49},
                                   {302,45},{328,54},{341,66},{415,84}}};
            return {{{0,136},{78,136},{93,130},{110,119},{144,108},
                     {163,113},{170,121},{191,124},{218,151}}};
        default: return {};
    }
}

// Stable local variation without consuming the combat random stream.
inline unsigned grain(unsigned x,unsigned y) {
    std::uint32_t n=x*7853u+y*84589u;
    n=(n^(n>>11))*2654435761u;
    return n^(n>>16);
}
} // namespace detail

inline constexpr Vector2 site(ShipAllegiance faction, int stage) {
    auto lip=detail::damage(faction,stage).edge[4];
    return {float(lip.x)+.5f,float(lip.y)+.5f};
}

// Apply once per stage to the same CPU image, uploading the result between
// stages. A cut only removes pixels or paints the remaining solid surface.
inline void breach(Image& image, ShipAllegiance faction, int stage) {
    if (!image.data || image.width!=416 || image.height!=169 ||
        image.format!=PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 || (stage!=1 && stage!=2)) return;
    using namespace detail;
    const auto cut=damage(faction,stage);
    const auto& edge=cut.edge;
    const int inward=stage==1 ? 1 : -1;
    auto* pixels=static_cast<Color*>(image.data);
    for (int i=1;i<9;++i) {
        auto a=edge[i-1], b=edge[i];
        for (int x=a.x;x<b.x;++x) {
            const int dx=x-edge[4].x;
            const unsigned plate=grain(x/5,edge[4].x);
            // The level cut passes through the gap between wing and engine.
            const int chip=dx==0 || a.y==b.y ? 0 : int(plate%7)+int(grain(x/2,stage)%5)-5;
            const int lip=a.y+(x-a.x)*(b.y-a.y)/(b.x-a.x)+chip;
            for (int y=inward>0 ? 0 : image.height-1;y>=0 && y<image.height;y+=inward) {
                const int d=(y-lip)*inward;
                auto& c=pixels[y*image.width+x];
                if (d<0) { c=BLANK; continue; }
                if (!c.a || d>26) break; // Don't scorch across open space.
                const unsigned cell=grain(x/3,y/3), fleck=grain(x,y);
                // A broken pressure wall, glowing cuts and exposed, ribbed
                // steel. Leave gaps in the hot edge between torn plates.
                if (d==0 && (plate%5 || dx==0)) c={255,177,75,255};
                else if (d<=2 && cell%4) c={217,68,24,255};
                else if (d<8 && (x%11<2 || y%9==0)) c=cell%3 ? Color{107,107,111,255} : Color{170,122,85,255};
                else if (d<7 && fleck%14==0) c={251,123,42,255};
                else if (d<7) c=cell%3 ? Color{24,20,25,255} : Color{62,46,48,255};
                else {
                    // Soot streaks and tiny welding sparks break up the
                    // transition to undamaged paint along the plating.
                    const int haze=std::clamp(22-d+int(plate%7)-int(fleck%5),0,15);
                    c=ColorLerp(c,{18,13,21,255},haze*.058f);
                    if (haze>8 && fleck%133==0) c={239,97,38,255};
                }
            }
        }
    }
}
} // namespace carrierDamage
