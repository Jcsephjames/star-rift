#pragma once
#include "fusionMounts.hpp"
#include <raylib.h>
#include <raymath.h>
#include <algorithm>
#include <cmath>

// World-space test animations. All positions are relative to the selected hull.
// No gameplay objects, timers, random state or per-frame texture uploads.
namespace fusion {
namespace fx {
constexpr Vector3 x{1,0,0}, y{0,1,0}, z{0,0,1};
constexpr Color mint{103,255,181,255}, ice{93,226,255,255}, violet{190,119,255,255},
                amber{255,177,55,255}, fire{255,87,26,255}, metal{41,51,66,255};
constexpr float tau = 2*PI;
inline Vector3 pos(Point p) { return {p.x,p.y,p.z}; }
inline float frac(float t) { return t-std::floor(t); }
inline float step(float a, float b, float t) {
    float u=std::clamp((t-a)/(b-a),0.f,1.f);
    return u*u*(3-2*u);
}
inline Vector3 polar(float a, float radius, Vector3 u=x, Vector3 v=z) {
    return (u*std::cos(a)+v*std::sin(a))*radius;
}
struct View {
    Vector3 right, up;
    explicit View(const Camera3D& camera) {
        const auto ahead=Vector3Normalize(camera.target-camera.position);
        right=Vector3Normalize(Vector3CrossProduct(ahead,camera.up));
        up=Vector3CrossProduct(right,ahead);
    }
};
inline void orb(Vector3 p, float r, Color color) {
    if (r>.002f) DrawSphereEx(p,r,5,10,color);
}
inline void streak(Vector3 a, Vector3 b, float r, Color c) {
    if (r>.001f && Vector3DistanceSqr(a,b)>1e-7f) DrawCylinderEx(a,b,r,r,5,c);
}
// Draw both faces so the wave remains visible when inspecting from below.
inline void arc(Vector3 p, float r, float width, Color c, float start=0,
                float sweep=tau, Vector3 u=x, Vector3 v=z) {
    if (r<=.002f || width<=.0001f || c.a==0) return;
    const int n=std::clamp(int(std::ceil(8*sweep)),3,52);
    const float inner=std::max(.0f,r-width);
    Vector3 points[106];
    for (int j=0; j<=n; ++j) {
        auto d=polar(start+sweep*j/n,1,u,v);
        points[2*j]=p+d*r;
        points[2*j+1]=p+d*inner;
    }
    DrawTriangleStrip3D(points,2*n+2,c);
    for (int j=0;j<=n;++j) std::swap(points[2*j],points[2*j+1]);
    DrawTriangleStrip3D(points,2*n+2,c);
}
inline void flash(Vector3 p, float r, Color c, const View& view) {
    if (r<.01f) return;
    orb(p,.32f*r,WHITE);
    streak(p-view.right*r,p+view.right*r,r*.03f,c);
    for (int n=1;n<=3;++n) orb(p,r*(.31f+.24f*n),Fade(c,.35f/n));
}
inline void burst(Vector3 p, float age, float radius, Color c, const View& view) {
    if (age<0 || age>=.85f) return;
    float k=age/.85f, fade=1-k, spread=radius*(1-fade*fade*fade);
    flash(p,radius*fade*fade,c,view);
    for (int i=0;i<33;++i) {
        Vector3 d=polar(i*2.4f,1)+y*(.8f*std::sin(7.f*i));
        Vector3 q=p+d*(spread*(.35f+frac(i*.73f)));
        streak(q,q+d*(.22f*fade),.036f*fade,i%4 ? c : WHITE);
        if (i%3==0) orb(p+(q-p)*.52f,fade*radius*(.11f+frac(i*.19f)*.16f),Fade(c,fade));
    }
    arc(p,spread*1.27f,fade*.042f,Fade(c,fade));
    arc(p,spread,fade*.027f,Fade(WHITE,fade*.7f),0,tau,view.right,view.up);
}
inline void fighter(const Model& model, Vector3 p, float scale, float angle) {
    if (scale>.001f && model.meshCount>0) DrawModelEx(model,p,y,angle,{scale,scale,scale},WHITE);
}

// A deployed trap attracts a flight of three. The purple core consumes them,
// whereas the cyan beacon keeps broadcasting until the instant of detonation.
inline void trap(const Mounts& m, float t, bool mine, const View& view, const Model& enemy) {
    const float launch=step(0,.53f,t), pull=step(.57f,1.63f,t);
    const Vector3 end{0,m.deck.y+.15f,std::max(4.1f,m.engine.z+1.42f)};
    auto p=Vector3Lerp(pos(m.deck)+y*.39f,end,launch)+y*(.72f*std::sin(PI*launch));
    if (t>=1.63f) { burst(end,t-1.63f,1.67f,mine ? violet : fire,view); return; }
    for (int i=0;i<3;++i) {
        float a=i*tau/3+.37f+(mine ? 2.27f*pull : .3f*t);
        float r=2.22f-(mine ? 2.22f : 1.39f)*pull;
        fighter(enemy,end+polar(a,r)+y*(.24f*std::sin(a)),.17f*launch*(mine ? 1-pull*pull : 1),90-a*RAD2DEG);
    }
    if (mine) {
        float open=step(.26f,.72f,t)*(1-step(1.33f,1.63f,t));
        float radius=.22f+.21f*open;
        orb(p,radius,{25,10,51,255});
        arc(p,radius+.044f,.048f,WHITE,0,tau,view.right,view.up);
        for (int i=0;i<3;++i) {
            for (int j=0;j<20;++j) {
                float a=i*tau/3+t*4.3f-j*.17f;
                float r=radius+open*(.087f+j*.071f);
                arc(p,r,open*(.089f-.003f*j),Fade(violet,open*(1-j*.04f)),a,.19f);
            }
        }
        for (int i=0;i<42;++i) {
            float u=frac(i*.38f-t*.82f), a=i*2.4f-u*2.8f;
            Vector3 q=p+polar(a,radius+u*open*1.69f)+y*(.39f*u*std::sin(i*3.f));
            streak(q,q+polar(a-.75f,.17f),.018f*open,i%4 ? violet : WHITE);
        }
    } else {
        DrawCylinder(p-y*.28f,.32f,.32f,.56f,10,metal);
        for (float h : {-.24f,.19f}) DrawCylinder(p+y*h,.34f,.34f,.065f,10,fire);
        streak(p,p+y*.67f,.06f,GRAY);
        Vector3 lamp=p+y*.67f;
        flash(lamp,.31f+.14f*std::sin(t*19),ice,view);
        for (int i=0;i<3;++i) {
            float u=frac(i/3.f+t*1.72f);
            arc(lamp+y*(.14f*u),.21f+u*1.62f,.035f,Fade(ice,1-u));
        }
    }
}
inline void boost(const Mounts& m, float t) {
    float power=step(0,.31f,t)*(1-step(1.97f,2.48f,t));
    if (power<.01f) return;
    for (int side : {1,-1}) {
        if (side<0 && m.singleEngine()) continue;
        Vector3 port=pos(m.engineFor(side))+z*.645f;
        DrawCylinderEx(port,port+z*(1.7f*power),.27f*power,0,10,WHITE);
        for (int i=0;i<92;++i) {
            float u=frac(i*.618f+t*(.83f+.25f*std::sin(5.f*i)));
            float spread=(.2f+.52f*u)*power*frac(i*.47f);
            Vector3 p=port+polar(i*2.4f,spread,x,y)+z*(u*3.55f*power);
            float width=(.066f+.15f*frac(i*.37f))*power*(1-.63f*u);
            Color c=u<.32f ? Color{255,234,118,255} : u<.6f ? amber : fire;
            DrawCylinderEx(p,p+z*(width*4.65f),width,0,6,Fade(c,1-u*u));
        }
        DrawCylinderEx(port,port+z*(2.27f*power),.46f*power,.08f,10,Fade(amber,.38f));
    }
}
inline void ram(const Mounts& m, float t, const View& view, const Model& enemy) {
    const Vector3 contact=pos(m.bow())+Vector3{0,.25f,-.46f};
    const float dt=t-.62f, radius=std::clamp(m.span*.89f,2.06f,3.24f);
    if (dt<0) fighter(enemy,contact+z*(dt*3.8f-.35f),.19f*step(0,.19f,t),180);
    else burst(contact,dt,1.02f,amber,view);
    Vector3 p=contact+z*radius;
    for (int i=0;i<3;++i)
        arc(p+y*(i*.127f),radius+.13f,.064f,Fade(amber,(1-step(.61f,1.39f,t))*.85f),PI+.32f,PI-.64f);
    if (dt<=0) return;
    float s=step(0,.17f,dt)*(1-step(1.4f,1.86f,dt));
    for (int j=0;j<6;++j) {
        float a=j*tau/6+dt*2.61f, r=radius+.97f*step(0,.63f,dt);
        auto q=p+polar(a,r);
        arc(p,r,.033f,Fade(amber,s*.78f),a-.76f,.58f);
        orb(q,.09f*s,WHITE);
        for (int i=0;i<3;++i) {
            float angle=i*tau/3+t*12;
            arc(q,.29f*s,.112f*s,amber,angle,1.33f);
            streak(q+polar(angle,.15f*s),q+polar(angle+1.33f,.34f*s),.028f*s,WHITE);
        }
    }
}
inline void rail(const Mounts& m, float t, const View& view, const Model& enemy) {
    const Vector3 p=pos(m.bow())+Vector3{0,.2f,-1.7f};
    float charge=step(0,.8f,t), dt=t-.8f;
    for (int i=0;i<3;++i) {
        float d=.98f+1.19f*i, hit=dt-d/14;
        Vector3 target=p-z*d;
        if (hit<0) fighter(enemy,target+x*(hit*(i%2 ? 1.55f : -1.55f)),.15f*step(0,.2f,t),180);
        else burst(target,hit,.77f,fire,view);
    }
    if (dt<0) {
        for (int j=0;j<29;++j) {
            float u=frac(j*.58f-1.6f*t);
            Vector3 d=polar(j*2.4f+t*1.9f,.18f+u*1.16f,view.right,view.up);
            streak(p+d,p+d*.78f,.021f*charge,j%4 ? ice : WHITE);
        }
        flash(p,charge*.77f,ice,view);
    } else {
        float power=1-step(.44f,1.48f,dt), length=std::min(6.f,dt*14);
        if (power<.01f || length<.001f) return;
        auto end=p-z*length;
        streak(p,end,.097f*power,WHITE);
        streak(p,end,.176f*power,Fade(ice,.6f));
        streak(p,end,.29f*power,Fade(ice,.21f));
        for (int j=0;j<5;++j) {
            float u=frac(dt*1.79f+j*.2f);
            arc(p-z*(length*u),power*(.44f-.19f*u),.035f,Fade(ice,power),0,tau,x,y);
        }
        flash(p,power*.85f,ice,view);
    }
}
inline void salvage(const Mounts& m, float t, const View& view) {
    auto p=pos(m.nose)+y*.26f;
    float power=step(0,.19f,t)*(1-step(2.12f,2.5f,t));
    for (int j=0;j<28;++j) {
        float u=frac(t*.83f+j*.38f), v=1-u;
        auto q=p+polar(j*2.4f+t,1.73f*v,x,y)-z*(2.31f*v);
        float s=.18f*power*std::sin(PI*u);
        DrawCube(q,s,.55f*s,s*1.29f,j%3 ? amber : LIGHTGRAY);
        streak(q,q+(q-p)*.08f,.018f*power,Fade(mint,.64f));
    }
    flash(p,.51f*power,mint,view);
    for (int j=0;j<6;++j) {
        float u=frac(j*.38f+t*.9f);
        auto q=pos(m.wingFor(j%2 ? 1 : -1))+y*(.48f+u*1.95f)+z*(.5f*std::sin(5.f*j));
        float r=.21f*power*std::sin(PI*u);
        for (auto axis : {view.right,view.up}) streak(q-axis*r,q+axis*r,.32f*r,mint);
    }
}
inline void volley(const Mounts& m, float t, float time, const View& view) {
    for (int side : {-1,1}) for (int i=0;i<4;++i) {
        float dt=t-.19f*i-(side==1 ? .16f : 0.f);
        if (dt<=0) continue;
        Vector3 launch{side*(m.span+.45f),m.deck.y+1+.14f*std::sin((time-dt)*3+side),-1.55f};
        auto path=[&](float u) {
            float bend=std::sin(PI*u);
            return launch+Vector3{side*(.78f*bend-1.74f*u*u),(.35f*i-.39f)*bend-.6f*u,-3.12f*u};
        };
        if (dt>=1.08f) { burst(path(1),dt-1.08f,.5f,amber,view); continue; }
        const float u=dt/1.08f;
        auto p=path(u), d=Vector3Normalize(p-path(u-.01f));
        DrawCylinderEx(p,p+d*.21f,.066f,0,6,fire);
        streak(p,p-d*.19f,.052f,WHITE);
        orb(p-d*.21f,.082f,amber);
        for (int j=1;j<=13;++j) {
            float f=u-j*.024f;
            if (f>=0) streak(path(f),path(f+.024f),.025f+.003f*j,Fade(j<4 ? amber : LIGHTGRAY,(14-j)/17.f));
        }
    }
}
} // namespace fx

inline void drawEffects(int recipe, const Mounts& m, float age, float time,
                        const Camera3D& camera, const Model& enemy) {
    if (age<0 || age>=2.5f) return;
    const fx::View view(camera);
    switch (recipe) {
        case 0: case 5: fx::trap(m,age,recipe==0,view,enemy); break;
        case 1: fx::boost(m,age); break;
        case 2: fx::ram(m,age,view,enemy); break;
        case 3: fx::rail(m,age,view,enemy); break;
        case 4: fx::salvage(m,age,view); break;
        case 6: fx::volley(m,age,time,view); break;
    }
}
} // namespace fusion
