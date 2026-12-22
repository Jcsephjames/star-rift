#pragma once
#include "arcadeText.hpp"
#include "hangarBay.hpp"
#include "runHistory.hpp"
#include "metaProgression.hpp"
#include <string>

namespace hangarPreview {
constexpr Color mint{107,239,208,255}, gold{255,189,90,255}, frost{233,242,237,255};
constexpr Color ink{8,19,29,255}, muted{152,184,194,255};
constexpr float touchdown = 5.3f;
constexpr Vector3 consoleCentre{3.31f,1.18f,1.14f};
constexpr float consoleWidth=1.78f, consoleHeight=1.14f;

inline float ramp(float start,float end,float time) {
    float t=std::clamp((time-start)/(end-start),0.f,1.f);
    return t*t*(3-2*t);
}

inline std::string number(int n) {
    char formatted[32];
    FormatCreditsWithCommas(n,formatted,sizeof formatted);
    return formatted;
}

// The screen and pad lettering share the same baked graphics at every camera angle.
struct Instruments {
    RenderTexture2D display=LoadRenderTexture(768,492);
    RenderTexture2D stencil=LoadRenderTexture(1024,128);

    void print(const RiftRunEntry& run, const char* ship, bool sample) {
        const Color light=run.victory ? mint : gold;
        BeginTextureMode(display);
        ClearBackground({7,26,35,255});
        DrawRectangle(0,0,768,78,light);
        DrawArcadeText(sample ? "SIMULATION" : "FLIGHT LOG",28,18,40,ink);
        const char* status=run.victory ? "VICTORY" : "RECOVERY";
        DrawArcadeText(status,740-ArcadeWidth(status,40),18,40,ink);
        DrawArcadeText("SCORE",28,108,34,muted);
        const auto score=number(run.score);
        DrawArcadeText(score.c_str(),738-ArcadeWidth(score.c_str(),78),88,78,frost);
        DrawRectangle(28,184,710,3,{51,93,109,255});
        auto metric=[](int x,int y,const char* label,const char* value) {
            DrawArcadeText(label,x,y,31,muted);
            DrawArcadeText(value,x,y+40,53,frost);
        };
        metric(28,207,"WAVE",TextFormat("%02d",run.wave));
        metric(264,207,"KILLS",number(run.kills).c_str());
        const int seconds=int(run.timeSeconds);
        metric(505,207,"TIME",TextFormat("%d:%02d",seconds/60,seconds%60));
        metric(28,347,"SCRAP",number(run.scrap).c_str());
        metric(408,347,"CREDITS",number(run.creditsEarned).c_str());
        EndTextureMode();
        GenTextureMipmaps(&display.texture);
        SetTextureFilter(display.texture,TEXTURE_FILTER_TRILINEAR);
        printName(ship);
    }

    void printName(const char* ship) {
        BeginTextureMode(stencil);
        ClearBackground({0,0,0,0});
        const char* name=TextToUpper(ship);
        const int size=std::min(101,94000/std::max(1,ArcadeWidth(name,100)));
        DrawArcadeText(name,(1024-ArcadeWidth(name,size))/2,(128-size)/2,size,{218,221,201,255});
        EndTextureMode();
        GenTextureMipmaps(&stencil.texture);
        SetTextureFilter(stencil.texture,TEXTURE_FILTER_TRILINEAR);
    }

