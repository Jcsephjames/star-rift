#pragma once
#include "roster.hpp"
#include "../fusion/studio.hpp"

namespace passives {
// Offscreen cameras keep the models at the same scale on a resized window.
struct Scene {
    fusion::Fleet fleet;
    Texture2D walls[3]{}, floor{}, signs[6]{};
    RenderTexture2D previews[3]{}, bay{};
    bool load() {
        if (!fleet.load()) return false;
        const char* wall[]={"depot","foundry","outcast"};
        for (int i=0;i<3;++i) {
            walls[i]=LoadTexture(TextFormat("assets/flight-deck/%s-wall.png",wall[i]));
            previews[i]=LoadRenderTexture(780,420);
            if (!walls[i].id || !previews[i].id) return false;
            SetTextureFilter(previews[i].texture,TEXTURE_FILTER_BILINEAR);
        }
        for (int i=0;i<6;++i) {
            signs[i]=LoadTexture(TextFormat("assets/flight-deck/berth-%d.png",i+1));
            if (!signs[i].id) return false;
        }
        floor=LoadTexture("assets/flight-deck/floor.png");
        bay=LoadRenderTexture(1712,960);
        if (!bay.id) return false;
        SetTextureFilter(bay.texture,TEXTURE_FILTER_BILINEAR);
        return floor.id;
    }
    void unload() {
        fleet.unload();
        for (auto t:previews) if(t.id) UnloadRenderTexture(t);
        if (bay.id) UnloadRenderTexture(bay);
        for (auto t:walls) if (t.id) UnloadTexture(t);
        for (auto t:signs) if (t.id) UnloadTexture(t);
        if (floor.id) UnloadTexture(floor);
    }
    static void show(RenderTexture2D rt,Rectangle dest) {
        DrawTexturePro(rt.texture,{0,0,float(rt.texture.width),-float(rt.texture.height)},dest,{},0,WHITE);
    }
    void preview(int f,const State& state) const {
        const Model& model=fleet.models[state.hull(f)];
        float angle=(f==1?-.68f:.72f)+.32f*sinf(.49f*state.clock+f*.9f);
        const Vector3 eye{std::sin(angle),.63f,-std::cos(angle)};
        const Vector3 right=Vector3Normalize(Vector3CrossProduct({0,1,0},eye));
        const Vector3 up=Vector3Normalize(Vector3CrossProduct(eye,right));
        fusion::Framing bounds{right,up};
        bounds.hull(model);
        Vector3 centre=bounds.target();
        float span=std::max((bounds.rightEdge-bounds.left)*420/780,(bounds.top-bounds.bottom));
        Camera3D camera{Vector3Add(centre,Vector3Scale(eye,10)),centre,{0,1,0},span*1.13f,CAMERA_ORTHOGRAPHIC};
        BeginTextureMode(previews[f]);
        ClearBackground(BLANK);
        BeginMode3D(camera);
        DrawModel(model,{},1,WHITE);
        EndMode3D();
        EndTextureMode();
    }
    static void panel(Texture2D image,Vector3 a,Vector3 b,Vector3 c,Vector3 d) {
        rlSetTexture(image.id);
        rlBegin(RL_QUADS);
        rlColor4ub(255,255,255,255);
        rlTexCoord2f(0,0); rlVertex3f(a.x,a.y,a.z);
        rlTexCoord2f(0,1); rlVertex3f(b.x,b.y,b.z);
        rlTexCoord2f(1,1); rlVertex3f(c.x,c.y,c.z);
        rlTexCoord2f(1,0); rlVertex3f(d.x,d.y,d.z);
        rlEnd();
        rlSetTexture(0);
    }
    // A close-up of one of the game's berths. The asset stays in its own
    // local space while the inspection pose rotates about the hull centre.
    void hangar(const State& state) const {
        const int f=state.faction;
        Color light=factions[f].colour;
        Color metal=ColorLerp(Color{25,32,37,255},light,.13f);
        const Model& model=fleet.models[state.ship()];
        auto box=GetModelBoundingBox(model);
        Vector3 centre=Vector3Scale(Vector3Add(box.min,box.max),.5f);
        const float y=1.1f+centre.y-box.min.y;
        BeginTextureMode(bay);
        ClearBackground(metal);
        Camera3D camera{{4.25f,y+4.8f,-8.85f},{0,y-.12f,.55f},{0,1,0},36,CAMERA_PERSPECTIVE};
        BeginMode3D(camera);
        for (int i=-1;i<=1;++i) {
            float x=i*11;
            panel(floor,{x+5.5f,0,7},{x+5.5f,0,-6},{x-5.5f,0,-6},{x-5.5f,0,7});
            panel(walls[f],{x+5.5f,8,6.8f},{x+5.5f,0,6.8f},{x-5.5f,0,6.8f},{x-5.5f,8,6.8f});
            DrawCube({x+5.5f,4,6.55f},.32f,8,.46f,metal);
            for (float h:{.85f,1.15f})
                DrawCylinderEx({x-5.5f,h,6.35f},{x+5.5f,h,6.35f},.094f,.094f,8,metal);
            for (float side:{-1.f,1.f}) {
                DrawCube({x+side*4.45f,.02f,.2f},.07f,.04f,8,metal);
                DrawCube({x+side*4.85f,3.15f,6.28f},.085f,2.4f,.07f,light);
            }
        }
        panel(signs[state.berth[f]],{3.9f,4.6f,6.53f},{3.9f,2.75f,6.53f},{.82f,2.75f,6.53f},{.82f,4.6f,6.53f});
        DrawCylinder({0,.03f,.7f},3.65f,3.65f,.08f,64,metal);
        DrawCylinder({0,.12f,.7f},3.47f,3.47f,.08f,64,{30,36,39,255});
        for (int k=0;k<48;++k) {
            float a=k*PI/24;
            Color ink=ColorLerp(metal,light,(k%4?.2f:.79f)+.12f*sinf(2*state.clock-k*.75f));
            DrawCube({3.55f*cosf(a),.14f,.7f+3.55f*sinf(a)},.105f,.03f,.105f,ink);
        }
        rlPushMatrix();
        rlTranslatef(0,y+.055f*sinf(1.3f*state.clock),.7f);
        rlRotatef(state.tilt,1,0,0);
        rlRotatef(state.yaw,0,1,0);
        DrawModel(model,Vector3Negate(centre),1,WHITE);
        rlPopMatrix();
        EndMode3D();
        EndTextureMode();
    }
    void prepare(const State& s) const {
        if (s.view==View::Select) for(int f=0;f<3;++f) preview(f,s);
        if (s.view==View::Deck) hangar(s);
    }
};
} // namespace passives
