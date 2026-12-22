#pragma once
#include "arcadeText.hpp"
#include "roster.hpp"
#include <algorithm>
#include <cmath>

namespace passiveDemo {
// A scripted replay. All positions, effects and HUD values share one seekable clock.
struct Demo {
    static constexpr float duration=12;
    static constexpr Color white{234,242,246,255}, secondary{160,182,201,255},
        red{255,108,122,255}, blue{97,207,255,255}, yellow{255,198,101,255};
    Texture2D ships[fusion::mounts.size()]{}, scrap{}, bomb{}, rock{};

    bool load() {
        for (int faction=0;faction<3;++faction) {
            const auto& f=passives::factions[faction];
            for (int i=0;i<f.size;++i) {
                int id=f.hulls[i];
                ships[id]=LoadTexture(TextFormat("texture/factions/%s%s.png",
                    faction==2?"outcast-":"",fusion::mounts[id].asset));
                if (!ships[id].id) return false;
            }
        }
        scrap=LoadTexture("texture/steampunk/scrap.png");
        bomb=LoadTexture("texture/factions/bomb.png");
        rock=LoadTexture("texture/steampunk/asteroid-medium.png");
        return scrap.id && bomb.id && rock.id;
    }
    void unload() {
        for (auto tex:ships) if (tex.id) UnloadTexture(tex);
        for (auto tex:{scrap,bomb,rock}) if (tex.id) UnloadTexture(tex);
    }

    static float clamp(float t) { return std::clamp(t,0.f,1.f); }
    static float ease(float t) { t=clamp(t); return t*t*(3-2*t); }
    static void text(const char* msg,float x,float y,int size,Color c,float align=0) {
        DrawArcadeText(msg,int(x-align*ArcadeWidth(msg,size)),int(y),size,c);
    }
    static void sprite(Texture2D tex,Vector2 p,float span,float rotation,Color tint=WHITE) {
        if (!tex.id) return;
        const float scale=span/std::max(tex.width,tex.height);
        const float w=tex.width*scale,h=tex.height*scale;
        DrawTexturePro(tex,{0,0,float(tex.width),float(tex.height)},{p.x,p.y,w,h},{w*.5f,h*.5f},rotation,tint);
    }
    void field(float time,Color accent) const {
        DrawRectangle(0,86,1440,642,{7,13,24,255});
        DrawCircleGradient(715,374,286,Fade(accent,.071f),Fade(accent,0));
        unsigned seed=9005;
        auto random=[&] { seed=1664525*seed+1013904223; return ((seed>>8)&65535)/65536.f; };
        for (int i=0;i<420;++i) {
            float d=random(),x=1440-fmodf(random()*1440+time*(12+64*d*d),1440.f),y=89+random()*515;
            DrawRectangleV({x,y},{1+2*d,1+d},Fade(white,.16f+d*d*.7f));
        }
        for (int i=0;i<5;++i) {
            const float x=1540-fmodf(321*i+28*time,1640.f);
            sprite(rock,{x, i%2 ? 541.f-7*i : 206.f+6*i},65+17*i,75*i+time*3,{103,137,162,77});
        }
    }
    void craft(int id,Vector2 p,float t,Color c,bool enemy=false,float opacity=1,float heading=90) const {
        const float span=enemy?82:113;
        const float dir=heading==90?1.f:-1.f;
        DrawCircleGradient(int(p.x),int(p.y),span,Fade(c,.14f*opacity),Fade(c,0));
        Vector2 start{p.x-dir*.27f*span,p.y};
        for (int i=0;i<12;++i) {
            float f=i/12.f;
            DrawLineEx({start.x-dir*i*8,start.y},{start.x-dir*(i+1)*8,start.y},
                       (11-9*f)*(1+.09f*sinf(40*t+i)),Fade(c,.75f*(1-f)*opacity));
        }
        sprite(ships[id],p,span,heading,Fade(WHITE,opacity));
        if (!enemy) {
            DrawTriangle({p.x-6,p.y+67},{p.x,p.y+75},{p.x+6,p.y+67},c);
            text("YOU",p.x,p.y+81,13,c,.5f);
        }
    }
    static void shot(float from,float to,float y,float t,Color c) {
        if (t<0||t>1) return;
        float x=from+(to-from)*t,sign=to>from?1.f:-1.f;
        DrawLineEx({x-sign*88,y},{x,y},12,Fade(c,.15f));
        DrawLineEx({x-sign*62,y},{x,y},6,c);
        DrawLineEx({x-sign*41,y},{x,y},2.5f,white);
    }
    static void burst(Vector2 p,float t,Color c,float extent=98) {
        if (t<0||t>=1) return;
        const float r=extent*(1-(1-t)*(1-t)),a=1-t;
        DrawCircleGradient(int(p.x),int(p.y),r+26,Fade(c,.87f*a),Fade(c,0));
        DrawRing(p,r,r+4*a,0,360,64,Fade(c,.7f*a));
        for (int i=0;i<33;++i) {
            float angle=i*2.4f,l=(r+12)*(.4f+.8f*fmodf(i*.3751f,1.f));
            float dx=cosf(angle),dy=sinf(angle);
            DrawLineEx({p.x+dx*l,p.y+dy*l},{p.x+dx*(l+16*a),p.y+dy*(l+16*a)},2+i%3,Fade(i%4?c:white,a));
        }
    }
    static void tag(const char* msg,Vector2 p,float age,Color colour) {
        if (age<0||age>2) return;
        float a=1-ease((age-1.48f)/.52f),y=p.y-104-19*ease(age*2);
        text(msg,p.x,y+2,24,Fade(BLACK,a),.5f);
        text(msg,p.x,y,24,Fade(colour,a),.5f);
    }
    static void meter(const char* label,const char* value,float amount,Color c) {
        text(label,1096,121,16,secondary);
        text(value,1390,114,23,c,1);
        DrawRectangle(1096,153,294,6,{37,58,78,255});
        DrawRectangle(1096,153,int(294*clamp(amount)),6,c);
    }
    static void status(const char* msg,float amount,Color c) {
        text(msg,93,116,20,c);
        DrawRectangle(52,153,295,6,{37,58,78,255});
        DrawRectangle(52,153,int(295*clamp(amount)),6,c);
    }
    static void strip(int faction,int stage,float t,Color accent) {
        struct Step { const char* first; const char* second; };
        static constexpr Step steps[3][3]{
            {{"Hit a ship from behind","to recover 25 boost."},
             {"Dodge recovery is 25% shorter.","Each dodge still costs 100 boost."},
             {"After 8 s with no hull damage,","+15% damage until your hull is hit."}},
            {{"Deal 20% more collision damage","when you ram another ship."},
             {"Your explosives deal 15% more","damage across the blast."},
             {"Take 15% less damage from","enemies within 150 m."}},
            {{"Recover 15% more scrap from","each pickup."},
             {"Each scrap pickup cuts 0.5 s off","the longest equipment cooldown."},
             {"Beat the wave 5 leader to use","the rival captain's gear once."}}
        };
        for (int i=0;i<3;++i) {
            int x=48+i*448;
            bool active=i==stage;
            const Step& s=steps[faction][i];
            DrawRectangle(x,610,440,102,active?ColorLerp(Color{11,23,35,255},accent,.095f):Color{13,24,36,255});
            DrawRectangle(x,610,440,3,active?Fade(accent,.32f):Color{40,59,78,255});
            if (active) DrawRectangle(x,610,int(440*t/4),3,accent);
            text(TextFormat("0%d",i+1),x+17,626,16,active?accent:secondary);
            text(passives::factions[faction].effects[i].title,x+54,623,21,active?accent:white);
            text(s.first,x+54,653,17,active?white:secondary);
            text(s.second,x+54,676,17,active?white:secondary);
        }
    }

