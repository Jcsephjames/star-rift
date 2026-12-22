#include "arcadeTrail.hpp"
#include "playfield.hpp"
#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace arcade3d {
void EngineTrail::update(float dt,int id,const flight::hull::Pose& body,Matrix placement,
                         float power,const flight::Roll& roll,bool flip,bool wraps) {
    if (dt<=0) return;
    const auto p=body.centre;
    // Rebase the whole path together when the ship crosses a seam, including
    // any detached curl. Never interpolate across the middle of the arena.
    Vector2 shift{};
    if (bells && wraps) {
        const auto delta=p-centre;
        if (std::abs(delta.x)>gameWidth*.5f) shift.x=std::copysign(float(gameWidth),delta.x);
        if (yWrapping && std::abs(delta.y)>gameHeight*.5f) shift.y=std::copysign(float(gameHeight),delta.y);
        if (shift.x || shift.y) {
            centre+=shift;
            curl.origin+=shift;
            for (int i=0;i<bells;++i) {
                tip.bell[i]+=shift;
                for (auto& sample:history) sample.bell[i]+=shift;
            }
        }
    }
    if (dt>.25f || (bells && Vector2DistanceSqr(p,centre)>160*160)) *this={};

    curl.age+=dt;
    if (!reversing && roll.reversing()) {
        const float elapsed=flight::Roll::duration-roll.remaining;
        const auto apex=p+roll.reverseOffset(flight::Roll::apex)-roll.reverseOffset(elapsed);
        const float spin=std::remainder(roll.exitHeading-roll.entry,360.f);
        curl={apex,flight::forward(roll.entry),body.radius()*.78f,elapsed,std::copysign(1.f,spin)};
    } else if (flip) {
        // Dispatch changes heading in a single step. Let the old gas curl at
        // the turn, without connecting opposite nozzles through the hull.
        curl={bells ? centre : p,Vector2Negate(body.forward),body.radius()*.66f,dt+.12f,1};
        if (count) history[(head+history.size()-1)%history.size()].detached=true;
    }
    reversing=roll.reversing();
    centre=p;
    rear=Vector2Normalize({placement.m8,placement.m10});
    const int outlets=outletCount(id);
    Frame next;
    next.power=power;
    for (int i=0;i<outlets;++i) {
        auto nozzle=Vector3Transform(outlet(id,i),placement);
        next.bell[i]={nozzle.x,nozzle.z};
    }
    if (bells!=outlets) {
        bells=outlets;
        tip=next;
        fraction=0;
        count=0;
        return;
    }

    // At high frame rates the temporary tip bridges the gap to the newest
    // fixed sample. A snap reversal starts a new strip at the new nozzles.
    if (flip) tip=next;
    fraction+=dt;
    while (fraction+.000001f>=period) {
        fraction=std::max(0.f,fraction-period);
        const float blend=1.f-fraction/dt;
        auto& sample=history[head];
        sample.detached=false;
        for (int i=0;i<bells;++i) sample.bell[i]=Vector2Lerp(tip.bell[i],next.bell[i],blend);
        sample.power=Lerp(tip.power,next.power,blend);
        head=(head+1)%history.size();
        count=std::min(count+1,int(history.size()));
    }
    tip=next;
}

float EngineTrail::extent() const {
    float reach=curl.alive() ? Vector2Distance(centre,curl.origin)+curl.radius*1.65f : 0.f;
    for (int i=0;i<count;++i) for (int j=0;j<bells;++j) {
        const auto d=past(i).bell[j]-centre;
        reach=std::max({reach,std::abs(d.x)+9.f,std::abs(d.y)+9.f});
    }
    return reach;
}

namespace {
// A narrow luminous core with a soft falloff to each side. Adjacent spans
// share both edges, which avoids gaps and bright overlapping line caps.
struct Knot { Vector2 p,edge; float light; };
void ribbon(Knot a,Knot b,Color tint) {
    auto point=[&](Knot k,float side,float intensity) {
        const auto p=k.p+k.edge*side;
        const auto alpha=static_cast<unsigned char>(255*std::clamp(intensity*k.light,0.f,1.f));
        rlColor4ub(tint.r,tint.g,tint.b,alpha);
        rlVertex2f(p.x,p.y);
    };
    auto band=[&](float l,float r,float al,float ar) {
        point(a,l,al); point(b,l,al); point(b,r,ar);
        point(b,r,ar); point(a,r,ar); point(a,l,al);
    };
    band(1,.27f,0,.37f);
    band(.27f,0,.37f,1);
    band(0,-.27f,1,.37f);
    band(-.27f,-1,.37f,0);
}

Vector2 normal(Vector2 d) { return Vector2Normalize({-d.y,d.x}); }

// The front of a vortex is more luminous than the receding side. The two
// wisps wind out of phase and dissipate in place as the pilot flies away.
void drawCurl(const EngineTrail::Curl& curl,Vector2 offset,Color tint,float opacity) {
    const float t=curl.age;
    const float arc=std::clamp((t-.065f)/.32f,0.f,1.f);
    if (arc<=0) return;
    const auto right=Vector2{-curl.axis.y,curl.axis.x}*curl.spin;
    const float fade=opacity*std::min(1.f,(.96f-t)/.54f);
    for (int strand=0;strand<2;++strand) {
        const float size=curl.radius*(.74f+.42f*t-.14f*strand);
        const auto mid=curl.origin+offset+curl.axis*(size*.46f);
        Knot last{};
        constexpr int segments=48;
        for (int i=0;i<=segments;++i) {
            const float u=float(i)/segments;
            const float a=2*PI*(arc*u*.99f+.11f*t+.076f*strand);
            const float x=std::sin(a),y=-std::cos(a);
            const auto axis=right*x+curl.axis*(y*.74f);
            const auto tangent=right*std::cos(a)+curl.axis*(x*.74f);
            const float depth=.73f-.24f*y;
            const float taper=std::min(1.f,8*std::min(u,1-u));
            const float shimmer=1.f+.025f*std::sin(3*a-t*8);
            const auto centre=mid+axis*(size*shimmer);
            const float width=(strand ? 1.8f : 4.f)*(.64f+.66f*t)*depth;
            const Knot k{centre,normal(tangent)*width,fade*depth*taper*(strand ? .60f : 1.18f)};
            if (i) ribbon(last,k,tint);
            last=k;
        }
    }
}

void glint(Vector2 p,Vector2 axis,float width,Color c,float alpha) {
    const auto side=normal(axis)*width;
    ribbon({p-axis,side,0},{p,side,alpha},c);
    ribbon({p,side,alpha},{p+axis,side,0},c);
}
}

