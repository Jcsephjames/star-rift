// Capture the actual metalwork submitted to raylib without opening a window.
#include "arcadeFittings.hpp"
#include "arcadeModels.hpp"
#include "fusionMounts.hpp"
#include "riftEquipment.hpp"
#include <rlgl.h>
#include <cassert>
#include <vector>

namespace {
std::vector<Vector3> vertices;
int depth=0, guns=0;
bool drawing=false;
unsigned char alpha;

auto draw(int id,const riftGear::Rack* rack,float thrust=.55f,float recoil=0) {
    vertices.clear();
    guns=0;
    arcade3d::drawFittings(id,MatrixIdentity(),rack,1.5f,thrust,recoil,{255,255,255,105},ORANGE);
    assert(!drawing && !depth && vertices.size()%3==0);
    return vertices;
}
}

void rlPushMatrix() { assert(!depth); ++depth; }
void rlPopMatrix() { assert(depth==1 && !drawing); --depth; }
void rlMultMatrixf(const float*) { assert(depth==1); }
void rlBegin(int mode) { assert(depth==1 && !drawing && mode==RL_TRIANGLES); drawing=true; }
void rlEnd() { assert(drawing); drawing=false; }
void rlColor4ub(unsigned char,unsigned char,unsigned char,unsigned char a) { alpha=a; }
void rlVertex3f(float x,float y,float z) {
    assert(drawing && alpha==105);
    assert(std::abs(x)<5 && std::abs(y)<4 && std::abs(z)<5);
    vertices.push_back({x,y,z});
}
Color ColorTint(Color c,Color tint) { c.a=tint.a; return c; }
Vector3 arcade3d::mountPoint(int id,Vector2 point,float height) {
    auto& layout=flight::hull::layout(id);
    assert(guns<layout.guns() && Vector2Equals(point,layout.mounts[guns]));
    ++guns;
    return {0,height,-1};
}

int main() {
    using namespace riftGear;
    assert(draw(-1,nullptr).empty());
    assert(draw(int(fusion::mounts.size()),nullptr).empty());
    Rack fit{};
    for (int id=0;id<int(fusion::mounts.size());++id) {
        auto stock=draw(id,nullptr);
        assert(!stock.empty() && guns==(id==7?0:flight::hull::layout(id).guns()));
        assert(stock==draw(id,&fit));
        if (id!=7) assert(stock!=draw(id,nullptr,.55f,1));
        fit.enabled=true;
        fit.count=1;
        for (int i=0;i<totalKinds;++i) {
            fit.slots[0]={Kind(i),1};
            assert(stock!=draw(id,&fit));
        }
        for (int i=0;i<int(fusionRecipes.size());++i) {
            auto& s=fit.slots[0];
            s={fusionRecipes[i].primary,1};
            s.fusion=Fusion(i);
            s.partner={fusionRecipes[i].partner,1};
            const auto idle=draw(id,&fit);
            assert(idle!=stock);
            s.left=.5f;
            s.span=1;
            const float thrust=s.fusion==Fusion::SolarEngine ? 1.f : .55f;
            const auto active=draw(id,&fit,thrust);
            assert(active!=idle && active==draw(id,&fit,thrust));
        }
        fit={};
    }
    // Hatches start open, close after the shot, and reopen before ready.
    fit.enabled=true;
    fit.count=1;
    auto& s=fit.slots[0];
    s={Kind::Missiles,1};
    const auto ready=draw(0,&fit);
    assert(activate(0,fit));
    const auto fired=draw(0,&fit);
    tick(.5f,false,fit);
    const auto closed=draw(0,&fit);
    assert(fired!=ready && fired!=closed && closed!=ready);
    s.recharge=.15f;
    assert(draw(0,&fit)!=closed);
    // The one-shot captured sample remains visible with draft cards off.
    fit={};
    fit.prototype.type=Kind::Siege;
    assert(draw(0,&fit)!=draw(0,nullptr));
    fit.prototype.span=2;
    assert(draw(0,&fit)==draw(0,nullptr));
}
