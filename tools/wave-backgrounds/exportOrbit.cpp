// Run from the project root to bake the four longitude/latitude material
// maps. No graphics context is needed.
// c++ -O2 -std=c++17 tools/wave-backgrounds/exportOrbit.cpp $(pkg-config --cflags --libs raylib) -o /tmp/exportOrbit
#include "orbit.hpp"
#include "gasArt.hpp"
#include "iceArt.hpp"
#include "volcanicArt.hpp"
#include "../../header/gameplay/lowOrbit.hpp"

namespace {
struct Surface { float land, cloud; };

Surface sample(float u, float v) {
    using orbit::detail::noise;
    using orbit::detail::terrain;
    const float cut=noise(u*6+71,v*6);
    float land=terrain(u*5+7.6f+cut*.9f,v*5.2f+4.9f+noise(u*4,v*5));
    land+=.05f*(noise(u*57,v*57)-.5f);
    const float f=noise(u*3.7f+25,v*5);
    return {land,terrain(u*3.8f+f,v*10+f*1.95f+.7f*std::sin(u*5))};
}
}

static bool exportWorld(const char* path,std::vector<unsigned char> data) {
    if (data.size()!=1024*256) return false;
    return ExportImage({data.data(),1024,256,1,PIXELFORMAT_UNCOMPRESSED_GRAYSCALE},path);
}

int main() {
    using namespace lowOrbit::detail;
    using orbit::detail::hash;
    using orbit::detail::noise;
    std::vector<unsigned char> map(columns*rows);
    for (int j=0;j<rows;++j) for (int i=0;i<columns;++i) {
        const float u=((i+.5f)/columns-.5f)*2*PI, v=((j+.5f)/rows-.5f)*PI;
        auto [land,cloud]=sample(u,v);
        // Blend the two ends on the far side of the planet so arbitrarily
        // long encounters never reveal a seam as the map wraps.
        if (u>PI-.45f) {
            const auto other=sample(u-2*PI,v);
            const float weight=orbit::detail::smooth(1-(PI-u)/.45f);
            land=orbit::detail::mix(land,other.land,weight);
            cloud=orbit::detail::mix(cloud,other.cloud,weight);
        }
        Terrain surface=land<.48f ? Sea : land<.505f ? Coast : land<.59f ? Forest : Peaks;
        if (land>.507f && land<.625f) {
            const float town=noise(u*30,v*30);
            const float lamp=hash(int((u+6)*182),int((v+3)*182));
            if (town+lamp*.37f>1.06f) surface=lamp>.92f ? City : Town;
        }
        const int weather=cloud>.664f ? Ice : cloud>.574f ? Vapor : 0;
        map[j*columns+i]=surface|(weather<<3);
    }
    Image image{map.data(),columns,rows,1,PIXELFORMAT_UNCOMPRESSED_GRAYSCALE};
    bool ok=ExportImage(image,"texture/backgrounds/low-orbit.png");
    ok &= exportWorld("texture/backgrounds/gas-giant.png",gasArt::generate());
    ok &= exportWorld("texture/backgrounds/ice-moon.png",iceArt::generate());
    ok &= exportWorld("texture/backgrounds/volcanic.png",volcanicArt::generate());
    return ok ? 0 : 1;
}
