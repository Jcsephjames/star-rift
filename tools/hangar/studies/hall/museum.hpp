#pragma once
#include "arcadeText.hpp"
#include "textures.hpp"
#include <algorithm>
#include <cmath>

namespace passage {
struct Museum {
    struct Exhibit {
        const Texture2D* face;
        const char *hull, *faction, *name, *ship, *tech, *line1, *line2;
        int wave;
    };
    // Modern hulls used by the captain and admiral refits in Rift Fight.
    static constexpr Exhibit pilots[]={
        {&captainVexPortrait,"outcast-jackdaw","OUTCASTS","VEX","Jackdaw Ace","Salvage Swarm",
         "Each scrap pickup adds 25%","more scrap and 2 shield points.",10},
        {&captainWardPortrait,"iron-caravan","RELAY","IONA WARD","Iron Caravan","Phase Cloak",
         "Breaks target locks and lets","laser fire pass through the hull.",10},
        {&captainRuskPortrait,"rivet-sickle","FOUNDRY","SABLE RUSK","Rivet Sickle","Siege Field",
         "Absorbs frontal laser fire to","power a closing shockwave.",10},
        {&admiralAshPortrait,"outcast-rook","OUTCASTS","JUNO ASH","Gilt Talon","Siphon Array",
         "Drains a nearby ship to repair","the hull every half second.",15},
        {&admiralKeelPortrait,"boiler-lance","RELAY","SOL KEEL","Daybreak","Arc Relay",
         "Chains a strike through up to","three ships every 0.6 seconds.",15},
        {&admiralHoltPortrait,"cinder-hauler","FOUNDRY","EDDA HOLT","Iron Edict","Siege Drive",
         "Raises fire rate by 50% and","doubles ramming damage.",15}
    };
    static constexpr int count=sizeof(pilots)/sizeof(*pilots);
    Texture2D hulls[count]{};
    int index=0;
    bool inspecting=false;
    float time=0;

    void load() {
        for(int i=0;i<count;++i) {
            hulls[i]=LoadTexture(TextFormat("texture/factions/%s.png",pilots[i].hull));
        }
    }
    void unload() {
        for(auto t:hulls) UnloadTexture(t);
    }
    void update(float dt,bool active,int step,bool toggle) {
        time+=dt;
        if(!active)return;
        index=(index+count+step)%count;
        if(toggle)inspecting=!inspecting;
    }

    static void sprite(Texture2D img,Vector2 pos,float size,float angle,Color tint) {
        if(!img.id)return;
        float w=float(img.width),h=float(img.height),s=size/std::max(w,h);
        DrawTexturePro(img,{0,0,w,h},{pos.x,pos.y,w*s,h*s},{w*s*.5f,h*s*.5f},angle,tint);
    }
    void draw() const {
        constexpr Color ink{6,18,28,255},gold{255,188,83,255},ice{116,227,246,255};
        constexpr Color frost{239,245,235,255},muted{158,190,200,255};
        const auto& p=pilots[index];
        ClearBackground(ink);
        DrawRectangleGradientH(0,0,508,540,{17,43,55,255},ink);
        for(int i=0;i<495;i+=30) {
            DrawLine(i,0,i,540,Fade(ice,.09f));
            DrawLine(0,i+15,485,i+15,Fade(ice,.09f));
        }
        const Vector2 centre{249,269};
        if(inspecting) {
            DrawCircleGradient(249,269,264,{19,92,125,223},Fade(ink,0));
            for(int i=0;i<4;i++) {
                float start=i*90+time*8;
                DrawRing(centre,215,218,start,start+75,38,Fade(ice,.64f));
                DrawRing(centre,225,232,-start,27-start,16,ice);
            }
            for(int i=0;i<80;i++)DrawRing(centre,209,i%5?212:217,i*4.5f,i*4.5f+.5f,1,ice);
            DrawRing(centre,145,147,0,360,96,Fade(ice,.4f));
            DrawRing(centre,87,89,0,360,64,Fade(ice,.4f));
            sprite(hulls[index],centre,307,23+time*10,WHITE);
            int y=80+int(fmodf(time*95,374.f));
            DrawRectangleGradientV(85,y-30,328,30,Fade(ice,0),Fade(ice,.23f));
            DrawRectangle(85,y,328,2,Fade(ice,.65f));
        } else {
            sprite(*p.face,centre,444,0,WHITE);
            for(int y=48;y<491;y+=6)DrawRectangle(27,y,444,1,Fade(ink,.19f));
            DrawRectangleGradientV(27,421,444,70,Fade(ink,0),Fade(ink,.8f));
            for(int x:{22,471})for(int y:{42,491}) {
                DrawRectangle(x,y==42?y:y-27,5,32,gold);
                DrawRectangle(x==22?x:x-27,y,32,5,gold);
            }
        }

        const int x=510;
        DrawArcadeText(p.faction,x,43,26,gold);
        const char* wave=TextFormat("WAVE %d",p.wave);
        DrawArcadeText(wave,916-ArcadeWidth(wave,24),44,24,muted);
        DrawRectangle(x,88,406,2,{54,88,102,255});
        DrawRectangle(x,87,56,4,gold);
        DrawArcadeText(inspecting?"COMMAND SHIP":p.wave==10?"CAPTAIN":"ADMIRAL",x,126,23,ice);
        const char* title=inspecting?p.ship:p.name;
        const int size=std::min(78,40000/ArcadeWidth(title,100));
        DrawArcadeText(title,x-3,240-size,size,frost);
        if(inspecting) {
            DrawArcadeText(p.tech,x,270,35,gold);
            DrawArcadeText(p.line1,x,324,21,muted);
            DrawArcadeText(p.line2,x,353,21,muted);
        } else {
            DrawArcadeText(p.ship,x,265,34,gold);
            DrawArcadeText(p.wave==10?"300 HP   /   4 escorts":"650 HP   /   6 escorts",x,320,24,muted);
        }
        for(int i=0;i<count;i++) {
            const int left=x+69*i;
            DrawRectangle(left,423,60,60,i==index?Color{93,55,21,255}:Color{21,46,59,255});
            sprite(*pilots[i].face,{left+30.f,453},60,0,i==index?WHITE:Color{157,181,198,255});
            if(i==index) {
                DrawRectangleLinesEx({left-2.f,421,64,64},3,gold);
                DrawRectangle(left,492,60,4,gold);
            }
        }
    }
};
} // namespace passage