    void unload() {
        UnloadRenderTexture(display);
        UnloadRenderTexture(stencil);
    }
};

// Draw a render target in local XY space. Its bottom row is at texture v=0.
inline void screen(Texture texture,float width,float height) {
    const float x=width*.5f,y=height*.5f;
    rlSetTexture(texture.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    rlTexCoord2f(0,0); rlVertex3f(-x,-y,0);
    rlTexCoord2f(1,0); rlVertex3f( x,-y,0);
    rlTexCoord2f(1,1); rlVertex3f( x, y,0);
    rlTexCoord2f(0,1); rlVertex3f(-x, y,0);
    rlEnd();
    rlSetTexture(0);
}

inline void drawConsole(Texture display,Color accent,float light) {
    rlPushMatrix();
    rlTranslatef(consoleCentre.x,consoleCentre.y,consoleCentre.z);
    rlRotatef(-17,0,1,0);
    DrawCube({0,-1.11f,0},1.02f,.14f,.68f,bay::shadow);
    DrawCube({0,-.89f,0},.55f,.52f,.40f,ColorLerp(bay::steel,accent,light*.32f));
    DrawCube({0,-.85f,.21f},.4f,.23f,.02f,ink);
    for (int i=0;i<4;i++) DrawCube({0,-.92f+i*.05f,.225f},.32f,.02f,.012f,ColorLerp(bay::edge,accent,light));
    if(light>0) {
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        crew::glow({0,-1.14f,.12f},{1.38f,0,0},{0,0,-.94f},Fade(accent,.38f*light));
        EndBlendMode();
        rlEnableDepthMask();
    }
    rlRotatef(-12,1,0,0);
    // Recess the housing behind the illuminated bezel to keep its edge solid.
    DrawCube({0,0,-.11f},consoleWidth+.17f,consoleHeight+.18f,.18f,ColorLerp(bay::shadow,accent,light*.22f));
    DrawCube({0,0,-.035f},consoleWidth+.09f,consoleHeight+.09f,.06f,ColorLerp(bay::edge,accent,light));
    DrawCube({0,.635f,.003f},.81f,.025f,.025f,accent);
    DrawCube({0,-.68f,.075f},1.82f,.105f,.35f,bay::steel);
    for (int i=-6;i<=6;i++)
        DrawCube({i*.116f,-.619f,.15f},.09f,.028f,.092f,i==4 ? accent : ink);
    screen(display,consoleWidth,consoleHeight);
    if(light>0) {
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        crew::glow({0,0,.012f},{1.38f,0,0},{0,.99f,0},Fade(accent,.19f*light));
        for(float side:{-1.f,1.f})
            crew::glow({side*.91f,0,.015f},{.23f,0,0},{0,.83f,0},Fade(accent,.31f*light));
        EndBlendMode();
        rlEnableDepthMask();
    }
    rlPopMatrix();
}

inline void drawPlatform(float time, float compression, Color accent,Texture stencil,float light=0) {
    const Color dark=ColorLerp({19,31,40,255},accent,.14f*light);
    const Color deck=ColorLerp({53,72,80,255},accent,.19f*light);
    const Color trim=ColorLerp({93,113,117,255},accent,.63f*light);
    const float service=time-touchdown;
    const float locked=ramp(0,.6f,service);
    const float retract=ramp(.34f,2.08f,service);
    DrawCylinder({},2.75f,2.82f,.064f,96,dark);
    DrawCylinder({0,.062f,0},2.69f,2.69f,.022f,96,trim);
    DrawCylinder({0,.081f,0},2.65f,2.65f,.014f,96,dark);
    DrawCylinder({0,.092f,0},2.46f,2.46f,.016f,96,deck);
    DrawCylinder({0,.107f,0},1.81f,1.81f,.004f,80,bay::steel);
    for (int i=0;i<48;i++) {
        rlPushMatrix();
        rlRotatef(i*7.5f,0,1,0);
        const float pulse=.58f+.42f*sinf(time*6-i*PI/6);
        const auto led=ColorLerp(ColorLerp(dark,gold,pulse),accent,locked);
        DrawCube({0,.099f,2.557f},.29f,.01f,.052f,i%4 ? ColorLerp(led,WHITE,.69f*light) : trim);
        DrawCube({0,.114f,1.77f},.16f,.005f,.017f,trim);
        if (i%4==0) {
            DrawCube({0,.115f,1.05f},.021f,.005f,1.32f,dark);
            DrawCylinder({0,.102f,2.61f},.023f,.023f,.009f,8,ink);
        }
        if (i%24>=3 && i%24<=21) {
            DrawCube({0,.112f,2.33f},.257f,.005f,.025f,trim);
            if (i%12==6) DrawCube({0,.112f,2.14f},.26f,.006f,.06f,frost);
        }
        rlPopMatrix();
    }
    if(light>0) {
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        // Fade across the rim in two continuous bands, sharing the pad's segments.
        const auto core=Fade(accent,.30f*light),clear=Fade(accent,0);
        auto point=[](Vector2 dir,float radius,Color c){bay::vertex(dir.x*radius,.12f,dir.y*radius,c);};
        Vector2 a{0,1};
        rlBegin(RL_QUADS);
        for(int i=1;i<=96;i++) {
            const float angle=i*PI/48;
            const Vector2 b{sinf(angle),cosf(angle)};
            point(a,2.12f,clear);point(a,2.56f,core);point(b,2.56f,core);point(b,2.12f,clear);
            point(a,2.56f,core);point(a,3.f,clear);point(b,3.f,clear);point(b,2.56f,core);
            a=b;
        }
        rlEnd();
        EndBlendMode();
        rlEnableDepthMask();
    }
    // Stencilled lettering on the surface of the landing ring.
    rlPushMatrix();
    rlTranslatef(0,.121f,2.06f);
    rlRotatef(-90,1,0,0);
    screen(stencil,2.08f,.46f);
    rlPopMatrix();

    for (float side : {-1.f,1.f}) {
        // Twin receiver shoes sink under the weight of the returning hull.
        rlPushMatrix();
        rlRotatef(35,0,1,0);
        const float x=side*.50f, height=.70f-compression;
        DrawCube({x,.16f,0},.48f,.10f,1.39f,dark);
        for (float z : {-.38f,.38f}) {
            DrawCylinder({x,.21f,z},.12f,.13f,.15f,12,trim);
            DrawCylinder({x,.35f,z},.074f,.074f,height-.35f,12,frost);
        }
        DrawCube({x,height-.02f,0},.40f,.14f,1.25f,bay::edge);
        DrawCube({x,height+.07f,0},.32f,.07f,1.18f,ink);
        rlPopMatrix();

        // The two docking guides telescope into their housings after contact.
        const float postX=side*2.55f, y=.38f+1.30f*(1-retract);
        DrawCube({postX,.18f,-.55f},.45f,.29f,.7f,dark);
        for (float off : {-.16f,.16f}) {
            DrawCylinder({postX,.31f,off-.55f},.065f,.072f,y-.29f,10,trim);
            DrawCylinder({postX,.31f,off-.55f},.095f,.1f,(y-.29f)*.56f,10,bay::steel);
        }
        DrawCube({postX,y,-.55f},.35f,.19f,.66f,bay::edge);
        DrawCube({postX,y,-.211f},.27f,.07f,.018f,locked<1 ? gold : accent);
        DrawCube({postX,y+.12f,-.55f},.29f,.06f,.50f,ink);
        for(int i=-1;i<=1;i++)
            DrawCube({postX,y+.156f,-.55f+i*.155f},.26f,.01f,.07f,gold);
    }
}

// A broad penumbra tightens as the hull approaches the receiver.
inline void drawShadow(Vector3 centre,Vector3 halfSize,float clearance) {
    const float opacity=.62f*(1-ramp(.5f,3.8f,clearance))*ramp(-7.f,-4.8f,centre.z);
    if (opacity<=0) return;
    rlPushMatrix();
    rlTranslatef(centre.x,.125f,centre.z);
    rlRotatef(35,0,1,0);
    rlScalef(halfSize.x,1,halfSize.z);
    rlBegin(RL_TRIANGLES);
    for (int i=0;i<56;i++) {
        const float a=i*2*PI/56, b=(i+1)*2*PI/56;
        bay::vertex(0,0,0,Fade(BLACK,opacity));
        bay::vertex(cosf(b)*1.17f,0,sinf(b)*1.17f,Fade(BLACK,0));
        bay::vertex(cosf(a)*1.17f,0,sinf(a)*1.17f,Fade(BLACK,0));
    }
    rlEnd();
    rlPopMatrix();
}
} // namespace hangarPreview
