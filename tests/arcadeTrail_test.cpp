// Exercise the real sampler and ribbon triangles without a window or GPU.
#include "arcadeTrail.hpp"
#include "playfield.hpp"
#include <rlgl.h>
#include <cassert>
#include <cstdio>
#include <vector>

namespace {
using arcade3d::EngineTrail;
using flight::Roll;
constexpr float dt=EngineTrail::period;
constexpr Color tint{21,184,207,255};
using Vertex=std::pair<Vector2,unsigned>;
std::vector<Vertex> vertices;
unsigned colour;

void near(Vector2 a,Vector2 b) { assert(Vector2Distance(a,b)<.005f); }

void step(EngineTrail& trail,Vector2 p,float heading=0,float elapsed=dt,
          const Roll& roll={},bool flip=false,bool wraps=true,int id=5) {
    auto m=MatrixMultiply(MatrixScale(8,8,8),MatrixRotateY(-heading*DEG2RAD));
    m=MatrixMultiply(m,MatrixTranslate(p.x,0,p.y));
    trail.update(elapsed,id,{id,p,flight::forward(heading),roll},m,1,roll,flip,wraps);
}

int render(const EngineTrail& trail,int style,float opacity=1,Vector2 shift={}) {
    vertices.clear();
    trail.draw(trail.centre+shift,tint,style,opacity,1,true);
    int peak=0;
    for (auto [p,c]:vertices) {
        assert(std::isfinite(p.x) && std::isfinite(p.y));
        peak=std::max(peak,int(c&255));
    }
    return peak;
}

void sampling(int hz) {
    EngineTrail trail;
    for (int i=0;i<=hz;++i) step(trail,{500,650-240.f*i/hz},0,1.f/hz,{},false,true,12);
    assert(trail.bells==4 && trail.count==int(trail.history.size()));
    for (int i=0;i<trail.count;++i) for (int j=0;j<4;++j) {
        const auto p=arcade3d::outlet(12,j);
        near(trail.past(i).bell[j],{500+p.x*8,410+p.z*8+i*4});
    }
    const auto old=trail.tip;
    step(trail,{504,410},90,dt,{},false,true,12);
    for (int j=0;j<4;++j) near(trail.past(1).bell[j],old.bell[j]);
    assert(!trail.curl.alive() && !render(trail,0) && !render(trail,-1,0));
    for (int style:{-1,1,2,3,4}) {
        assert(render(trail,style)>0);
        const auto frozen=vertices;
        step(trail,{20,20},180,0,{},true);
        render(trail,style);
        assert(frozen==vertices);
    }
}

void seam(Vector2 start,Vector2 travel,Vector2 shift) {
    EngineTrail trail;
    step(trail,start-travel);
    step(trail,start-travel,180,dt,{},true);
    step(trail,start,180);
    const auto origin=trail.curl.origin;
    const auto tip=trail.tip.bell[0];
    step(trail,start+travel+shift,180);
    near(trail.past(1).bell[0],tip+shift);
    near(trail.curl.origin,origin+shift);
    assert(trail.extent()<100 && render(trail,-1)>0);
    const auto original=vertices;
    render(trail,-1,1,shift);
    assert(vertices.size()==original.size());
    for (std::size_t i=0;i<vertices.size();++i) near(vertices[i].first,original[i].first+shift);
    step(trail,start,180,dt,{},false,false);
    assert(!trail.count && !trail.curl.alive());
}

void reversals() {
    EngineTrail trail;
    const Vector2 p{400,300};
    Roll wing,slide,dodge,reverse;
    assert(wing.begin(1,0,200,false) && slide.begin(-1,0,200,false,true));
    assert(dodge.beginDodge({1,0},0,180,200,false));
    for (auto roll:{Roll{},wing,slide,dodge}) {
        step(trail,p,180,dt,roll);
        assert(!trail.curl.alive());
    }
    assert(reverse.beginDodge({0,1},0,180,200,false) && reverse.reversing());
    float heading=0;
    for (int i=1;i<=30;++i) {
        reverse.pullUp(heading,dt);
        reverse.tick(dt);
        step(trail,p+reverse.reverseOffset(i*dt),heading,dt,reverse);
        near(trail.curl.origin,{p.x,p.y-180*Roll::apex/3});
        assert(std::abs(trail.curl.age-i*dt)<.001f);
    }
    const int bright=render(trail,0);
    const auto stop=trail.centre;
    for (int i=0;i<20;++i) step(trail,stop,180);
    const int faint=render(trail,0);
    assert(bright>faint && faint>0 && render(trail,0,.25f)<faint);
    for (int i=0;i<10;++i) step(trail,stop,180);
    assert(!trail.curl.alive() && !render(trail,0) && !render(trail,-1));

    // Dispatch flips in one frame. Keep the old gas, with no triangle
    // spanning the gap between the old and new engine outlets.
    trail={};
    for (int i=9;i>=0;--i) step(trail,p+Vector2{0,i*5.f});
    step(trail,p+Vector2{0,3},180,dt,{},true);
    near(trail.curl.origin,p);
    near(trail.curl.axis,{0,-1});
    step(trail,p+Vector2{0,6},180);
    assert(render(trail,-1)>0);
    bool oldGas=false;
    for (std::size_t i=0;i<vertices.size();++i) {
        const auto [v,c]=vertices[i];
        assert((c>>8)==0x15b8cf);
        if ((c&255) && v.y>p.y+40) oldGas=true;
        if (i%3) assert(Vector2Distance(v,vertices[i-1].first)<16);
    }
    assert(oldGas);
}
}

void rlBegin(int mode) { assert(mode==RL_TRIANGLES); }
void rlEnd() { assert(vertices.size()%3==0); }
void rlColor4ub(unsigned char r,unsigned char g,unsigned char b,unsigned char a) {
    colour=(unsigned(r)<<24)|(unsigned(g)<<16)|(unsigned(b)<<8)|a;
}
void rlVertex2f(float x,float y) { vertices.emplace_back(Vector2{x,y},colour); }
Color ColorLerp(Color a,Color b,float f) {
    auto mix=[f](int x,int y){return static_cast<unsigned char>(x+(y-x)*f);};
    return {mix(a.r,b.r),mix(a.g,b.g),mix(a.b,b.b),mix(a.a,b.a)};
}

int main() {
    for (int hz:{30,60,120}) sampling(hz);
    seam({gameWidth-2.f,200},{4,0},{-gameWidth,0});
    seam({200,2},{0,-4},{0,gameHeight});
    seam({2,gameHeight-2.f},{-4,4},{gameWidth,-gameHeight});
    reversals();
    std::puts("Arcade trail sampling, seams, pause, manoeuvres and fading passed");
}
