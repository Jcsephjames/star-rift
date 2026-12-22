#pragma once
#include "fusionMounts.hpp"
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace fusion {
struct Recipe {
    const char *name, *first, *second, *effect;
    Color colour;
    float yaw, pitch;
};

// No hull ID or faction is part of a recipe. Angles are starting views, in degrees.
inline constexpr std::array<Recipe,7> recipes{{
    {"Singularity Mine", "Gravity Well", "Proximity Mines", "Pulls fighters into a mine, then implodes.", {197,151,255,255}, 56, 32},
    {"Solar Engine", "Overdrive Boost", "Flamethrower Exhaust", "Boost leaves a widening trail of fire.", {255,158,69,255}, 136, 33},
    {"Juggernaut", "Orbital Blades", "Impact Shield", "A shielded ram releases spinning blades.", {255,206,88,255}, 26, 39},
    {"Rail Cannon", "Plasma Laser", "Sniper Laser", "Charge a shot that pierces a line of fighters.", {97,225,255,255}, 43, 32},
    {"Salvage Bay", "Repair Drones", "Scrap Drone", "Collected scrap repairs your hull.", {102,243,179,255}, 37, 35},
    {"Trojan Beacon", "Decoy Beacon", "Bomb Bay", "The decoy explodes when its signal ends.", {255,119,103,255}, 46, 31},
    {"Carrier Group", "Interceptor Deployment", "Missile Swarm", "Both escorts fire their own guided missiles.", {114,183,255,255}, 41, 35}
}};

namespace rig {
constexpr Vector3 X{1,0,0}, Y{0,1,0}, Z{0,0,1};
constexpr Color iron{41,54,66,255}, steel{104,124,138,255}, black{16,27,36,255},
    ivory{248,232,194,255}, brass{223,151,73,255}, bronze{144,84,48,255},
    red{236,72,48,255}, cyan{89,237,255,255}, mint{104,255,191,255}, ember{255,153,44,255};
inline Vector3 pos(Point p) { return {p.x,p.y,p.z}; }
inline Vector3 radial(float a) { return {cosf(a),0,sinf(a)}; }
inline float ease(float a, float b, float x) {
    float u=Clamp((x-a)/(b-a),0,1);
    return u*u*(3-2*u);
}

// Flat shading keeps the metalwork legible against the hulls' baked panel textures.
inline void panel(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color colour) {
    Vector3 normal=Vector3Normalize(Vector3CrossProduct(b-a,c-a));
    float shade=.64f+.36f*fabsf(Vector3DotProduct(normal,{.38f,.84f,-.39f}));
    if (colour.b>205 || (colour.r==255 && colour.g>130)) shade=1;
    rlColor4ub(colour.r*shade,colour.g*shade,colour.b*shade,255);
    for (Vector3 p : {a,b,c,c,d,a}) rlVertex3f(p.x,p.y,p.z);
}

inline void beam(Vector3 a, Vector3 b, float width, float height, Color colour, float taper=1) {
    if (Vector3DistanceSqr(a,b)<.000001f || width<.001f) return;
    const Vector3 dir=Vector3Normalize(b-a);
    const Vector3 u=Vector3Normalize(Vector3CrossProduct(fabsf(dir.y)>.98f?X:Y,dir))*width;
    const Vector3 v=Vector3CrossProduct(dir,Vector3Normalize(u))*height;
    Vector3 prev=u*.34f+v*.5f;
    constexpr Vector2 corners[]={{.5f,.32f},{.5f,-.32f},{.34f,-.5f},{-.34f,-.5f},
                                 {-.5f,-.32f},{-.5f,.32f},{-.34f,.5f},{.34f,.5f}};
    rlBegin(RL_TRIANGLES);
    for (auto corner : corners) {
        Vector3 d=u*corner.x+v*corner.y;
        panel(a+prev,a+d,b+d*taper,b+prev*taper,colour);
        panel(a,a+prev,a+d,a,colour);
        panel(b,b+d*taper,b+prev*taper,b,colour);
        prev=d;
    }
    rlEnd();
}
inline void box(Vector3 p, float w, float h, float length, Color c) {
    beam(p-Z*(length*.5f),p+Z*(length*.5f),w,h,c);
}
inline void drum(Vector3 p, float r, float h, Color c) {
    DrawCylinderEx(p-Y*(h*.5f),p+Y*(h*.5f),r,r,12,c);
}
inline void mount(Vector3 p, float r, Color c) {
    drum(p,r,.14f,iron);
    drum(p+Y*.086f,r*.88f,.06f,brass);
    drum(p+Y*.135f,r*.73f,.05f,c);
    drum(p+Y*.18f,r*.59f,.06f,steel);
}
inline void arc(Vector3 p, float radius, float width, float height, Color c,
                float start=0, float sweep=2*PI, Vector3 u=X, Vector3 v=Z) {
    if (radius<=.005f) return;
    Vector3 up=Vector3CrossProduct(u,v)*(.5f*height);
    Vector3 old=u*cosf(start)+v*sinf(start);
    int count=std::max(3,int(ceilf(7*sweep)));
    rlBegin(RL_TRIANGLES);
    for (int i=1;i<=count;++i) {
        float phase=start+sweep*i/count;
        Vector3 dir=u*cosf(phase)+v*sinf(phase);
        Vector3 a=p+old*radius,b=p+dir*radius,d=p+old*(radius-width),e=p+dir*(radius-width);
        panel(a+up,b+up,e+up,d+up,c);
        panel(a-up,b-up,e-up,d-up,c);
        panel(a+up,b+up,b-up,a-up,c);
        panel(d+up,e+up,e-up,d-up,c);
        if (i==1) panel(a+up,d+up,d-up,a-up,c);
        if (i==count) panel(b+up,e+up,e-up,b-up,c);
        old=dir;
    }
    rlEnd();
}

struct Rig {
    const Mounts& m;
    Color accent;
    float time, join, deploy;
    const Model& escort;

    Vector3 lift(Vector3 from, Vector3 to) const {
        return Vector3Lerp(from,to,join)+Y*(.72f*sinf(PI*join));
    }

    void singularity() const {
        Vector3 core=pos(m.deck)+Y*.82f;
        for (int side : {-1,1}) {
            Vector3 a=pos(m.wingFor(side));
            Vector3 centre=lift(a+Y*.42f-X*(side*.53f),core);
            beam(a,centre+X*(side*.94f),.24f,.22f,iron);
            beam(a+Y*.08f,centre+X*(side*.94f)+Y*.06f,.10f,.10f,brass);
            float start=side==1 ? -PI*.5f : PI*.5f;
            arc(centre,1.05f,.23f,.19f,iron,start+.03f,PI-.06f);
            for (int i=0;i<4;++i) {
                float angle=start+.06f+i*PI/4;
                arc(centre+Y*.09f,1.04f,.17f,.07f,i%2?brass:steel,angle,.66f);
                arc(centre,.83f,.07f,.105f,accent,angle,.72f);
            }
            for (int i=0;i<2;++i) {
                Vector3 p=a+Z*(.25f-.58f*i);
                mount(p,.26f,bronze);
                DrawSphereEx(p+Y*.29f,.19f,6,9,iron);
                drum(p+Y*.29f,.21f,.07f,accent);
                drum(p+Y*.46f,.09f,.07f,accent);
            }
        }
        if (deploy<.01f) return;
        Vector3 axis=radial(time*.9f);
        arc(core,.81f*deploy,.075f*deploy,.09f,brass,0,2*PI,axis,Y);
        arc(core,.71f*deploy,.044f*deploy,.052f,accent,0,2*PI,axis,Y);
        DrawSphereEx(core,.49f*deploy,10,18,{27,9,54,255});
        arc(core,.69f*deploy,.16f*deploy,.06f,accent,0,2*PI,X,Vector3Normalize(Z+Y*.33f));
    }

    void solar() const {
        for (int side : {1,-1}) {
            if (side<0 && m.singleEngine()) break;
            Vector3 end=pos(m.engineFor(side));
            Vector3 base=end-Z*.25f;
            Vector3 p=lift(pos(m.wingFor(side))+Y*.3f+Z*.68f,base);
            beam(base,p,.26f,.19f,iron);
            DrawCylinderEx(p-Z*.61f,p+Z*.59f,.414f,.55f,14,iron);
            for (int i=0;i<4;++i) {
                Vector3 a=p+Z*(i*.21f-.42f);
                DrawCylinderEx(a,a+Z*.094f,.49f+.028f*i,.50f+.028f*i,14,i%2?brass:red);
            }
            Vector3 bell=p+Z*.6f;
            DrawCylinderEx(bell-Z*.20f,bell+Z*.1f,.613f,.54f,14,bronze);
            for (int i=0;i<4;++i) {
                Vector3 q=bell+Z*(.1f+.048f*i);
                float r=.55f-i*.105f;
                DrawCylinderEx(q,q+Z*.054f,r,r,14,i==0?iron:i==1?red:i==2?ember:ivory);
            }
            for (int i=0;i<10;++i) {
                float a=i*PI/5+time*.32f;
                Vector3 d{cosf(a),sinf(a),0};
                Vector3 hinge=bell+d*.56f;
                Vector3 tip=bell+d*(.61f+.21f*deploy)+Z*(.16f+.34f*deploy);
                beam(hinge-Z*.34f,hinge,.18f,.15f,steel);
                beam(hinge,tip,.18f,.14f,i%2?brass:ivory,.64f);
                beam(hinge-d*.10f,tip-d*.086f,.11f,.057f,ember,.74f);
            }
        }
    }

    void blades() const {
        Vector3 nose=pos(m.bow())+Y*.25f;
        float radius=std::clamp(m.span*.89f,2.06f,3.24f);
        Vector3 hub=nose+Z*(radius-.46f);
        for (int side : {-1,1}) {
            Vector3 a=pos(m.wingFor(side));
            Vector3 p=lift(a+Y*.14f,hub+Vector3{side*radius*.55f,.18f,-radius*.66f});
            beam(a,p,.34f,.20f,brass);
            beam(a+Y*.08f,p+Y*.09f,.23f,.14f,steel);
            mount(p,.39f,accent);
            Vector3 o=p+Y*.27f;
            drum(o,.28f,.15f,brass);
            drum(o+Y*.094f,.19f,.09f,iron);
            drum(o+Y*.153f,.128f,.05f,accent);
            for (int i=0;i<3;++i) {
                float a=time*2.26f+side+2*PI*i/3;
                float r=.42f+.20f*deploy;
                arc(o,r,.16f,.114f,steel,a,1.42f);
                arc(o+Y*.05f,r+.05f,.072f,.08f,accent,a,1.56f);
                beam(o+radial(a)*.16f,o+radial(a+.45f)*(r-.07f),.16f,.09f,iron);
            }
        }
        for (int i=0;i<6;++i) {
            float a=PI+(i+.05f)*PI/6;
            float r=radius*deploy;
            arc(hub,r,.20f*deploy,.31f,steel,a,.46f);
            arc(hub+Y*.14f,r+.01f,.15f*deploy,.085f,brass,a,.46f);
            arc(hub+Y*.07f,r+.059f,.067f*deploy,.124f,accent,a,.46f);
        }
    }

    void rail() const {
        Vector3 nose=pos(m.bow())+Y*.20f;
        for (int side : {-1,1}) {
            Vector3 hinge=pos(m.wingFor(side));
            Vector3 p=lift(hinge+Y*.23f,nose+Z*1.39f+X*(side*.55f));
            Color light=side==1?accent:ColorLerp(ember,accent,ease(.55f,1,join));
            mount(hinge,.29f,light);
            beam(hinge+Y*.08f,p,.215f,.19f,iron);
            beam(hinge+Y*.16f,p+Y*.104f,.089f,.092f,brass);
            box(p,.54f,.46f,1.09f,iron);
            box(p+Y*.216f,.435f,.158f,.92f,ivory);
            for (int i=0;i<4;++i) box(p+Y*.301f+Z*(i*.125f-.09f),.3f,.044f,.067f,i?steel:light);
            Vector3 breech=p-Z*.47f;
            DrawCylinderEx(breech,breech-Z*.75f,.242f,.197f,12,bronze);
            for (int i=0;i<7;++i) {
                Vector3 coil=breech-Z*(.062f+i*.105f);
                DrawCylinderEx(coil,coil-Z*.065f,.244f,.244f,12,i%3?light:brass);
            }
            Vector3 tip=breech-Z*Lerp(side>0?.91f:1.38f,2.44f,deploy);
            Vector3 base=breech-Z*.69f;
            beam(base,tip,.29f,.331f,iron,.81f);
            beam(base+Y*.149f,tip+Y*.145f,.19f,.054f,steel);
            beam(base-X*(side*.14f),tip-X*(side*.14f),.068f,.21f,light);
            for (int j=1;j<5;++j) {
                Vector3 rib=Vector3Lerp(base,tip,j*.189f);
                box(rib,.344f,.364f,.096f,j==4?brass:steel);
                box(rib+Y*.187f,.20f,.019f,.074f,light);
            }
            box(tip,.39f,.42f,.32f,steel);
            box(tip-Z*.09f,.403f,.44f,.16f,iron);
            box(tip-Z*.174f,.23f,.237f,.034f,light);
        }
        if (deploy<.01f) return;
        box(nose,1.05f*deploy,.46f,.69f,iron);
        for (int i=-1;i<=1;++i) box(nose+Z*(i*.224f),1.13f*deploy,.51f,.088f,i?brass:accent);
        DrawCylinderEx(nose-Z*.23f,nose-Z*.69f,.28f*deploy,.19f*deploy,12,steel);
        DrawCylinderEx(nose-Z*.67f,nose-Z*(.68f+deploy),.136f*deploy,.059f*deploy,12,accent);
        for (int i=0;i<4;++i) {
            float angle=time*1.96f+i*PI/2;
            arc(nose-Z*.91f,.44f*deploy,.079f*deploy,.087f,brass,angle,1.17f,X,Y);
            arc(nose-Z*.98f,.41f*deploy,.038f*deploy,.041f,accent,angle,1.31f,X,Y);
        }
    }


    void salvage() const {
        Vector3 intake=pos(m.nose)+Y*.26f;
        for (int side : {-1,1}) {
            Vector3 a=pos(m.wingFor(side));
            Vector3 p=lift(a+Y*.13f,a-X*(side*.27f)+Y*.20f);
            box(p,.76f,.27f,1.35f,iron);
            box(p+Y*.17f,.70f,.14f,1.23f,ivory);
            box(p+Y*.25f,.52f,.056f,.88f,{23,119,95,255});
            box(p+Y*.29f,.37f,.035f,.109f,mint);
            box(p+Y*.29f,.11f,.035f,.39f,mint);
            Vector3 f=lift(a-Z*.73f+Y*.12f,intake+X*(side*.65f));
            beam(p,f,.214f,.16f,brass);
            beam(p+Y*.10f,f+Y*.10f,.112f,.085f,steel);
            box(f,.32f,.55f,.97f,iron);
            box(f+Y*.28f,.25f,.12f,.83f,ember);
            Vector3 drone=p+Vector3{side*deploy,.51f+deploy*(.85f+.17f*sinf(time*3+side)),
                                    -deploy*(.77f+.51f*cosf(time*1.67f+side))};
            drum(drone,.31f,.21f,iron);
            drum(drone+Y*.14f,.29f,.10f,ivory);
            box(drone+Y*.201f,.35f,.04f,.11f,{15,123,92,255});
            box(drone+Y*.201f,.11f,.04f,.35f,{15,123,92,255});
            for (int s : {-1,1}) {
                auto engine=drone+X*(s*.32f);
                drum(engine,.114f,.24f,brass);
                drum(engine-Y*.14f,.087f,.063f,mint);
            }
        }
        if (deploy<.01f) return;
        for (int n : {-1,1}) {
            Vector3 axle=intake+Y*(n*.155f);
            DrawCylinderEx(axle-X*(.62f*deploy),axle+X*(.62f*deploy),.137f,.137f,10,bronze);
            for (int i=-3;i<=3;++i) {
                auto p=axle+X*(i*deploy*.15f);
                DrawCylinderEx(p-X*.05f,p+X*.05f,.164f,.164f,9,i?steel:mint);
            }
        }
    }

    void beacon() const {
        Vector3 centre=pos(m.deck)+Y*.32f;
        for (int side : {-1,1}) {
            auto a=pos(m.wingFor(side));
            auto p=lift(a+Y*.23f,centre+X*(side*.69f));
            box(a,.64f,.14f,1.22f,steel);
            box(a+Y*.065f,.52f,.10f,1,iron);
            beam(a,p,.25f,.17f,brass);
            box(p,.31f,.45f,1.18f,iron);
            box(p+Y*.24f,.251f,.071f,1.01f,brass);
            for (int n=-1;n<=1;++n) box(p+Y*.28f+Z*(n*.244f),.27f,.076f,.12f,red);
            Vector3 base=p+Z*.43f, tip=base+Y*(.42f+.46f*deploy);
            DrawCylinderEx(base,tip,.093f,.047f,8,steel);
            DrawSphereEx(tip,.093f,5,8,cyan);
        }
        if (deploy<.01f) return;
        drum(centre,.52f*deploy,.64f,iron);
        drum(centre+Y*.32f,.47f*deploy,.15f,red);
        drum(centre-Y*.24f,.53f*deploy,.11f,brass);
        for (int j=0;j<8;++j) drum(centre+radial(j*PI/4)*(.482f*deploy),.073f*deploy,.44f,j%2?red:ember);
        Vector3 light=centre+Y*(.4f+.71f*deploy);
        DrawCylinderEx(centre,light,.13f*deploy,.066f*deploy,9,steel);
        DrawSphereEx(light,.15f*deploy,7,10,cyan);
        for (int j=0;j<3;++j) {
            float f=fmodf(time*1.24f+j/3.f,1);
            arc(light+Y*(f*.48f),(.21f+f*.63f)*deploy,.043f*deploy,.029f,cyan);
        }
    }

    void carrier() const {
        for (int side : {-1,1}) {
            auto a=pos(m.wingFor(side));
            auto p=lift(a+X*(side*.62f)+Y*.31f,a+Y*.51f-Z*.19f);
            mount(a,.49f,accent);
            beam(a,p,.27f,.18f,steel);
            box(p,.94f,.76f,1.39f,iron);
            box(p+Y*.35f,.839f,.194f,1.27f,ivory);
            for (int i=-1;i<=1;++i) box(p+Y*.459f+Z*(i*.18f),.68f,.041f,.074f,i?steel:accent);
            for (int s : {-1,1}) {
                box(p+X*(s*.481f),.12f,.62f,1.2f,brass);
                for (int h : {-1,1}) {
                    Vector3 cell=p+Vector3{s*.21f,h*.17f,-.69f};
                    DrawCylinderEx(cell,cell-Z*.13f,.19f,.19f,10,steel);
                    DrawCylinderEx(cell-Z*.13f,cell-Z*.16f,.15f,.15f,10,black);
                    DrawCylinderEx(cell-Z*.16f,cell-Z*.29f,.105f,.106f,10,ivory);
                    DrawCylinderEx(cell-Z*.29f,cell-Z*.42f,.11f,.01f,10,red);
                }
            }
            Vector3 base=a+Z*.69f;
            Vector3 tip=Vector3Lerp(base+X*(side*.38f),{side*(m.span+.19f),a.y+.17f,base.z},deploy);
            beam(base,tip,.34f,.22f,iron);
            beam(base+Y*.10f,tip+Y*.10f,.17f,.097f,brass);
            box(tip,.46f,.28f,1.43f,iron);
            box(tip+Y*.165f,.34f,.065f,1.25f,steel);
            box(tip+Y*.206f,.141f,.045f,1.12f,accent);
            Vector3 flying{side*(m.span+.45f),m.deck.y+1+.14f*sinf(time*3+side),-.65f};
            Vector3 jet=Vector3Lerp(tip+Y*.3f,flying,deploy);
            DrawModelEx(escort,jet,Z,side*12.f,{.29f,.29f,.29f},WHITE);
            for (int s : {-1,1}) {
                Vector3 rocket=jet+Vector3{s*.34f,.24f,.12f};
                DrawCylinderEx(rocket,rocket-Z*.39f,.079f,.079f,8,ivory);
                DrawCylinderEx(rocket-Z*.39f,rocket-Z*.52f,.08f,0,8,red);
            }
        }
    }
};
} // namespace rig

// Render in ship-local coordinates after applying the hull transform.
// Assembly is a reversible 0..1 progression so the same rig can be scrubbed.
inline void drawFitting(int recipe, const Mounts& hull, float assembly, float time,
                        const Model& escort) {
    rig::Rig fit{hull,recipes.at(recipe).colour,time,rig::ease(0,.79f,assembly),
                 rig::ease(.49f,1,assembly),escort};
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    switch (recipe) {
        case 0: fit.singularity(); break;
        case 1: fit.solar(); break;
        case 2: fit.blades(); break;
        case 3: fit.rail(); break;
        case 4: fit.salvage(); break;
        case 5: fit.beacon(); break;
        case 6: fit.carrier(); break;
    }
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}
} // namespace fusion
