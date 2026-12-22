#pragma once
#include "platform.hpp"

namespace hangarPreview::fleetBay {
inline constexpr const char* flights[]={"RIFT FIGHT","CLASSIC RIFT FIGHT","ASTEROIDS","WING LEADER"};
inline constexpr int wingLeader=int(std::size(flights))-1;

// The receiver borrows the same portrait the ace uses on the radio.
struct Signal {
    const char* callsign=nullptr;
    Texture2D portrait{};
    int preview=wingLeader;
    bool unread=true;
};

// A preview is local to the monitor. Only a confirmed assignment changes mode.
inline void radar(RenderTexture2D screen,float time,int mode=0,Signal signal={}) {
    const int preview=signal.callsign?signal.preview:mode;
    const bool offered=signal.callsign && preview==wingLeader;
    const bool assigned=preview==mode;
    BeginTextureMode(screen);
    ClearBackground({6,29,42,255});
    constexpr Color grid{22,65,78,255};
    for(int i=5;i<768;i+=26) DrawLine(i,0,i,492,grid);
    for(int i=5;i<492;i+=26) DrawLine(0,i,768,i,grid);
    constexpr Vector2 centre{222,246};
    for(int i=1;i<5;i++)DrawRing(centre,i*45.f-3,i*45.f,0,360,64,i==4?mint:Color{66,134,144,255});
    const float scan=fmodf(time*70,360.f);
    DrawCircleSector(centre,178,scan-80,scan,36,{23,89,95,255});
    DrawLineEx(centre,centre+Vector2{178*cosf(scan*DEG2RAD),178*sinf(scan*DEG2RAD)},5,mint);
    DrawLineEx({19,246},{429,246},3,{60,142,146,255});
    DrawLineEx({222,28},{222,464},3,{60,142,146,255});
    if(preview==1) {
        // A wireframe fighter on the original flight's scope.
        for(float side:{-1.f,1.f}) {
            DrawLineEx({222,121},{222+side*101,326},12,mint);
            DrawLineEx({222+side*101,326},{222,277},12,mint);
            DrawLineEx({222+side*25,316},{222+side*25,347+10*sinf(time*5)},10,gold);
        }
    } else if(preview==2) {
        for(int i=0;i<4;i++) {
            float phase=i*1.7f+time*.15f;
            Vector2 p=centre+Vector2{106*cosf(phase),106*sinf(phase)};
            DrawPolyLinesEx(p,5+i,28+i*7,time*17+i*27,8,i==0?gold:mint);
        }
    } else {
        for(auto p:{Vector2{136,265},Vector2{255,367},Vector2{337,155},Vector2{297,203}})DrawCircleV(p,10,gold);
    }
    DrawRectangle(438,0,330,492,{9,33,44,255});
    DrawRectangle(437,0,4,492,grid);
    DrawArcadeText("FLIGHT",470,81,36,muted);
    if(signal.callsign)for(int side:{-1,1})for(int dy:{-14,14}) {
        float cx=699+side*19;
        DrawLineEx({cx,98.f+dy},{cx+side*14,98},7,muted);
    }
    const char* title=flights[preview];
    const int size=std::min(49,27000/ArcadeWidth(title,100));
    DrawArcadeText(title,469,144,size,frost);
    for(int i=0;i<int(std::size(flights));i++)DrawRectangle(470+i*68,228,57,15,i==preview?mint:grid);
    if(signal.callsign) {
        const Color lamp=ColorLerp({156,105,54,255},gold,.55f+.45f*sinf(time*4));
        const bool fresh=offered && signal.unread;
        DrawRectangle(462,259,279,58,assigned?mint:fresh?lamp:offered?gold:muted);
        const char* status=assigned?"ASSIGNED":fresh?"NEW MISSION":"AVAILABLE";
        DrawArcadeText(status,602-ArcadeWidth(status,34)/2,270,34,ink);
    }
    if(offered) {
        const float strength=ramp(touchdown,touchdown+.32f,time);
        const auto face=signal.portrait;
        if(strength>0 && face.id) {
            DrawRectangle(0,0,437,492,Fade(ink,strength));
            DrawTexturePro(face,{0,0,float(face.width),float(face.height)},
                           {39,25,360,360},{},0,Fade(WHITE,strength));
            for(int y=29;y<384;y+=10)DrawRectangle(39,y,360,3,Fade(ink,.34f*strength));
            DrawRectangleLinesEx({38,24,362,362},5,Fade(gold,strength));
            const int left=(437-ArcadeWidth(signal.callsign,63))/2;
            DrawArcadeText(signal.callsign,left,399,63,Fade(gold,strength));
        }
    }
    for(int i=0;i<18;i++) {
        const int h=16+int(48*(.5f+.5f*sinf(time*2.1f+i*.84f)));
        DrawRectangle(471+i*15,397-h,9,h,i<14?mint:gold);
    }
    EndTextureMode();
    GenTextureMipmaps(&screen.texture);
}

// Both stations plug into the same deck channels. The central rail stays
// clear so the pad can travel with the ship into the paint booth.
inline void serviceRails(Color accent) {
    for(float side:{-1.f,1.f}) {
        DrawCube({side*4.88f,.026f,1.04f},4.18f,.045f,1.37f,bay::shadow);
        DrawCube({side*3.64f,.065f,1.04f},1.85f,.078f,1.30f,bay::steel);
        DrawCube({side*3.64f,.114f,1.04f},1.76f,.025f,1.20f,ink);
        for(float z:{.41f,1.67f}) {
            DrawCube({side*4.92f,.075f,z},4.35f,.086f,.08f,bay::edge);
            for(int i=0;i<4;i++)
                DrawCube({side*(2.95f+i*.42f),.12f,z},.19f,.012f,.07f,i==0?accent:bay::amber);
        }
        for(float z:{.66f,.9f,1.14f}) {
            DrawCylinderEx({side*4.18f,.155f,z},{side*7.5f,.155f,z},.071f,.071f,8,
                           z<.8f?Color{142,95,62,255}:bay::steel);
        }
        for(int i=0;i<5;i++) {
            const float x=side*(4.54f+i*.55f);
            DrawCube({x,.127f,.97f},.105f,.23f,.91f,bay::edge);
            DrawCube({x,.18f,1.44f},.073f,.035f,.03f,bay::lamp);
        }
    }
}

inline void workshop(Color accent,float light) {
    rlPushMatrix();
    rlTranslatef(-3.52f,.11f,.92f);
    rlRotatef(23,0,1,0);
    rlScalef(.95f,.88f,.95f);
    const Color black=ColorLerp({19,36,51,255},accent,.16f*light);
    const Color grey=ColorLerp({71,94,112,255},accent,.37f*light);
    const Color bright=ColorLerp({251,166,51,255},{255,221,142,255},light);
    const Color white=ColorLerp({192,207,211,255},WHITE,light);
    DrawCube({0,.09f,0},1.53f,.14f,.78f,black);
    DrawCube({0,.42f,0},1.37f,.62f,.61f,grey);
    DrawCube({0,.71f,0},1.48f,.105f,.7f,black);
    for (int i=0;i<3;i++){
        DrawCube({-.21f,.28f+i*.125f,.323f},.76f,.098f,.038f,black);
        DrawCube({-.21f,.28f+i*.125f,.35f},.45f,.02f,.024f,white);
    }
    for (int i=0;i<4;i++){
        Color color[]={mint,bright,{248,94,75,255},{130,150,255,255}};
        const float x=-.09f+i*.208f;
        DrawCylinder({x,.76f,.075f},.086f,.087f,.31f,9,color[i]);
        DrawCylinder({x,1.07f,.075f},.068f,.085f,.056f,9,black);
        DrawCylinder({x,1.125f,.075f},.043f,.043f,.025f,9,white);
    }
    DrawCube({.45f,.41f,.324f},.3f,.33f,.04f,black);
    for(int i=0;i<3;i++) DrawCube({.445f,.465f-i*.052f,.36f},.166f,.024f,.024f,bright);
    DrawCylinder({-.47f,.75f,0},.19f,.22f,.20f,10,grey);
    Vector3 a={-.47f,.95f,0},b={-.80f,1.60f,0},c={-.06f,1.97f,0},d={.41f,1.64f,0};
    for(auto ends:{std::pair{a,b},std::pair{b,c},std::pair{c,d}}){
        DrawCylinderEx(ends.first,ends.second,.125f,.094f,8,bright);
        DrawCylinderEx(ends.first+Vector3{0,0,.1f},ends.second+Vector3{0,0,.1f},.033f,.033f,7,white);
    }
    for(auto p:{a,b,c,d}){
        DrawCylinderEx(p+Vector3{0,0,-.15f},p+Vector3{0,0,.15f},.15f,.15f,12,black);
        DrawCylinderEx(p+Vector3{0,0,.15f},p+Vector3{0,0,.185f},.084f,.084f,12,ColorLerp(grey,accent,light));
    }
    DrawCylinderEx(d,d+Vector3{.15f,-.13f,0},.08f,.04f,7,white);
    DrawCube({0,.64f,.341f},1.32f,.025f,.015f,ColorLerp(bright,accent,light));
    if(light>0) {
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        for(auto p:{a,b,c,d})
            crew::glow(p+Vector3{0,0,.19f},{.32f,0,0},{0,.32f,0},Fade(accent,.46f*light));
        crew::glow({0,.65f,.37f},{1.05f,0,0},{0,.37f,0},Fade(accent,.34f*light));
        crew::glow({0,.036f,.15f},{1.5f,0,0},{0,0,-1.04f},Fade(accent,.38f*light));
        EndBlendMode();
        rlEnableDepthMask();
    }
    rlPopMatrix();
}
} // namespace hangarPreview::fleetBay
