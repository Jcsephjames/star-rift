#include "arcadeSolids.hpp"
#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace arcade3d {
namespace {
// Profiles run counterclockwise as viewed from above. Project the vertices
// once and emit only camera-facing triangles into raylib's current batch.
constexpr int maxSides=16;
void prism(const Solid& part,Vector3 centre,const Vector2* section,int count,
           float height,Color paint,bool luminous=false) {
    if (part.opacity<=0 || height<=0) return;
    Vector3 foot[maxSides],rim[maxSides],cap[maxSides];
    const float half=height*.5f;
    const float bevel=luminous ? 0.f : std::min(half*.57f,.85f);
    for (int i=0;i<count;++i) {
        const auto p=section[i];
        auto vertex=[&](float y,float inset) {
            return Vector3Transform(centre+Vector3{p.x*inset,y,p.y*inset},part.transform);
        };
        foot[i]=vertex(-half,1);
        rim[i]=vertex(half-bevel,1);
        cap[i]=luminous ? rim[i] : vertex(half,.88f);
    }
    const auto alpha=static_cast<unsigned char>(std::clamp(part.opacity,0.f,1.f)*paint.a);
    auto face=[&](Vector3 a,Vector3 b,Vector3 c) {
        const auto cross=Vector3CrossProduct(b-a,c-a);
        if (cross.y<=0) return false;
        if (luminous) rlColor4ub(paint.r,paint.g,paint.b,alpha);
        else {
            const auto n=Vector3Normalize(cross);
            const float key=std::max(0.f,Vector3DotProduct(n,{-.51f,.73f,-.46f}));
            const float spec=std::max(0.f,Vector3DotProduct(n,{-.27f,.925f,-.26f}));
            const float s=spec*spec, glint=65.f*s*s*s*s*s*s*s*s;
            auto light=[&](float base,float fill) {
                return static_cast<unsigned char>(std::min(255.f,base*(fill+.76f*key)+glint));
            };
            rlColor4ub(light(paint.r,.43f),light(paint.g,.46f),light(paint.b,.54f),alpha);
        }
        return true;
    };
    auto point=[](Vector3 p){rlVertex3f(p.x,p.y,p.z);};
    auto wall=[&](Vector3 a,Vector3 b,Vector3 c,Vector3 d) {
        if (!face(a,b,c)) return;
        point(a); point(b); point(c);
        point(c); point(d); point(a);
    };
    rlBegin(RL_TRIANGLES);
    for (int i=0;i<count;++i) {
        const int j=(i+1)%count;
        wall(foot[i],foot[j],rim[j],rim[i]);
        if (!luminous) wall(rim[i],rim[j],cap[j],cap[i]);
    }
    if (face(cap[0],cap[1],cap[2])) {
        for (int i=1;i<count-1;++i) { point(cap[0]); point(cap[i]); point(cap[i+1]); }
    } else if (face(foot[0],foot[2],foot[1])) {
        for (int i=1;i<count-1;++i) { point(foot[0]); point(foot[i+1]); point(foot[i]); }
    }
    rlEnd();
}
}

void Solid::plate(Vector3 centre,float width,float height,float length,float chamfer,Color paint) const {
    const float x=width*.5f,z=length*.5f,k=std::min({chamfer,.95f*x,.95f*z});
    if (k<=0) {
        const Vector2 rim[]={{-x,-z},{-x,z},{x,z},{x,-z}};
        prism(*this,centre,rim,4,height,paint);
        return;
    }
    const Vector2 rim[]={{-x,-z+k},{-x,z-k},{-x+k,z},{x-k,z},
                         {x,z-k},{x,-z+k},{x-k,-z},{-x+k,-z}};
    prism(*this,centre,rim,8,height,paint);
}

void Solid::fragment(Vector3 centre,const Vector2* outline,int count,float thickness,Color paint) const {
    if (count>=3 && count<=maxSides) prism(*this,centre,outline,count,thickness,paint);
}

void Solid::disc(Vector3 centre,float radius,float height,int sides,Color paint) const {
    Vector2 rim[maxSides];
    sides=std::clamp(sides,3,maxSides);
    for (int i=0;i<sides;++i) {
        const float angle=(i+.5f)*2*PI/sides;
        rim[i]={radius*std::cos(angle),-radius*std::sin(angle)};
    }
    prism(*this,centre,rim,sides,height,paint);
}

void Solid::light(Vector3 centre,float width,float height,float length,Color color) const {
    const float x=width*.5f,z=length*.5f;
    const Vector2 rim[]={{-x,-z},{-x,z},{x,z},{x,-z}};
    prism(*this,centre,rim,4,height,color,true);
}
}
