#pragma once
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include "scene.hpp"
#include "demo.hpp"

namespace passives {
constexpr int width=1440, height=810;
constexpr Color ink{8,18,29,255}, card{17,32,45,255}, rule{52,76,92,255},
    paper{240,243,236,255}, muted{164,186,200,255}, gold{250,192,103,255};
constexpr Rectangle picker(int f) { return {48+452.f*f,127,440,555}; }
constexpr Rectangle detail(int f) { return {picker(f).x+2,514,436,166}; }
constexpr Rectangle arrow(int f,int dir) { return {picker(f).x+(dir<0?22:372),407,46,45}; }
constexpr Rectangle secondary{783,719,261,58}, primary{1060,719,332,58},
    back{40,20,48,46}, deckPrev{50,614,52,52}, deckNext{802,614,52,52},
    hangarView{24,93,856,480}, pause{1136,742,256,48}, restart{930,742,190,48};
constexpr Rectangle tab(int i) { return {716.f+228*i,18,220,50}; }
constexpr Rectangle chapter(int i) { return {48.f+448*i,610,440,102}; }
inline bool over(Rectangle rect,Vector2 p) { return CheckCollisionPointRec(p,rect); }
inline void line(float x,float y,float X,float Y,Color c,float w=1) {
    DrawLineEx({x,y},{X,Y},w,c);
}
inline void label(const char* s,float x,float y,float size,Color c,float align=0,float track=.35f) {
    auto dim=MeasureTextEx(ArcadeFont(),s,size,track);
    DrawTextEx(ArcadeFont(),s,{std::round(x-dim.x*align),std::round(y-dim.y*.5f)},size,track,c);
}
inline void emblem(int f,float x,float y,float r,Color c) {
    auto stroke=[&](float a,float b,float d,float e,float w) {
        line(x+a*r,y+b*r,x+d*r,y+e*r,c,w*r);
    };
    if (!f) {
        stroke(0,-.73f,0,.73f,.4f); stroke(-.62f,0,.62f,0,.4f);
        for (int side:{-1,1}) {
            stroke(.44f*side,-.48f,1.15f*side,-.48f,.16f);
            stroke(.82f*side,-.04f,1.01f*side,-.49f,.19f);
        }
    } else if (f==1) {
        for (int i:{-1,0,1}) stroke(i*.52f,i?-.57f:-.91f,i*.52f,.19f,.32f);
        for (int side:{-1,1}) stroke(.9f*side,.24f,0,.84f,.3f);
    } else {
        for (int i:{-1,0,1}) {
            float dx=.58f*i;
            stroke(dx+.30f,-.79f,dx-.3f,.79f,.28f);
        }
    }
}
inline void chevron(float x,float y,int d,Color c) {
    for (int side:{-1,1}) line(x-4*d,y+side*8,x+4*d,y,c,2.8f);
}
inline void arrowButton(Rectangle r,int d,Vector2 mouse,Color c) {
    const bool hot=over(r,mouse);
    DrawRectangleRounded(r,.28f,5,hot?ColorLerp(card,c,.24f):Color{11,24,35,230});
    DrawRectangleRoundedLinesEx(r,.28f,5,1.3f,hot?c:rule);
    chevron(r.x+r.width/2,r.y+r.height/2,d,hot?c:paper);
}
inline void button(Rectangle rect,const char* title,const char* key,Vector2 mouse,bool fill=false) {
    bool hot=over(rect,mouse);
    auto bg=fill?(hot?ColorLerp(gold,WHITE,.22f):gold):hot?rule:card;
    DrawRectangleRounded(rect,.22f,6,bg);
    if (!fill) DrawRectangleRoundedLinesEx(rect,.22f,6,1.25f,hot?gold:rule);
    label(title,rect.x+19,rect.y+rect.height/2,20,fill?ink:paper);
    label(key,rect.x+rect.width-18,rect.y+rect.height/2,15,fill?ink:muted,1,1);
}
inline void ruler(float cx,float cy,Color c) {
    // A quiet turntable behind the 3D silhouette.
    for (int i=0;i<140;++i) {
        auto p=[&](float a,float r) {
            a*=PI/70;
            return Vector2{cx+165*r*cosf(a),cy+44*r*sinf(a)};
        };
        DrawLineEx(p(i,1),p(i+1,1),1.1f,Fade(c,.26f));
        if (i%2==0) DrawLineEx(p(i,1.03f),p(i,i%10?1.055f:1.1f),1.4f,Fade(c,i%10?.19f:.51f));
    }
}
inline void selection(const State& state,const Scene& scene,Vector2 mouse,bool pad) {
    label("RIFT FIGHT",48,36,17,gold,0,2.8f);
    label("Choose your ship",46,80,46,paper);
    label(pad?"LB / RB    Change faction       D-pad    Browse ships":"Tab    Change faction          ←  →    Browse ships",1392,76,18,muted,1);
    for (int i=0;i<3;++i) {
        const auto& f=factions[i];
        const auto &hull=hulls[state.hull(i)];
        auto r=picker(i);
        float x=r.x, cx=x+220;
        bool selected=state.faction==i;
        Color tone=f.colour;
        Color bg=ColorLerp(card,tone,selected?.064f:.012f);
        DrawRectangleRounded(r,.064f,8,bg);
        DrawRectangleRoundedLinesEx(r,.064f,8,selected?2.7f:1.3f,selected?gold:over(r,mouse)?tone:rule);
        emblem(i,x+43,168,17,tone);
        label(f.name,x+78,168,29,tone);
        label(TextFormat("%02d / %02d",state.berth[i]+1,f.size),x+415,169,15,muted,1,1.25f);
        DrawCircleGradient(int(cx),298,139,Fade(tone,.12f),Fade(tone,0));
        ruler(cx,350,tone);
        Scene::show(scene.previews[i],{x+25,191,390,210});
        arrowButton(arrow(i,-1),-1,mouse,tone);
        arrowButton(arrow(i,1),1,mouse,tone);
        label(fusion::mountsFor(state.hull(i)).name,cx,427,26,paper,.5f);
        const char* stats[]={"POWER","SPEED","BOOST"};
        for (int j=0;j<3;++j) {
            float sx=x+26+j*136;
            label(stats[j],sx,474,13,muted,0,1.3f);
            label(TextFormat("%d",hull.ratings[j]),sx+112,474,18,tone,1);
            for (int k=0;k<10;++k) DrawRectangle(int(sx)+k*11,490,9,4,k<hull.ratings[j]?tone:rule);
        }
        bool hot=over(detail(i),mouse);
        DrawRectangleRounded(detail(i),.14f,6,ColorLerp(ink,tone,hot?.14f:.05f));
        line(x+23,514,x+417,514,Fade(tone,.48f));
        label("FACTION PASSIVE",x+26,541,14,tone,0,1.8f);
        chevron(x+402,563,1,hot?paper:tone);
        label(f.passive,x+25,572,27,paper);
        for (int j=0;j<2;++j) label(f.summary[j],x+26,615+j*25,18,muted);
    }
    label("Shared by every ship in the faction",48,737,20,paper);
    label("Always equipped  ·  Uses no equipment slot",48,765,17,muted);
    button(secondary,"Flight Deck",pad?"A":"ENTER",mouse);
    button(primary,"Preview in flight",pad?"X":"SPACE",mouse,true);
}
inline void header(const State& s,const char* title,const char* subtitle,Vector2 mouse) {
    arrowButton(back,-1,mouse,gold);
    label(title,108,31,27,paper);
    label(subtitle,109,61,15,factions[s.faction].colour,0,1.2f);
    for(int i=0;i<3;++i) {
        Rectangle r=tab(i);
        auto& f=factions[i];
        bool active=i==s.faction;
        DrawRectangleRounded(r,.23f,6,active?ColorLerp(ink,f.colour,.14f):over(r,mouse)?rule:card);
        if (active) DrawRectangleRoundedLinesEx(r,.23f,6,1.7f,f.colour);
        emblem(i,r.x+29,43,12.5f,active?f.colour:muted);
        label(f.name,r.x+55,43,19,active?f.colour:paper);
    }
    line(0,86,width,86,rule);
}
// Small line icons help distinguish the condition of each passive at a glance.
inline void symbol(int id,float x,float y,Color c) {
    auto stroke=[&](float a,float b,float d,float e){line(x+a,y+b,x+d,y+e,c,2.5f);};
    auto ring=[&](float radius){DrawRing({x,y},radius-2,radius,0,360,40,c);};
    switch (id) {
    case 0: ring(11); for(int k:{-1,1}) { stroke(k*7,0,k*15,0);stroke(0,k*7,0,k*15); } break;
    case 1: case 3: chevron(x-6,y,1,c); chevron(x+4,y,1,c); if(id==3) stroke(14,-12,14,12); break;
    case 2: ring(14); stroke(0,-9,0,0); stroke(0,0,7,4); break;
    case 4: for (int i=0;i<8;++i) { float a=i*PI/4;stroke(6*cosf(a),6*sinf(a),14*cosf(a),14*sinf(a)); } break;
    case 5: for(int k:{-1,1}) {stroke(0,-13,k*11,-9);stroke(k*11,-9,k*9,5);stroke(k*9,5,0,14);} break;
    case 6: for(int k:{-1,1}) {stroke(0,-13,k*12,-6);stroke(0,0,k*12,-6);stroke(k*12,-6,k*12,6);stroke(k*12,6,0,13);} stroke(0,0,0,13);break;
    case 7: stroke(6,-14,-6,1);stroke(-7,1,7,1);stroke(6,1,-6,14);break;
    case 8: stroke(0,-14,0,6); for(int k:{-1,1}){stroke(0,6,k*8,-2);stroke(k*12,4,k*12,12);}stroke(-13,12,13,12);break;
    }
}
inline void deck(const State& s,const Scene& scene,Vector2 mouse,bool pad) {
    const auto& f=factions[s.faction]; auto c=f.colour;
    const auto& hull=hulls[s.ship()];
    header(s,"Flight Deck",TextFormat("%s    /    BERTH %02d",f.station,s.berth[s.faction]+1),mouse);
    Scene::show(scene.bay,hangarView);
    DrawRectangle(24,573,856,130,card);
    line(24,573,880,573,c,2);
    arrowButton(deckPrev,-1,mouse,c);
    arrowButton(deckNext,1,mouse,c);
    label(fusion::mountsFor(s.ship()).name,452,606,29,paper,.5f);
    label(hull.role,452,639,18,c,.5f);
    label(hull.description,452,672,17,muted,.5f);
    DrawRectangle(899,93,517,610,card);
    emblem(s.faction,950,143,18,c);
    label("FACTION PASSIVE",983,143,15,c,0,2.2f);
    label(f.passive,930,195,35,paper);
    label(TextFormat("All %d ships  ·  No equipment slot",f.size),931,237,18,muted);
    for (int i=0;i<3;++i) {
        float y=276+i*136;
        auto& e=f.effects[i];
        line(931,y,1384,y,rule);
        DrawCircleV({955,y+49},25,ColorLerp(ink,c,.11f));
        symbol(s.faction*3+i,955,y+49,c);
        label(e.title,998,y+37,22,c);
        label(e.first,998,y+72,17, paper);
        label(e.second,998,y+97,17,paper);
    }
    label(pad?"D-pad    Ship       Right stick    Rotate       R3    Reset":"←  →    Ship       Drag    Rotate       R    Reset",46,748,17,muted);
    button(secondary,"Ship selection",pad?"B":"ESC",mouse);
    button(primary,"Preview in flight",pad?"A":"ENTER",mouse,true);
}
inline void flight(const State& s,const passiveDemo::Demo& demo,Vector2 mouse,bool pad) {
    const auto& f=factions[s.faction];
    header(s,f.passive,TextFormat("FLIGHT PREVIEW    /    %s",fusion::mountsFor(s.ship()).name),mouse);
    demo.draw(s.faction,s.ship(),s.elapsed,f.colour);
    emblem(s.faction,67,128,13,f.colour);
    for (int i=0;i<3;++i) if (over(chapter(i),mouse)) DrawRectangleLinesEx(chapter(i),2,f.colour);
    label(pad?"B    Back          D-pad    Switch example          LB / RB    Faction":
              "Esc    Back          ←  →    Switch example          Tab    Faction",48,766,17,muted);
    button(restart,"Replay",pad?"X":"R",mouse);
    button(pause,s.paused?"Resume":"Pause",pad?"A":"SPACE",mouse,true);
}
} // namespace passives
