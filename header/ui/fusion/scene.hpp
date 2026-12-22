#pragma once
#include "rig.hpp"
#include "effects.hpp"

namespace fusion {
enum class View { Stock, Pair, Fused };

// Keep the choice of hull independent of the selected recipe and animation.
struct Preview {
    int hull=0, recipe=3;
    View view=View::Pair;
    float clock=0, elapsed=0, turn=0, tilt=0, zoom=1;
    bool animating=false, tour=false, dragging=false;
    static constexpr float cycle=4.f;
    static constexpr float fireAt=1.62f;
    void resetCamera() { turn=tilt=0; zoom=1; }
    void switchHull(int direction) {
        const int n=int(mounts.size());
        hull=(hull+n+direction)%n;
    }
    void select(int index) {
        recipe=(index+int(recipes.size()))%int(recipes.size());
        elapsed=0; animating=tour;
        resetCamera();
    }
    void inspect(View mode) {
        view=mode;
        tour=animating=false;
    }
    void play(bool all=false, bool testOnly=false) {
        tour=all;
        view=View::Fused;
        elapsed=testOnly ? fireAt : 0;
        animating=true;
    }
    void tick(float dt) {
        clock+=dt;
        if (!animating) return;
        elapsed+=dt;
        if (tour && elapsed>=cycle) {
            const float carry=elapsed-cycle;
            select(recipe+1);
            elapsed=carry;
        } else if (elapsed>=fireAt+2.5f) animating=false;
    }
    float assembly() const {
        return animating?Clamp((elapsed-.22f)/1.34f,0,1):(view==View::Fused?1.f:0.f);
    }
    float effectAge() const { return animating ? elapsed-fireAt : -1; }
    int usedSlots() const { return view==View::Stock?0:assembly()>=.79f?1:2; }
};

// Frame the model and the extended gear in camera space. Include both ends
// of the assembly so the camera doesn't pump as the mechanism slides together.
struct Framing {
    Vector3 right,up;
    float left=100, bottom=100, rightEdge=-100, top=-100;
    void include(Vector3 p,float radius=0) {
        const float x=Vector3DotProduct(p,right),y=Vector3DotProduct(p,up);
        left=std::min(left,x-radius); rightEdge=std::max(rightEdge,x+radius);
        bottom=std::min(bottom,y-radius); top=std::max(top,y+radius);
    }
    void hull(const Model& model) {
        for (int i=0;i<model.meshCount;++i) {
            auto& mesh=model.meshes[i];
            for (int v=0;v<mesh.vertexCount;++v) {
                const float* p=mesh.vertices+3*v;
                include({p[0],p[1],p[2]});
            }
        }
    }
    void gear(int recipe,const Mounts& m) {
        using namespace rig;
        Vector3 nose=pos(m.bow()),deck=pos(m.deck);
        for (int side:{-1,1}) {
            Vector3 wing=pos(m.wingFor(side));
            include(wing+Y*.32f,.45f);
            switch (recipe) {
                case 0: include(deck+Y*.82f,1.02f); break;
                case 1: include(pos(m.engineFor(side))+Z*.77f,.91f); break;
                case 2: {
                    float radius=std::clamp(m.span*.89f,2.06f,3.24f);
                    auto hub=nose+Y*.25f+Z*(radius-.46f);
                    for(int i=0;i<=12;i++) include(hub+radial(PI+i*PI/12)*radius,.18f);
                    break;
                }
                case 3: include(nose+Vector3{side*.55f,.2f,-1.7f},.31f); break;
                case 4:
                    include(wing+Vector3{float(side),1.74f,-.75f},.59f);
                    include(pos(m.nose)+Vector3{side*.65f,.26f,-.47f},.34f);
                    break;
                case 5: include(deck+Y*1.81f,.45f); break;
                case 6: include({side*(m.span+.45f),m.deck.y+1.21f,-.65f},.94f); break;
            }
        }
    }
    Vector3 target() const { return right*((left+rightEdge)*.5f)+up*((bottom+top)*.5f); }
    float scale() const { return std::min({110.f,864/(rightEdge-left),406/(top-bottom)}); }
};

inline Camera3D cameraFor(const Preview& state,const Model& model,Vector2 centre,float height) {
    const auto& r=recipes[state.recipe];
    const auto& ship=mountsFor(state.hull);
    float age=state.effectAge();
    float active=state.animating?rig::ease(-.27f,.4f,age)*(1-rig::ease(2,2.5f,age)):0;
    float yaw=(r.yaw+state.turn+(state.tour ? 12*sinf((state.elapsed-1.5f)*.95f) : 0))*DEG2RAD;
    float pitch=Clamp(r.pitch+state.tilt,-78.f,84.f)*DEG2RAD;
    Vector3 forward{sinf(yaw)*cosf(pitch),sinf(pitch),-cosf(yaw)*cosf(pitch)};
    Vector3 right{-cosf(yaw),0,-sinf(yaw)}, up=Vector3CrossProduct(forward,right);
    Framing still{right,up};
    still.hull(model);
    if (state.view!=View::Stock) still.gear(state.recipe,ship);
    Framing action=still;
    using namespace rig;
    switch (state.recipe) {
        case 0: case 5: action.include({0,ship.deck.y+.22f,4.25f},2.08f); break;
        case 1: for (int side : {-1,1}) action.include(pos(ship.engineFor(side))+Z*4.15f,.6f); break;
        case 2: {
            float radius=std::clamp(ship.span*.89f,2.06f,3.24f);
            for (int i=0;i<24;++i)
                action.include(pos(ship.bow())+Z*(radius-.46f)+radial(i*PI/12)*(radius+1),.34f);
            break;
        }
        case 3: action.include(pos(ship.bow())-Z*6.4f,.57f); break;
        case 4: action.include(pos(ship.nose)-Z*2.18f,1.29f); break;
        case 6: for (int side : {-1,1}) action.include({side*(ship.span+.5f),ship.deck.y,-4.7f},.62f); break;
    }
    const float units=Lerp(still.scale(),action.scale(),active)*state.zoom;
    Vector3 focus=Vector3Lerp(still.target(),action.target(),active);
    focus=focus-right*(centre.x/units)+up*(centre.y/units);
    return {focus+forward*24,focus,{0,1,0},height/units,CAMERA_ORTHOGRAPHIC};
}

// Project the lamps from their moving hardware. Mask the forward and aft
// lights as the camera orbits behind their housings.
inline void lights(const Preview& s,const Camera3D& cam) {
    if (s.view==View::Stock || s.assembly()<.5f) return;
    using namespace rig;
    const auto& m=mountsFor(s.hull);
    Vector3 eye=Vector3Normalize(cam.position-cam.target);
    const float strength=ease(.53f,1,s.assembly());
    const float size=GetScreenHeight()/cam.fovy;
    const float flash=1-ease(.0f,.28f,fabsf(s.elapsed-1.30f));
    const auto c=recipes[s.recipe].colour;
    BeginBlendMode(BLEND_ADDITIVE);
    auto light=[&](Vector3 p,Color colour,float r,float intensity) {
        if (intensity<=.001f) return;
        auto q=GetWorldToScreen(p,cam);
        float power=intensity*strength;
        DrawCircleGradient(int(q.x),int(q.y),r*size,Fade(colour,.38f*power),Fade(colour,0));
        DrawCircleGradient(int(q.x),int(q.y),r*size*.37f,Fade(colour,.65f*power),Fade(colour,0));
        for (int j:{-1,1}) {
            DrawLineEx(q,q+Vector2{j*r*size*.77f,0},1.3f,Fade(colour,.44f*power));
        }
    };
    float top=ease(-.1f,.48f,eye.y),front=ease(.08f,.64f,-eye.z);
    if (s.animating && flash>0) {
        auto p=pos(m.deck);
        if (s.recipe==3 || s.recipe==2 || s.recipe==4) p=pos(m.bow());
        light(p+Y*.33f,c,1.48f,flash);
    }
    if (s.recipe==0) light(pos(m.deck)+Y*.91f,c,1.38f,top*.71f);
    if (s.recipe==5) light(pos(m.deck)+Y*1.43f,cyan,.77f,top);
    for (int side : {1,-1}) {
        if (s.recipe==1 && (side>0 || !m.singleEngine()))
            light(pos(m.engineFor(side))+Z*.645f,ember,.97f,ease(.07f,.49f,eye.z));
        if (s.recipe==3) light(pos(m.bow())+Vector3{side*.55f,.2f,-1.7f},cyan,.49f,front);
        if (s.recipe==4) light(pos(m.wingFor(side))+Y*.54f-X*(side*.27f),mint,.51f,top*.71f);
    }
    if (s.effectAge()>=0 && s.recipe==3) {
        float t=s.effectAge();
        light(pos(m.bow())+Vector3{0,.2f,-1.7f},cyan,1.04f,ease(.0f,.8f,t)*(1-ease(.91f,1.47f,t)));
    }
    EndBlendMode();
}


// Both the game and standalone playtest supply their existing hull models.
inline void drawScene(const Preview& state, const Model& ship, const Model& escort,
                      const Model& target, const Camera3D& camera) {
    const auto& hull=mountsFor(state.hull);
    BeginMode3D(camera);
    DrawModel(ship,{},1,WHITE);
    if (state.view!=View::Stock) {
        drawFitting(state.recipe,hull,state.assembly(),state.clock,escort);
        drawEffects(state.recipe,hull,state.effectAge(),state.clock,camera,target);
    }
    EndMode3D();
    lights(state,camera);
}
inline void backdrop(Vector2 p,Color c,float time,float rx,float ry,float width=1440,float height=900) {
    constexpr Color muted{158,182,196,255};
    // Deliberately deterministic. Manual camera moves keep the stars still.
    DrawCircleGradient(int(p.x),int(p.y-47),rx*1.56f,Fade(c,.102f),Fade(c,0));
    unsigned seed=736178;
    auto random=[&]() { seed=seed*1664525u+1013904223u; return ((seed>>8)&65535)/65536.f; };
    for (int i=0;i<380;++i) {
        float x=random()*width,y=random()*height;
        DrawCircleV({x,y},.38f+.79f*random(),Fade(muted,.16f+.48f*random()));
    }
    auto point=[&](float a,float r) { return p+Vector2{rx*r*cosf(a),ry*r*sinf(a)}; };
    for (int i=0;i<180;++i) {
        float a=i*2*PI/180,b=(i+1)*2*PI/180;
        for (float r : {.87f,1.f}) DrawLineEx(point(a,r),point(b,r),1,Fade(c,r==1?.23f:.10f));
        DrawLineEx(point(a,1.017f),point(a,i%15?1.03f:1.055f),i%15?1:2,Fade(c,i%15?.23f:.58f));
        if (sinf(a*3-time)>.966f) DrawLineEx(point(a,1),point(b,1),2,Fade(c,.78f));
    }
}
} // namespace fusion
