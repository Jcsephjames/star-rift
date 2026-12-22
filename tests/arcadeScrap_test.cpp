// Capture the triangles submitted by the real pickup renderer without a GPU.
#include "arcadeScrap.hpp"
#include "arcadeSolids.hpp"
#include <rlgl.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <utility>
#include <vector>

namespace {
std::vector<std::pair<Vector3,unsigned>> vertices;
unsigned colour;
bool drawing=false;

const auto& draw(Vector2 centre,float size,float angle,float age,float opacity,int amount) {
    vertices.clear();
    arcade3d::drawScrap(centre,size,angle,age,opacity,amount);
    assert(!drawing && vertices.size()%3==0);
    float area=0;
    for (std::size_t i=0;i<vertices.size();++i) {
        const auto& [p,rgba]=vertices[i];
        assert(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
        assert(std::hypot(p.x-centre.x,p.z-centre.y)<=1.55f*size);
        assert(std::abs(p.y)<=1.55f*size);
        assert((rgba&255u)<=std::ceil(opacity*255));
        if (i%3==2 && (rgba&255u)) {
            const auto a=vertices[i-2].first, b=vertices[i-1].first;
            area+=std::max(0.f,Vector3CrossProduct(b-a,p-a).y);
        }
    }
    // Even edge-on, the drop must submit visible, camera-facing geometry.
    if (opacity>0) assert(area>.1f*size*size);
    return vertices;
}
}

void rlBegin(int mode) { assert(!drawing && mode==RL_TRIANGLES); drawing=true; }
void rlEnd() { assert(drawing && vertices.size()%3==0); drawing=false; }
void rlColor4ub(unsigned char r,unsigned char g,unsigned char b,unsigned char a) {
    colour=(unsigned(r)<<24)|(unsigned(g)<<16)|(unsigned(b)<<8)|a;
}
void rlVertex3f(float x,float y,float z) {
    assert(drawing);
    vertices.emplace_back(Vector3{x,y,z},colour);
}

int main() {
    const Vector2 p{614,287};
    for (int amount:{5,11,20,44,140}) {
        const float size=1.2f*(5.f+std::min(amount*.15f,5.f));
        const auto frozen=draw(p,size,31,2,1,amount);
        assert(frozen!=draw(p,size,31.1f,2,1,amount));
        assert(frozen!=draw(p,size,31,2.6f,1,amount));
        assert(frozen==draw(p,size,31,2,1,amount));
        for (int angle=0;angle<=360;angle+=10)
            for (float delta:{-.1f,0.f,.1f})
                draw(p,size,angle+delta,angle/16.f,.45f,amount);
        draw(p,size,31,2,0,amount);
    }
    // A drifting drop just past both edges is also visible on both seams.
    int corners=0;
    arcade3d::pickupCopies({-2,-3},18,[&](Vector2 pos) {
        assert((pos.x==-2 || pos.x==gameWidth-2) && (pos.y==-3 || pos.y==gameHeight-3));
        corners|=1<<((pos.x>0)+2*(pos.y>0));
        draw(pos,12,89.9f,3,1,20);
    });
    assert(corners==15);
}
