#pragma once
#include "../deckScene.hpp"
#include "../../cosmox/renderer.hpp"
#include "../../fusion/studio.hpp"
#include "arcadeCosmox.hpp"
#include "salvageRelics.hpp"

namespace careerDeck {
using namespace hangarPreview;

constexpr Color lamps[] = {mint, {255,170,68,255}, {184,142,255,255}, {255,94,127,255}, {123,202,255,255}};
constexpr Color thread[] = {{73,241,210,255}, {255,165,53,255}, {255,85,128,255}};
constexpr Color cores[] = {{77,234,255,255},{255,179,43,255},{201,116,255,255}};
constexpr const char* relics[] = {"Arc Relay","Siege Field","Siphon Array"};
constexpr const char* factions[] = {"Relay","Foundry","Outcasts"};
constexpr const char* flags[] = {"Furnace","Last Light","Rook Prime"};
constexpr const char* orbits[] = {"Blue orbit","Twilight port","Deep space"};
constexpr const char* lights[] = {"Lagoon","Amber","Iris","Crimson","Glacier","Aurora"};

struct Choices {
    int hull=0, orbit=0, banner=0, light=0, trophy=0, wing=0, recovered=0;
};

inline void centred(const char* label,int x,int y,int size,Color color) {
    DrawArcadeText(label,x-ArcadeWidth(label,size)/2,y,size,color);
}

// A banner is woven on a render target once, then bent in narrow bands in world space.
inline void embroider(RenderTexture target,int faction,int victories) {
    const Color silk=thread[faction];
    const Color field=ColorLerp(ink,silk,.22f);
    BeginTextureMode(target);
    ClearBackground(BLANK);
    DrawRectangle(0,0,320,550,field);
    DrawTriangle({0,549},{160,638},{320,549},field);
    for(int sign:{-1,1}) {
        const float x=160+sign*144.f;
        DrawLineEx({x,0},{x,543},7,silk);
        DrawLineEx({x,540},{160,617},7,silk);
        DrawLineEx({160+sign*131.f,0},{160+sign*131.f,526},2,silk);
        DrawLineEx({160+sign*131.f,525},{160,596},2,silk);
    }
    const Vector2 c={160,216};
    DrawRing(c,104,108,0,360,64,silk);
    if(faction==0) {
        for(float side:{-1.f,1.f}) {
            DrawLineEx({160,134},{160+side*69,265},17,frost);
            DrawLineEx({160+side*73,262},{160,226},15,frost);
        }
        DrawPoly({160,272},4,16,0,silk);
    } else if(faction==1) {
        DrawPolyLinesEx(c,6,81,30,16,frost);
        for(int i=-1;i<=1;i++)DrawRectangle(149+i*32,177+abs(i)*27,22,76-abs(i)*27,silk);
    } else {
        for(float side:{-1.f,1.f}) {
            DrawLineEx({160+side*66,155},{160-side*56,275},16,frost);
            DrawLineEx({160+side*75,174},{160+side*35,162},14,silk);
        }
        DrawPoly(c,4,34,0,field);
        DrawPoly(c,4,23,0,silk);
    }
    centred(TextToUpper(factions[faction]),160,356,38,frost);
    for(int i=0;i<3;i++) {
        const float x=160+(i-1)*52.f;
        DrawPoly({x,462},4,18,0,victories>=(i+1)*10?gold:ColorLerp(field,silk,.28f));
    }
    EndTextureMode();
    SetTextureFilter(target.texture,TEXTURE_FILTER_BILINEAR);
}

inline void colours(Texture2D texture,float time,float side,float drop) {
    rlPushMatrix();
    rlTranslatef(side*5.32f,3.87f,-4.72f);
    rlRotatef(-side*14,0,1,0);
    DrawCube({0,.42f,0},.085f,1,.085f,bay::edge);
    DrawCube({0,0,0},1.67f,.075f,.085f,gold);
    for(float end:{-1.f,1.f})DrawSphereEx({.85f*end,0,0},.073f,5,8,gold);
    if(drop>.01f) {
        rlSetTexture(texture.id);
        rlBegin(RL_QUADS);
        auto vertex=[&](float u,float v) {
            const float phase=10*u-1.3f*time+v*3+side;
            const float fold=sinf(phase);
            auto tint=ColorLerp(WHITE,Color{125,141,164,255},.25f+.24f*cosf(phase));
            rlColor4ub(tint.r,tint.g,tint.b,255);
            rlTexCoord2f(u,1-v);
            rlVertex3f((u-.5f)*1.36f,-v*drop*(2.53f+.04f*fold),.096f*fold*v);
        };
        for(int i=0;i<20;i++)for(int j=0;j<8;j++) {
            float u=i/20.f,v=j/8.f;
            vertex(u,v);vertex(u,v+.125f);vertex(u+.05f,v+.125f);vertex(u+.05f,v);
        }
        rlEnd();
        rlSetTexture(0);
    }
    rlPopMatrix();
}

inline void displayStats(RenderTexture panel,int wins,int wave,int score,Color glow) {
    BeginTextureMode(panel);
    ClearBackground({6,23,34,255});
    DrawRectangle(0,0,768,12,glow);
    centred("RIFT RECORD",384,40,53,glow);
    centred(number(score).c_str(),384,113,118,frost);
    DrawRectangle(47,264,674,3,bay::edge);
    centred("VICTORIES",198,303,39,muted);
    centred("WAVE",562,303,39,muted);
    centred(number(wins).c_str(),198,361,83,gold);
    centred(number(wave).c_str(),562,361,83,frost);
    EndTextureMode();
    SetTextureFilter(panel.texture,TEXTURE_FILTER_BILINEAR);
}

inline void pedestal(Vector3 position,Color light,float radius,float height) {
    rlPushMatrix();
    rlTranslatef(position.x,position.y,position.z);
    DrawCylinder({},radius*.83f,radius,.14f,12,bay::shadow);
    DrawCylinder({0,.14f,0},radius*.74f,radius*.78f,height-.14f,12,bay::steel);
    DrawCylinder({0,height-.14f,0},radius*.89f,radius*.88f,.065f,24,light);
    DrawCylinder({0,height-.07f,0},radius*.92f,radius*.92f,.09f,24,ink);
    DrawCylinder({0,height+.02f,0},radius*.71f,radius*.68f,.012f,24,ColorLerp(ink,light,.35f));
    for(int i=0;i<12;i++) {
        rlRotatef(30,0,1,0);
        DrawCube({0,height*.48f,radius*.73f},.08f,height*.5f,.07f,bay::shadow);
        DrawCube({0,height+.02f,radius*.8f},.09f,.035f,.04f,light);
    }
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    crew::glow({0,height+.04f,0},{radius,0,0},{0,0,-radius},Fade(light,.6f));
    crew::glow({0,.07f,0},{radius*2,0,0},{0,0,-radius*2},Fade(light,.25f));
    rlEnableDepthMask();
    EndBlendMode();
    rlPopMatrix();
}

// Reuse ship bounding boxes for model-scale trophies and the two escort berths.
struct DisplayModel {
    Model model{};
    Vector3 pivot{};
    float extent=1;
    void fit(Model source) {
        model=source;
        auto bounds=GetModelBoundingBox(model);
        pivot=(bounds.max+bounds.min)*.5f;
        auto half=(bounds.max-bounds.min)*.5f;
        extent=std::max({half.x,half.y,half.z,.01f});
    }
    void draw(Vector3 at,float radius,float yaw,float tilt,Color tint) const {
        Model copy=model;
        const float s=radius/extent;
        Matrix m=MatrixMultiply(model.transform,MatrixTranslate(-pivot.x,-pivot.y,-pivot.z));
        m=MatrixMultiply(m,MatrixScale(s,s,s));
        m=MatrixMultiply(m,MatrixRotateX(tilt));
        copy.transform=MatrixMultiply(m,MatrixRotateY(yaw));
        DrawModel(copy,at,1,tint);
    }
};

inline void artefact(int id,Vector3 centre,float scale,float time,bool powered) {
    rlPushMatrix();
    rlTranslatef(centre.x,centre.y,centre.z);
    rlScalef(scale,scale,scale);
    salvageRelics::draw(id,time,powered);
    rlPopMatrix();
}

inline void salute(float elapsed,Color light) {
    if(elapsed<0 || elapsed>3.2f)return;
    for(float side:{-1.f,1.f}) for(int i=0;i<70;++i) {
        const float age=elapsed-.012f*i;
        if(age<0)continue;
        const float x=side*(2.52f-age*(1.75f+1.3f*cosf(i*5.f)));
        const float y=.15f+age*(6.f+1.85f*sinf(i*3.1f))-4.25f*age*age;
        if(y<.1f)continue;
        const float z=-1.05f+1.43f*age*sinf(12.f*i);
        rlPushMatrix();
        rlTranslatef(x,y,z);
        rlRotatef(age*380+i*43,1,.7f,0);
        DrawCube({},.047f,.10f,.015f,i%3==0?frost:i%3==1?light:gold);
        rlPopMatrix();
    }
}
} // namespace careerDeck