    void relay(int id,int stage,float t,Color c) const {
        float clean=stage==2&&t>=2.8f ? t-2.8f : stage*4+t;
        status(clean>=8?"Weapons  +15%":TextFormat("Clean flight   %.1f / 8 s",clean),clean/8,c);
        Vector2 p{481+38*t,362},target{994-15*t,362};
        if (stage==0) {
            craft(2,target,t,red,true);
            shot(p.x+42,target.x-25,p.y,(t-.71f)/.69f,c);
            burst({948,362},t-1.4f,yellow);
            tag("TAILSHOT",target,t-1.4f,yellow);
            tag("+25 BOOST",p,t-1.4f,c);
            meter("BOOST",t<1.4f?"200":"225",t<1.4f?200/325.f:225/325.f,blue);
        } else if (stage==1) {
            float roll=ease((t-.8f)/.5f);
            p.y+=85-169*roll;
            craft(2,{1030-32*t,447},t,red,true,1,-90);
            shot(982,66,447,(t-.4f)/1.55f,red);
            for (int i=1;i<=5;++i) {
                float old=ease((t-.8f-i*.07f)/.5f);
                if (roll>old) sprite(ships[id],{p.x-18*i,447-169*old},113,90,Fade(c,.38f-.057f*i));
            }
            tag("DODGE READY",p,t-1.675f,c);
            const float remaining=std::max(0.f,1.675f-t);
            if (t>=.8f&&t<1.675f) meter("DODGE",TextFormat("%.2f s",remaining),1-remaining/.875f,blue);
            else meter("DODGE","READY",1,blue);
        } else {
            craft(2,target,t,red,true,1,-90);
            shot(p.x+40,target.x-35,p.y,(t-.3f)/.68f,c);
            burst({949,362},t-.98f,yellow);
            tag("23 DAMAGE",target,t-.98f,c);
            shot(target.x-35,p.x+42,p.y,(t-2.15f)/.65f,red);
            burst({626,362},t-2.8f,red,68);
            tag("HULL HIT",p,t-2.8f,red);
            meter("WEAPON POWER",clean>=8?"115%":"100%",clean>=8?1.f:1/1.15f,c);
        }
        craft(id,p,t,c);
    }
    void foundry(int id,int stage,float t,Color c) const {
        const float age=t-1.45f;
        if (stage==0) {
            float f=ease(t/1.45f);
            Vector2 p{370+362*f+73*std::max(age,0.f),358};
            if (age<0) craft(9,{1004-184*f,358},t,red,true,1,-90);
            burst({801,358},age*.77f,yellow,165);
            craft(id,p,t,c);
            tag("60 DAMAGE",{879,358},age,yellow);
            status("Ram damage  +20%",1,c);
            meter("RAM",age<0?"50 base":"60 dealt",age<0?50/60.f:1,c);
        } else if (stage==1) {
            craft(id,{735+97*t,373},t,c);
            if (age<0) {
                sprite(bomb,{661,371},61,t*30);
                DrawRing({661,371},145,147,0,360,80,Fade(c,.48f+.28f*sinf(t*17)));
                craft(9,{345+t*190,371},t,red,true);
            }
            burst({661,371},age*.75f,yellow,163);
            tag("46 DAMAGE",{658,341},age,c);
            status("Blast damage  +15%",1,c);
            meter("BOMB BAY",age<0?"40 base":"46 dealt",age<0?40/46.f:1,c);
        } else {
            Vector2 p{575+15*t,379};
            float distance=330-223*ease(t/1.5f);
            DrawCircleV(p,180,Fade(c,.055f));
            for (int i=0;i<60;++i) DrawRing(p,179,181,i*6,i*6+3,2,Fade(c,.64f));
            text("150 m",p.x,174,16,c,.5f);
            craft(9,{p.x+1.2f*distance,p.y},t,red,true,1,-90);
            craft(id,p,t,c);
            shot(p.x+distance*1.2f-25,p.x+34,p.y,(t-1.5f)/.26f,red);
            burst({638,379},t-1.76f,c,65);
            tag("17 DAMAGE",{p.x+46,p.y},t-1.76f,yellow);
            status(distance<=150?"Damage taken  -15%":"Outside 150 m",distance<=150?1:0,c);
            meter("INCOMING",t<1.76f?"20 base":"17 taken",t<1.76f?1:.85f,c);
        }
    }
    void outcasts(int id,int stage,float t,Color c) const {
        const float age=t-1.5f;
        Vector2 p{477+78*t,377};
        if (stage!=2) {
            Vector2 pickup{866-164*t,377};
            if (age<0) {
                DrawCircleGradient(int(pickup.x),377,85,Fade(yellow,.26f),Fade(yellow,0));
                sprite(scrap,pickup,64,30*t);
                text("20 SCRAP",pickup.x,294,17,yellow,.5f);
            }
            burst({619,377},age,yellow);
            craft(id,p,t,c);
            if (!stage) {
                status("Scrap yield  +15%",1,c);
                meter("SCRAP",age<0?"20 / 100":"43 / 100",age<0?.2f:.43f,yellow);
                tag("+23 SCRAP",p,age,yellow);
            } else {
                float cooldown=7.5f-t-(age>=0?.5f:0);
                status("Equipment recharge",1-cooldown/10,c);
                meter("IMPACT SHIELD",TextFormat("%.1f s",cooldown),1-cooldown/10,blue);
                tag("-0.5 s COOLDOWN",p,age,c);
            }
        } else {
            if (t<.9f) craft(5,{898-48*t,377},t,red,true,1,-90);
            shot(p.x+40,828,377,(t-.24f)/.66f,c);
            burst({857,377},t-.9f,yellow,131);
            bool active=t>=2.4f;
            craft(id,p,t,c,false,active?.34f:1);
            if (active) {
                DrawRing(p,76,78,0,360,64,Fade(blue,.83f));
                shot(1280,80,377,(t-2.45f)/1.35f,red);
            }
            tag("PHASE CLOAK",p,t-.9f,blue);
            status(t<.9f?"Wave 5  ·  Wing leader":active?"Phase Cloak active":"Prototype acquired",t<.9f?0:1,c);
            meter("PHASE CLOAK",t<.9f?"—":active?"USED":"1 USE",t>=.9f&&!active?1:0,blue);
        }
    }
    void draw(int faction,int shipId,float elapsed,Color accent) const {
        const float clock=fmodf(std::max(0.f,elapsed),duration);
        const int stage=int(clock/4);
        const float t=clock-stage*4;
        field(clock,accent);
        if (!faction) relay(shipId,stage,t,accent);
        else if (faction==1) foundry(shipId,stage,t,accent);
        else outcasts(shipId,stage,t,accent);
        strip(faction,stage,t,accent);
    }
};
}
