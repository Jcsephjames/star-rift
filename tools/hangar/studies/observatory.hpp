#pragma once
#include "../fleetBay.hpp"

namespace hangarPreview::studies {
namespace observatoryArt {
using bay::vertex;
using fusion::rig::beam;
constexpr Color midnight{13,20,39,255}, graphite{33,44,66,255}, silver{105,130,156,255};
constexpr Color ice{167,213,250,255}, violet{160,148,246,255}, pearl{181,193,211,255};

// Build the planet, its atmosphere and both halves of the rings in a shared
// orbital plane. At this distance the entire system moves as one under parallax.
inline void horizon(float time) {
    constexpr float sky=-55;
    constexpr float cx=-10.2f,cy=-3.05f,radius=8.9f;
    auto at=[](float x,float y,Color c){ vertex(x,y,sky,c); };
    auto orbital=[&](float x,float y,Color c) {
        at(cx+.9701f*x-.2425f*y,cy+.2425f*x+.9701f*y,c);
    };
    rlDisableDepthMask();
    rlBegin(RL_QUADS);
    at(-98,42,{2,4,18,255}); at(-98,-47,{49,42,98,255});
    at(98,-47,{24,50,90,255}); at(98,42,{3,5,20,255});
    rlEnd();
    crew::glow({-9,-2,sky},{30,0,0},{0,19,0},{86,64,158,147});
    crew::glow({18,-5,sky},{24,0,0},{0,12,0},{56,78,149,106});
    unsigned seed=5310;
    auto next=[&]() {
        seed=seed*1664525u+1013904223u;
        return float(seed>>8)/16777216.f;
    };
    rlBegin(RL_QUADS);
    for(int i=0;i<730;i++) {
        const float x=next()*132-66,y=next()*43-20;
        float r=.013f+.036f*next();
        const float intensity=.36f+.4f*next()+.14f*sinf(time*.75f+x*1.15f);
        const Color c=ColorLerp(graphite,i%3?ice:pearl,intensity);
        at(x-r,y,c);at(x,y-r,c);at(x+r,y,c);at(x,y+r,c);
    }
    // Soft atmospheric falloff outside the limb, with a brighter sunward arc.
    constexpr int segments=112;
    for(int i=0;i<segments;i++) {
        float a=2*PI*i/segments,b=2*PI*(i+1)/segments;
        for(int j=0;j<3;j++) {
            const float radii[]={radius,radius+.23f,radius+1.3f,radius+4.1f};
            constexpr Color tint[]={{178,192,255,224},{145,136,255,162},{113,91,250,54},{82,53,218,0}};
            auto limb=[&](float t,int k) {
                Color c=tint[k];
                c.a=static_cast<unsigned char>(c.a*(.42f+.58f*std::max(0.f,sinf(t+.55f))));
                orbital(radii[k]*cosf(t),radii[k]*sinf(t),c);
            };
            limb(a,j);limb(a,j+1);limb(b,j+1);limb(b,j);
        }
    }
    auto rings=[&](float start) {
        struct Stripe{float r; Color c;};
        constexpr Stripe edges[]={
            {11.2f,{143,136,236,0}},{12.3f,{142,147,242,92}},
            {13.1f,{191,178,255,153}},{13.5f,{164,156,233,62}},
            {14.4f,{227,212,250,185}},{15.9f,{201,190,253,124}},
            {16.1f,{136,139,238,15}},{16.6f,{162,169,239,35}},
            {16.74f,{218,218,255,193}},{17.6f,{145,147,244,100}},
            {18.7f,{157,156,237,30}},{19.f,{202,216,255,156}},
            {19.2f,{158,173,234,0}}};
        for(int i=0;i<80;i++) {
            const float a=start+i*PI/80,b=start+(i+1)*PI/80;
            auto point=[&](float t,const Stripe& s){orbital(s.r*cosf(t),.155f*s.r*sinf(t),s.c);};
            for(unsigned j=1;j<std::size(edges);++j) {
                point(a,edges[j-1]);point(a,edges[j]);point(b,edges[j]);point(b,edges[j-1]);
            }
        }
    };
    rings(0);

    // Elliptical latitude bands turn slowly under the day/night terminator.
    constexpr int rows=26;
    auto surface=[&](float r,float t) {
        const float x=r*cosf(t),y=r*sinf(t),z=sqrtf(std::max(0.f,1-r*r));
        const float wave=y+.042f*sinf(6*x+.07f*time+3*y)+.072f*z;
        float cloud=.5f+.32f*sinf(22*wave)+.18f*sinf(49*wave+3*x);
        Color paint=ColorLerp({78,78,186,255},{168,123,223,255},cloud);
        const float sun=Clamp(.5f*x+.77f*y+.24f*z,0,1);
        Color c=ColorLerp({16,19,62,255},paint,sqrtf(sun));
        const float rim=r*r*r*r*r;
        c=ColorLerp(c,{119,148,251,255},.38f*rim);
        c=ColorLerp(c,{219,235,255,255},(.30f+.70f*sun)*rim*rim*rim*rim*rim);
        orbital(x*radius,y*radius,c);
    };
    for(int j=0;j<rows;j++) {
        const float a=sinf((PI/2)*j/rows),b=sinf((PI/2)*(j+1)/rows);
        for(int i=0;i<segments;i++) {
            const float u=i*2*PI/segments,v=(i+1)*2*PI/segments;
            surface(a,u);surface(b,u);surface(b,v);surface(a,v);
        }
    }
    rings(PI);
    rlEnd();
    BeginBlendMode(BLEND_ADDITIVE);
    for (auto p:{Vector3{10.7f,3.4f,sky},Vector3{24,-2.7f,sky},Vector3{-25.7f,1.45f,sky}}) {
        crew::glow(p,{.47f,0,0},{0,.5f,0},{164,191,255,110});
        crew::glow(p,{.75f,0,0},{0,.055f,0},{180,200,245,205});
        crew::glow(p,{.045f,0,0},{0,.53f,0},{174,220,253,190});
    }
    EndBlendMode();
    rlEnableDepthMask();
}

// The promenade and the window frame follow two concentric curves. The break
// in the centre rail is wide enough for the approach to the landing pad.
inline Vector3 arc(float a,float y,float r=9.6f) {
    return {r*sinf(a),y,1.42f-r*cosf(a)};
}
inline void gallery(float time,float growth,Color accent) {
    using fusion::rig::box;
    const Color strip=ColorLerp(ice,accent,.28f);
    for(int i=-18;i<18;i++) {
        const float a=.085f*i,b=.085f*(i+1);
        beam(arc(a,.115f),arc(b,.115f),.42f,.23f,graphite);
        beam(arc(a,.23f,9.54f),arc(b,.23f,9.54f),.24f,.055f,silver);
        beam(arc(a,4.96f),arc(b,4.96f),.75f,.46f,graphite);
        beam(arc(a,4.72f,9.37f),arc(b,4.72f,9.37f),.095f,.075f,pearl);
        if(i>=-4 && i<4)continue;
        beam(arc(a,.16f,8.88f),arc(b,.16f,8.88f),1.42f,.32f,graphite);
        beam(arc(a,.295f,8.88f),arc(b,.295f,8.88f),1.44f,.064f,silver);
        beam(arc(a,.19f,8.15f),arc(b,.19f,8.15f),.04f,.05f,strip);
        beam(arc(a,.79f,8.24f),arc(b,.79f,8.24f),.052f,.041f,pearl);
        beam(arc(a,.57f,8.24f),arc(b,.57f,8.24f),.024f,.02f,silver);
        if(i%2==0 || i==-5) {
            float u=i==-5?b:a;
            beam(arc(u,.315f,8.24f),arc(u,.8f,8.24f),.051f,.044f,graphite);
        }
    }
    for(float side:{-1.f,1.f}) {
        for (float angle:{.68f,1.12f,1.52f}) {
            const float a=side*angle;
            auto rib=[&](float t,float inset) {
                return arc(a-side*.095f*t*t,.18f+4.73f*t,9.52f-.9f*t*t-inset);
            };
            for (int i=0;i<10;i++) {
                const float u=.1f*i,v=.1f*(i+1);
                beam(rib(u,0),rib(v,0),.45f,.46f,graphite);
                beam(rib(u,.20f),rib(v,.20f),.215f,.105f,silver);
                if(i>=2&&i<9)beam(rib(u,.26f),rib(v,.26f),.041f,.033f,ice);
            }
            box(arc(a,.60f,9.41f),.57f,.83f,.56f,graphite);
        }
        // An overlooking navigation console and a walking watch crew.
        const float a=side*.825f;
        const Vector3 pos=arc(a,.33f,8.85f);
        rlPushMatrix();
        rlTranslatef(pos.x,pos.y,pos.z);
        rlRotatef(-a*RAD2DEG,0,1,0);
        box({0,.17f,0},.69f,.34f,.37f,midnight);
        box({0,.37f,0},.97f,.12f,.42f,pearl);
        box({0,.44f,0},.82f,.022f,.32f,side<0?strip:violet);
        if (growth>.28f) {
            box({0,.59f,-.14f},.79f,.28f,.055f,midnight);
            for(int i=0;i<10;i++) {
                const float value=.097f+.063f*sinf(time*1.2f+2.8f*i+.48f*side);
                box({i*.067f-.301f,.49f+value/2,-.105f},.042f,value,.015f,i<7?strip:violet);
            }
        }
        rlPopMatrix();
        if(growth>.13f || side<0) {
            const float clock=.37f*time+side, step=.13f*sinf(clock);
            const float angle=side*(.54f+step);
            crew::engineer(arc(angle,.33f,8.83f),angle+copysignf(PI/2,side*cosf(clock)),
                           24*sinf(clock),fabsf(cosf(clock)),side<0?ice:crew::orange,0,{},false);
        }
        if(growth>(side>0?.47f:.74f))
            crew::engineer(arc(a,.33f,8.49f),PI-a+.2f*sinf(time*.65f),0,0,
                           side>0?pearl:accent,.57f,pos,false);
    }
}

inline void deck(Texture floor,Color accent) {
    DrawCube({0,-.19f,0},26,.36f,18,midnight);
    for(int i=-3;i<3;++i)for(int j=-2;j<2;++j){
        const float x=i*4.f,z=j*4.f;
        bay::panel(floor,{x,0,z},{x,0,z+4},{x+4,0,z+4},{x+4,0,z},{141,165,210,255});
    }
    // Radial grooves echo the window arc, with narrow inset strips under glass.
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    for(float r:{3.05f,3.16f,4.85f,6.90f}) {
        for(int i=0;i<160;i++) {
            const float a=i*PI/80,b=(i+1)*PI/80;
            const bool lit=r>4 && (i%20)<6;
            const float w=lit?.024f:.010f;
            const auto c=lit?ColorLerp(violet,accent,r<5?.66f:.11f):graphite;
            auto point=[&](float u,float radius) {
                vertex(radius*sinf(u),.012f,radius*cosf(u),c);
            };
            point(a,r-w);point(a,r+w);point(b,r+w);point(b,r-w);
        }
    }
    rlEnd();
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    for(float side:{-1.f,1.f}) {
        crew::glow({4.22f*side,.018f,-1.13f},{2.7f,0,0},{0,0,-4.8f},{103,126,235,48});
        crew::glow({3.48f*side,.022f,-4.6f},{2.5f,0,0},{0,0,-3.5f},{144,127,227,53});
    }
    EndBlendMode();
    rlEnableDepthMask();
}
} // namespace observatoryArt

inline void observatory(float time,float growth,Color accent,Texture /*wall*/,Texture floor) {
    observatoryArt::horizon(time);
    observatoryArt::deck(floor,accent);
    observatoryArt::gallery(time,growth,accent);
}
} // namespace hangarPreview::studies