void drawJet(Vector2 start,Vector2 tip,float radius,Color tint,float opacity) {
    const auto side=normal(tip-start)*radius;
    const auto hot=ColorLerp(tint,WHITE,.78f);
    rlBegin(RL_TRIANGLES);
    const Knot base{start,side*.78f,opacity};
    const Knot throat{Vector2Lerp(start,tip,.23f),side*1.17f,opacity*.9f};
    ribbon(base,throat,tint);
    ribbon(throat,{tip,side*.24f,0},tint);
    ribbon({start,side*.64f,opacity},{Vector2Lerp(start,tip,.68f),side*.12f,0},hot);
    rlEnd();
}

void EngineTrail::draw(Vector2 copy,Color tint,int style,float opacity,float time,bool pilot) const {
    if (!bells || opacity<=0 || ((!count || !style) && !curl.alive())) return;
    const Vector2 offset=copy-centre;
    const bool embers=style==2,stars=style==3,vortex=style==4;
    const float life=!pilot ? .15f : style<0 ? .28f : .41f;
    const int strands=vortex ? 3 : style==1 ? 2 : 1;
    const auto hot=ColorLerp(tint,WHITE,.56f);
    rlBegin(RL_TRIANGLES);
    if (curl.alive()) drawCurl(curl,offset,tint,opacity);
    if (style) for (int j=0;j<bells;++j) {
        Knot previous[3]{};
        auto last=tip.bell[j]+offset;
        Vector2 side{};
        bool attached=true;
        int steps=0;
        for (int i=0;i<count;++i) {
            const auto& sample=past(i);
            const float age=fraction+i*period;
            const float f=age/life;
            auto p=sample.bell[j]+offset;
            if (sample.detached) {
                if (f>=1) break;
                attached=false;
                steps=0;
                last=p;
                continue;
            }
            // Close to the nozzle the jet leaves along its axis. Further
            // back the wake follows the world-space curve flown by the ship.
            if (attached && !reversing && age<.12f) {
                const auto d=sample.bell[j]-tip.bell[j];
                const float push=1-age/.12f;
                if (Vector2DotProduct(d,rear)>0) p+=(rear*Vector2Length(d)-d)*(push*push);
            }
            if (Vector2DistanceSqr(p,last)<.015f) continue;
            const auto n=normal(p-last);
            // A near hairpin can make the averaged tangent disappear.
            if (steps && Vector2DotProduct(side,n)<-.45f) steps=0;
            side=steps ? Vector2Normalize(side+n) : n;
            const float power=sample.power;
            const float alpha=opacity*std::max(0.f,1-f)*(1+.24f*f)*(.22f+.78f*power);
            const float width=(pilot ? 2.4f : 1.7f)*(.6f+power)*(1.f-.44f*f);
            if (embers || stars || vortex) {
                // Derive each fleck from its emission time. It stays with the
                // deposited gas and never consumes the combat random stream.
                const float phase=std::round((time-f*life)/period)*2.4f+j*4.1f;
                const auto drift=side*((1+f*7)*std::sin(phase));
                const float stretch=.76f+.25f*std::sin(phase*3);
                const auto spark=p+drift;
                if (embers) glint(spark,Vector2Normalize(p-last)*(3.7f*stretch),1.25f,tint,alpha*1.55f);
                else {
                    const float r=(stars?2.3f:1.24f)*stretch;
                    glint(spark,{r,0},1.06f,tint,alpha);
                    glint(spark,{0,r*1.4f},.92f,hot,alpha);
                }
            }
            for (int k=0;k<strands;++k) {
                const float phase=2*PI*k/strands+j*1.63f+f*(vortex?15.f:6.f)-time*(vortex?6.f:3.f);
                const float wave=strands>1 ? std::cos(phase)*f*(vortex?6.2f:3.8f) : 0;
                const float light=strands>1 ? .73f+.25f*std::sin(phase) : (embers || stars) ? .25f : .81f;
                const float radius=width*(strands>1 ? .76f : 1);
                const Knot current{p+side*wave,side*radius,light*alpha};
                if (!steps) previous[k]={last,side*radius,light*alpha};
                ribbon(previous[k],current,tint);
                previous[k]=current;
            }
            ++steps;
            last=p;
            if (f>=1) break;
        }
    }
    rlEnd();
}
}
