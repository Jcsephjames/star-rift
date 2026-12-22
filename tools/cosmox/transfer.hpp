#pragma once

#include "renderer.hpp"
#include "studio.hpp"
#include "../hangar/platform.hpp"
#include "../hangar/hangarCrew.hpp"

namespace cosmox {
namespace transfer {
using hangarPreview::ramp;
using hangarPreview::bay::panel;
using fusion::rig::beam;
using fusion::rig::box;
constexpr float portal = 9.3f, berth = 14.5f;
constexpr Color ink{9,17,29,255}, steel{42,58,75,255}, edge{79,101,118,255};
constexpr Color enamel{190,210,216,255}, mint{98,242,214,255}, amber{246,159,61,255};
constexpr Color light{201,246,255,255};

// Bake the in-world markings without rebinding the caller's render target.
inline Texture2D lettering(Font font, const char* text, bool stencil) {
    // Keep full-height glyphs even for a 24-character callsign. The pad's
    // fixed-width decal compresses the horizontal spacing, never the height.
    const float size = stencil ? float(font.baseSize) :
        74.f*std::min(1.f,498.f/MeasureTextEx(font,text,74,5).x);
    const float spacing = stencil ? 3.f : 5.f;
    const float extent = MeasureTextEx(font,text,size,spacing).x;
    const int w = stencil ? std::max(7*font.baseSize,int(std::ceil(extent))+18) : 512;
    const int h = stencil ? font.baseSize+8 : 80;
    Image image = GenImageColor(w,h,BLANK);
    ImageDrawTextEx(&image,font,text,{(w-extent)*.5f,(h-size)*.5f},size,spacing,WHITE);
    if (stencil) {
        // Limit the mip level selected at a grazing angle on long names.
        if (w>640) ImageResize(&image,640,h);
        ImageFlipVertical(&image);
    }
    auto texture = LoadTextureFromImage(image);
    UnloadImage(image);
    GenTextureMipmaps(&texture);
    SetTextureFilter(texture,TEXTURE_FILTER_TRILINEAR);
    return texture;
}

struct Depot {
    Texture2D deck{}, walls[3]{}, mark{}, name{};
    std::string stencilled;
    void prepareSign(Font font) {
        if (!mark.id) mark=lettering(font,"C O S M O X",false);
    }
    void prepare(Font font, const char* label) {
        if (!deck.id) {
            deck = LoadTexture("assets/flight-deck/floor.png");
            walls[0] = LoadTexture("assets/flight-deck/depot-wall.png");
            walls[1] = LoadTexture("assets/flight-deck/foundry-wall.png");
            walls[2] = LoadTexture("assets/flight-deck/outcast-wall.png");
            prepareSign(font);
        }
        if (stencilled!=label) {
            if (name.id) UnloadTexture(name);
            name = lettering(font,TextToUpper(label),true);
            stencilled = label;
        }
    }
    void unload() {
        for (auto tex : {deck,walls[0],walls[1],walls[2],mark,name})
            if (tex.id) UnloadTexture(tex);
        *this = {};
    }
};
inline Depot depot;

// Rails run the full length of the service line. The lamps chase the carrier
// out of its berth, then settle to the workshop colour as its clamps engage.
inline void runway(float z, float t, float p,Texture2D floor) {
    for (int i=-2;i<2;++i) for (int j=2;j<6;++j) {
        float x=i*4.f, d=j*4.f;
        panel(floor,{x,0,d},{x,0,d+4},{x+4,0,d+4},{x+4,0,d},{133,174,199,255});
    }
    for (float side : {-1.f,1.f}) {
        const float x=side*2.29f;
        DrawCube({x,.012f,8.3f},.46f,.022f,18,ink);
        for (float e : {-.2f,.2f}) DrawCube({x+e,.028f,8.3f},.037f,.02f,18,edge);
        for (int i=0;i<28;++i) {
            const float d = .62f*i;
            const float pulse = .5f+.5f*cosf(7*t-.98f*i);
            const float engage = ramp(.70f,.85f,p);
            const Color lit = ColorLerp(amber,mint,engage);
            DrawCube({x,.028f,d},.32f,.01f,.1f,steel);
            DrawCube({x,.028f,d+.27f},.075f,.012f,.27f,ColorLerp(steel,lit,
                std::max(engage*.64f, pulse*ramp(-3,0,d-z))));
        }
        const float rail=side*3.16f;
        DrawCube({rail,.017f,11},.055f,.025f,14,edge);
        for (int i=0;i<24;++i)
            DrawCube({rail+side*.14f,.016f,4.28f+.58f*i},.058f,.022f,.26f,
                     i<10?amber:mint);
    }
}

// Separate sliding leaves carry half of the luminous wordmark each.
inline void shutters(float p) {
    float close=ramp(.59f,.80f,p);
    Color signal=ColorLerp(amber,mint,ramp(.77f,.82f,p));
    for (float side : {-1.f,1.f}) {
        float x=side*(2.1f+4.2f*(1-close));
        DrawCube({x,3,portal},4.198f,6,.30f,ink);
        for (float y : {.45f,1.65f,2.85f,4.05f,5.25f}) {
            DrawCube({x,y,portal+.16f},4.1f,1.165f,.04f,{31,48,63,255});
            DrawCube({x,y-.51f,portal+.19f},3.86f,.02f,.02f,edge);
        }
        for (int i=0;i<6;++i) {
            float dx=x+side*(1.26f+.123f*i);
            for (float y : {.61f,2.8f})
                DrawCube({dx,y,portal+.2f},.06f,.34f,.04f,steel);
        }
        const float post = side*4.27f;
        DrawCube({post,3,portal+.4f},.51f,6,.74f,steel);
        DrawCube({post,3,portal+.8f},.29f,6,.12f,ink);
        for (int i=0;i<6;++i)
            DrawCube({post,.46f+i*.84f,portal+.88f},.113f,.67f,.043f,signal);
        DrawCube({x-side*.03f,1.63f,portal+.24f},4.11f,.98f,.13f,ink);
        for (float dy : {-.425f,.425f})
            DrawCube({x,1.63f+dy,portal+.31f},4.08f,.018f,.02f,steel);
        const float left=x-side*1.05f-1.05f;
        const float u=side<0?0.f:.5f;
        const auto tint=ColorLerp(edge,light,ramp(.66f,.81f,p));
        rlSetTexture(depot.mark.id);
        rlBegin(RL_QUADS);
        rlColor4ub(tint.r,tint.g,tint.b,tint.a);
        rlTexCoord2f(u,0);     rlVertex3f(left,1.99f,portal+.32f);
        rlTexCoord2f(u,1);     rlVertex3f(left,1.27f,portal+.32f);
        rlTexCoord2f(u+.5f,1); rlVertex3f(left+2.10f,1.27f,portal+.32f);
        rlTexCoord2f(u+.5f,0); rlVertex3f(left+2.10f,1.99f,portal+.32f);
        rlEnd();
        rlSetTexture(0);
        for (int i=0;i<3;++i) {
            float dx=x+side*(.62f+.35f*i);
            rlPushMatrix();
            rlTranslatef(dx,1.63f,portal+.36f);
            rlRotatef(side*32,0,0,1);
            DrawCube({},.11f,.39f,.03f,signal);
            rlPopMatrix();
        }
    }
}

inline void workshop(float z, float t, float p,Texture2D floor=depot.deck) {
    runway(z,t,p,floor);
    shutters(p);
    for (float side : {-1.f,1.f}) {
        float x=side*5.49f;
        DrawCube({x,3,14},.36f,6,18,ink);
        DrawCube({side*5.8f,3,portal+.35f},2.87f,6,.39f,steel);
        for (int i=0;i<7;++i) {
            const float d=5.4f+i*2.4f;
            DrawCube({x-side*.22f,2.72f,d},.18f,5.45f,2.24f,{29,45,58,255});
            for (float y : {.62f,2.69f,3.08f}) {
                DrawCube({x-side*.34f,y,d},.20f,.15f,2.36f,steel);
                DrawCube({x-side*.46f,y+.025f,d},.05f,.027f,2.07f,edge);
            }
            for (int k=0;k<4;++k)
                DrawCube({x-side*.37f,.97f+k*.29f,d},.08f,.12f,1.95f,ink);
            DrawCube({x-side*.54f,2.52f,d},.13f,.075f,1.8f,light);
            DrawCube({x-side*.54f,2.15f,d+1.14f},.42f,4.30f,.27f,steel);
            DrawCube({x-side*.78f,1.92f,d+1.14f},.06f,2.97f,.105f,i<2?amber:mint);
            DrawCube({x-side*.98f,.11f,d},1.12f,.22f,2.38f,steel);
            DrawCube({x-side*1.39f,.24f,d},.067f,.045f,1.99f,light);
        }
    }
}

inline Vector3 paintArm(float side, float p, float t) {
    const float engage=ramp(.66f,.91f,p);
    const float z=berth-2.25f+engage*1.91f;
    const float swing=engage*(1.1f+.025f*sinf(t*1.85f+side));
    const Vector3 base{side*3.56f,.47f,z};
    const Vector3 elbow=base+Vector3{side*.91f*cosf(.88f+swing),.91f*sinf(.88f+swing)+.53f,0};
    const Vector3 wrist=elbow+Vector3{-side*.98f*sinf(.54f+swing),-.98f*cosf(.54f+swing),0};
    const Vector3 tip=wrist+Vector3{-side*.22f,-.28f,.12f};
    DrawCube({base.x,.072f,berth-1},.55f,.14f,5.51f,ink);
    for (float e : {-.19f,.19f})
        DrawCube({base.x+e,.15f,berth-1},.06f,.07f,5.46f,edge);
    box({base.x,.255f,z},.81f,.27f,1.19f,steel);
    box({base.x,.38f,z},.75f,.11f,.87f,amber);
    beam(base,elbow,.31f,.37f,amber,.79f);
    beam(elbow,wrist,.24f,.28f,enamel,.67f);
    // Hydraulic return line and a telescoping polished piston.
    const auto a=Vector3Lerp(base,elbow,.37f)+Vector3{0,0,-.09f};
    const auto b=Vector3Lerp(elbow,wrist,.54f)+Vector3{0,0,-.09f};
    DrawCylinderEx(a,b,.041f,.041f,8,enamel);
    DrawCylinderEx(a,Vector3Lerp(a,b,.5f),.071f,.071f,8,edge);
    const auto cable=elbow+Vector3{side*.13f,.28f,-.085f};
    DrawCylinderEx(Vector3Lerp(elbow,wrist,.5f),cable,.037f,.037f,8,ink);
    DrawCylinderEx(cable,Vector3Lerp(elbow,base,.68f),.037f,.037f,8,ink);
    for (Vector3 pt : {base,elbow,wrist}) {
        const Vector3 axle{0,0,.20f};
        const float radius=pt.y==base.y?.24f:.18f;
        DrawCylinderEx(pt-axle,pt+axle,radius,radius,12,ink);
        DrawCylinderEx(pt+axle,pt+axle*1.14f,radius*.76f,radius*.76f,12,edge);
        DrawCylinderEx(pt+axle*1.14f,pt+axle*1.19f,radius*.43f,radius*.43f,12,
                       ColorLerp(amber,mint,engage));
    }
    const Vector3 stripe{0,0,.193f};
    beam(Vector3Lerp(base,elbow,.22f)+stripe,Vector3Lerp(base,elbow,.77f)+stripe,.04f,.071f,ink);
    beam(wrist,tip,.26f,.31f,steel,.77f);
    box(tip,.33f,.13f,.58f,ink);
    box(tip-Vector3{0,.069f,0},.28f,.058f,.48f,mint);
    box(tip+Vector3{0,0,.29f},.25f,.053f,.02f,light);
    return tip;
}

inline void spill(Vector3 left, Vector3 right, float p, float t) {
    using hangarPreview::crew::glow;
    const float on=ramp(.73f,.91f,p);
    const float pulse=on*(.86f+.14f*sinf(t*4));
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    // Reflections stay on the booth floor and are occluded by the tram.
    for (float side : {-1.f,1.f}) {
        for (int i=0;i<6;++i) {
            const float z=5.4f+i*2.4f;
            glow({side*4.15f,.27f,z},{1.4f,0,0},{0,0,-1.65f},Fade(mint,.14f));
            glow({side*4.56f,1.94f,z+1.14f},{0,0,side*.48f},{0,2.29f,0},Fade(mint,.11f));
        }
        glow({side*4.27f,1.8f,portal+.93f},{.6f,0,0},{0,3.4f,0},Fade(mint,.21f*on));
    }
    glow({0,1.63f,portal+.46f},{3.6f,0,0},{0,.82f,0},Fade(mint,.12f*on));
    for (auto tip : {left,right}) {
        glow(tip+Vector3{0,0,.32f},{.51f,0,0},{0,.41f,0},Fade(mint,.44f*pulse));
        glow({tip.x,.18f,tip.z},{1.27f,0,0},{0,0,-1.80f},Fade(mint,.29f*pulse));
        // Backlit mist from the twin spray heads as the carriage locks.
        rlBegin(RL_QUADS);
        for (float dx : {-.18f,.18f}) {
            float x=tip.x+dx;
            const Color high=Fade(mint,.27f*pulse), low=Fade(mint,0);
            hangarPreview::bay::vertex(x-.072f,tip.y-.07f,tip.z,high);
            hangarPreview::bay::vertex(x-.47f,.19f,tip.z,low);
            hangarPreview::bay::vertex(x+.47f,.19f,tip.z,low);
            hangarPreview::bay::vertex(x+.072f,tip.y-.07f,tip.z,high);
        }
        rlEnd();
    }
    EndBlendMode();
    rlEnableDepthMask();
}

inline void drawRoom(Renderer& hull, float p, float t, float z, Color accent, int faction) {
    hangarPreview::drawBay(t,accent,{},{},depot.walls[faction],depot.deck);
    workshop(z,t,p);
    for (float side : {-1.f,1.f}) {
        const float step=ramp(0,.29f,p);
        hangarPreview::crew::engineer({side*(2.94f+.74f*step),.02f,side*1.09f},
            side*(1.55f-3.12f*ramp(.24f,.36f,p)),step*4*PI,sinf(PI*step),
            side<0 ? amber : enamel,0,{},false);
    }
    rlPushMatrix();
    rlTranslatef(0,.047f,z);
    const Color status=ColorLerp(ColorLerp(accent,amber,ramp(0,.12f,p)),mint,ramp(.62f,.82f,p));
    hangarPreview::drawPlatform(t+8,.22f,status,depot.name);
    hangarPreview::drawShadow({},hull.halfSize*.876f,.48f);
    rlPopMatrix();
    auto left=paintArm(-1,p,t), right=paintArm(1,p,t);
    spill(left,right,p,t);
}

inline void frame(float blend,Vector2 extent={studio::width,studio::height}) {
    // Shift the optical centre into the inspection viewport as its controls arrive.
    auto projection=rlGetMatrixProjection();
    projection.m8 += float(studio::width-studio::left)/extent.x*blend;
    projection.m9 -= 2.f*20/extent.y*blend;
    rlSetMatrixProjection(projection);
}

// Morph the perspective frustum into the inspector's orthographic scale.
// The same scale factor applies to both axes, even on non-16:10 screens.
inline void inspectionLens(float blend,float range,float height,Vector2 extent) {
    Matrix lens=rlGetMatrixProjection();
    const float f=2.f*studio::stageHeight/(height*extent.y);
    lens.m0=Lerp(lens.m0,f*range*extent.y/extent.x,blend);
    lens.m5=Lerp(lens.m5,f*range,blend);
    lens.m12=-lens.m8*range*blend;
    lens.m13=-lens.m9*range*blend;
    lens.m8*=1-blend;
    lens.m9*=1-blend;
    lens.m11=-(1-blend);
    lens.m15=range*blend;
    // Keep the ship in front of the berth when inspecting its underside.
    lens.m10=-.5f*(1-blend)-.025f*blend;
    lens.m14=-.61f*(1-blend);
    rlSetMatrixProjection(lens);
}
} // namespace transfer

inline void drawTransfer(Renderer& hull, const Paint& paint, Font font, float progress, float time,
                         Camera3D inspection={}, const std::string& nickname={}) {
    using namespace transfer;
    const auto factionName=std::string_view(ships[hull.shipId].faction);
    int faction=factionName=="Foundry"?1:factionName=="Outcasts"?2:0;
    const Color accent=faction==0?mint:faction==1?amber:Color{255,119,148,255};
    depot.prepare(font,nickname.find_first_not_of(' ')==std::string::npos
                       ? ships[hull.shipId].name : nickname.c_str());
    const float p=Clamp(progress,0,1);
    const float travel=ramp(.035f,.765f,p), dock=ramp(.73f,1,p);
    const float z=berth*travel;
    const float arc=sinf(travel*PI);
    const Vector3 centre{0,.527f+hull.halfSize.y*.876f,z};
    const float yaw=215.f*DEG2RAD+.1691f*dock;
    const float sweep=arc*.37f;
    const float dist=9.04f-.90f*arc;
    const Camera3D camera{{dist*sinf(sweep),3.66f-.78f*arc+1.26f*travel,z+dist*cosf(sweep)},
                          Vector3Lerp({.15f,1.14f,z},centre,travel),{0,1,0},38+5*arc,CAMERA_PERSPECTIVE};
    ClearBackground(ink);
    BeginMode3D(camera);
    frame(dock);
    drawRoom(hull,p,time,z,accent,faction);
    EndMode3D();

    // Model-space camera lets the inspector move around the hull, including
    // underneath it, without swinging the entire hangar or clipping the deck.
    auto local=[&](Vector3 v) { return Vector3Transform((v-centre)/.876f,MatrixRotateY(-yaw)); };
    Camera3D eye{local(camera.position),local(camera.target),{0,1,0},camera.fovy,CAMERA_PERSPECTIVE};
    if (inspection.fovy<=0) inspection={{7.94f,6.46f,-8.02f},{},{0,1,0},5,CAMERA_ORTHOGRAPHIC};
    eye.position=Vector3Lerp(eye.position,inspection.position,dock);
    eye.target=Vector3Lerp(eye.target,inspection.target,dock);
    BeginMode3D(eye);
    frame(dock);
    inspectionLens(dock,Vector3Length(eye.position),inspection.fovy,{studio::width,studio::height});
    hull.draw(paint,time,eye.position,MatrixIdentity());
    EndMode3D();
}

inline void unloadTransfer() { transfer::depot.unload(); }
} // namespace cosmox
