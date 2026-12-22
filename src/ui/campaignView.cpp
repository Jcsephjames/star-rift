#include "engineExhaust.hpp"
#include "bombs.hpp"
#include "enemies.hpp"
#include "pickups.hpp"
#include "scrap.hpp"
#include "effects.hpp"
#include <rlgl.h>
#include "campaign.hpp"
#include "playtestLog.hpp"
#include "shipHull.hpp"
#include "campaignStyle.hpp"
#include "orbitHud.hpp"
#include "arcadeInput.hpp"
#include "audio.hpp"
#include "globals.hpp"
#include "playfield.hpp"
#include "textures.hpp"
#include <cmath>

namespace campaign {
namespace hull = flight::hull;
namespace {
using flightView::hudPoint, flightView::visible, flightView::worldToHud;
// Labels follow their world anchor but keep the HUD's text size on small displays.
void caption(const char* text,int x,int y,int size,Color colour,bool backing=false) {
    const int pixels=int(size/worldToHud+.5f);
    if (backing) {
        const int width=ArcadeWidth(text,pixels)+18;
        DrawRectangle(x-width/2,y-4,width,pixels+8,dark);
    }
    centre(text,x,y,pixels,colour);
}
Vector2 offset(Vector2 p, Vector2 from) { return {p.x-from.x,p.y-from.y}; }
Vector2 radial(Vector2 p,float angle,float r) { return {p.x+r*cosf(angle),p.y+r*sinf(angle)}; }
float length(Vector2 p) { return std::hypot(p.x,p.y); }
void diamond(Vector2 p,float r,Color c) { DrawPoly(p,4,r,0,c); }
constexpr Color relicGold{255,217,112,255};
constexpr float relicBurstTime=1.6f;

void drawRelic(Vector2 p,float t) {
    if (!visible(p,90)) return;
    const float pulse=.5f+.5f*sinf(t*3);
    DrawCircleGradient(int(p.x),int(p.y),66,Fade(relicGold,.28f+.18f*pulse),BLANK);
    DrawCircleV(p,26,{45,28,29,235});
    // A glint travels around the broken outer ring of a faceted compass rose.
    for (int i=0;i<4;++i) {
        const float a=90*i+t*24;
        DrawRing(p,29,31,a,a+67,18,relicGold);
        diamond(radial(p,a*DEG2RAD,30),i ? 2 : 4,WHITE);
    }
    for (int i=0;i<8;++i) {
        const float a=i*PI/4;
        const Vector2 tip=radial(p,a,i%2 ? 12 : 19+4*pulse);
        DrawTriangle(p,tip,radial(p,a-PI/8,7),{221,134,44,255});
        DrawTriangle(p,radial(p,a+PI/8,7),tip,relicGold);
    }
    diamond(p,5,WHITE);
    caption("RIFT RELIC",int(p.x),int(p.y)+(hudPoint(p).y<185 ? 44 : -62),16,relicGold,true);
}

void relicPickup(Vector2 p,Vector2 ship,float age) {
    const float k=std::min(1.f,age/.6f);
    if (k<1) {
        const Color glow=Fade(relicGold,1-k);
        DrawRing(p,25+k*70,28+k*70,0,360,60,glow);
        for (int i=0;i<12;++i)
            diamond(radial(p,i*PI/6,25+k*(i%2 ? 48 : 92)),4*(1-k),glow);
    }
    const float alpha=std::min(1.f,(relicBurstTime-age)*3);
    const int x=int(ship.x),y=int(ship.y)-130-int(10*k);
    DrawRectangle(x-143,y,286,72,Fade(ink,.9f*alpha));
    caption("RIFT RELIC ABOARD",x,y+8,18,Fade(relicGold,alpha));
    caption("Extract to keep it",x,y+41,15,Fade(paper,alpha));
}

Vector2 camera(const Flight& f) {
    return flightView::sectorOrigin(f.player.pos,worldWidth,worldHeight);
}

void perimeter(Vector2 cam) {
    if (cam.x>4 && cam.y>4 && cam.x+flightView::width<worldWidth-4 && cam.y+flightView::height<worldHeight-4) return;
    // The perimeter remains visible even when the camera stops following.
    DrawRectangleLinesEx({-cam.x,-cam.y,worldWidth,worldHeight},2,Fade(ice,.42f));
    for (int i=0;i<3800;i+=80) {
        for (float y : {0.f,worldHeight})
            if (visible({float(i),y},10,cam)) DrawRectangle(int(i-cam.x),int(y-cam.y)-2,9,5,ice);
        if (i<2600)
            for (float x : {0.f,worldWidth})
                if (visible({x,float(i)},10,cam)) DrawRectangle(int(x-cam.x)-2,int(i-cam.y),5,9,ice);
    }
}

// Three staggered droplets arc towards the moving ship over one harvest interval.
void siphon(Vector2 from,Vector2 to,float progress,const Ship& ship) {
    if (ship.systems.has(Module::Mining)) {
        const float pulse=sinf(PI*progress);
        DrawLineEx(to,from,8,Fade(violet,.2f+.18f*pulse));
        DrawLineEx(to,from,3,violet);
        DrawLineEx(to,from,1.3f,WHITE);
        DrawCircleV(from,4+pulse*4,Fade(violet,.75f));
        diamond(from,4,WHITE);
    }
    for (int i=0;i<3;++i) {
        Vector2 previous=from;
        for (int j=0;j<=14;++j) {
            const float u=std::clamp(progress*1.22f-i*.11f-j*.018f,0.f,1.f);
            const float s=u*u*(3-2*u), bend=4*s*(1-s);
            const float x=from.x+(to.x-from.x)*s+bend*(14-i*14);
            const float y=from.y+(to.y-from.y)*s-bend*(26+i*8);
            Vector2 p{2*roundf(x*.5f),2*roundf(y*.5f)};
            if (!j) {
                const float r=i ? 1.5f : 2.5f;
                DrawRectangleV({p.x-r,p.y-r},{2*r,2*r},i ? violet : WHITE);
                if (!i) {
                    DrawRectangleV({p.x-1,p.y-8},{2,16},Fade(WHITE,.7f));
                    DrawRectangleV({p.x-6,p.y-1},{12,2},Fade(WHITE,.7f));
                }
            } else if (u>0) {
                const float trail=1-j/15.f;
                DrawLineEx(previous,p,(i ? 3 : 5)*trail+1,Fade(violet,trail));
            }
            previous=p;
        }
    }
}

void tear(Texture2D atlas,const Flight& f,const Current& current,Vector2 cam) {
    const Vector2 p=offset(current.pos,cam);
    if (!visible(p,180)) return;
    // Two rows of 12 frames per depletion stage, with the next bright point on the torn edge.
    constexpr Vector2 sources[]={{-80,36},{-44,11},{-10,-20},{26,-33},{58,-47},{86,-63}};
    static_assert(pullsPerTear==sizeof(sources)/sizeof(*sources));
    const int stage=pullsPerTear-current.left, frame=int(f.elapsed*12)%24;
    const bool player=f.harvesting()==&current;
    float progress=player ? f.channel : 0;
    // All collectors tap the same stock. The next completed pull closes one segment.
    for (const auto& wing : f.wings)
        if (f.harvesting(wing)==&current) progress=std::max(progress,wing.channel);
    const bool active=progress>0;
    const float closing=active ? std::clamp((progress-.65f)/.35f,0.f,1.f) : 0.f;
    auto drawStage=[&](int index,float alpha) {
        if (!atlas.id || index==pullsPerTear || alpha<=0) return;
        Rectangle src{144.f*(frame%12),128.f*(index*2+frame/12),144,128};
        DrawTexturePro(atlas,src,{p.x,p.y,288,256},{144,128},0,Fade(WHITE,alpha));
    };
    drawStage(stage,1-closing);
    drawStage(stage+1,closing);

    // The tear heals from the left. Its actual flight radius never shrinks.
    for (int i=0;i<16;++i) {
        const float angle=i*PI/8, spread=i%2 ? .028f : .065f;
        Color c=Fade(violet,(i%2 ? .52f : .84f)*(active ? 1.f : .72f));
        DrawLineEx(radial(p,angle-spread,currentRadius),radial(p,angle+spread,currentRadius),2,c);
        if (i%4==0) DrawLineEx(radial(p,angle,currentRadius-5),radial(p,angle,currentRadius),2,c);
    }
    const Vector2 source{p.x+sources[stage].x,p.y+sources[stage].y};
    if (player) siphon(source,offset(f.player.pos,cam),f.channel,f.player);
    for (const auto& wing : f.wings)
        if (f.harvesting(wing)==&current) siphon(source,offset(wing.ship.pos,cam),wing.channel,wing.ship);
    caption(active ? "HARVESTING" : "VEIL TEAR",int(p.x),int(p.y)-168,16,active ? paper : violet);
    for (int i=0;i<pullsPerTear;++i) {
        const float fill=i<stage ? 0 : (active && i==stage ? 1-progress : 1);
        bar(int(p.x)-40+14*i,int(p.y)-141,11,4,fill,violet);
    }
}

const Ship* collector(const Flight& f,int berth) {
    if (berth<0) return &f.player;
    for (const auto& wing : f.wings) if (wing.berth==berth) return &wing.ship;
    return nullptr;
}

// Keep the beam locked to the collecting ship as it banks away from the pickup.
void tractorBeam(Vector2 from,Vector2 to,float progress) {
    const auto head=Vector2Lerp(from,to,progress*progress);
    const float alpha=1-progress;
    DrawLineEx(head,to,8,Fade(amber,.19f*alpha));
    DrawLineEx(head,to,1.8f,Fade(amber,.86f*alpha));
    for (int i=0;i<3;++i) {
        const auto p=Vector2Lerp(head,to,fmodf(progress*1.6f+i/3.f,1.f));
        DrawCircleLinesV(p,3+3*alpha,Fade(amber,alpha));
    }
    diamond(head,6*alpha,amber);
    diamond(head,3*alpha,WHITE);
}

void drawMine(const Flight& f,Vector2 cam,Texture2D rig,Texture2D atlas) {
    const Vector2 hub=offset(mine::hub,cam);
    const float t=f.elapsed;
    DrawCircleGradient(int(hub.x),int(hub.y),420,Fade(violet,.2f),BLANK);
    DrawCenteredSprite(rig,hub,1920,0,WHITE);
    // The central tear is machinery, separate from the three fly-through rings.
    const int frame=int(t*12)%24;
    if (atlas.id)
        DrawTexturePro(atlas,{144.f*(frame%12),128.f*(frame/12),144,128},
                       {hub.x,hub.y,324,288},{162,144},0,WHITE);
    for (int j=0;j<6;++j) {
        float angle=t*31+j*60;
        DrawRing(hub,112,118,angle,angle+32,16,violet);
    }
    for (int i=0;i<3;++i) {
        const Vector2 site=offset(mine::sites[i],cam);
        const auto owner=f.mine.owner[i];
        const bool friendly=owner==Control::Friendly;
        const Color c=owner==Control::Neutral ? ice : styleFor(friendly ? f.factionId() : f.opponent()).accent;
        const Vector2 d=offset(hub,site);
        const float angle=atan2f(d.y,d.x);
        // Glowing slugs follow the pipes all the way into the refinery.
        for (int j=0;j<5;++j) {
            const float u=fmodf(t*.31f+j*.2f,1.f);
            const float r=94+u*(length(d)-369);
            const Vector2 pos=radial(site,angle,r);
            const Color glow=owner==Control::Neutral ? violet : c;
            DrawCircleGradient(int(pos.x),int(pos.y),28,Fade(glow,.7f),BLANK);
            DrawLineEx(pos,radial(pos,angle,18),6,glow);
        }
        if (!visible(site,190)) continue;
        DrawCircleV(site,mine::radius,Fade(c,.09f));
        for (int j=0;j<3;++j)
            DrawRing(site,mine::radius-4,mine::radius,j*120+4,j*120+116,44,c);
        for (int j=0;j<12;++j) {
            float a=j*PI/6;
            DrawLineEx(radial(site,a,128),radial(site,a,137),3,c);
        }
        centre(TextFormat("%c",'A'+i),int(site.x),int(site.y)-21,42,c);
        const bool underAttack=!f.complete() && f.mine.takeover[i]>0;
        if (underAttack)
            DrawRing(site,129,137,-90,-90+360*f.mine.takeover[i]/mine::takeoverSeconds,90,{255,103,131,255});
        const char* status=f.mine.contested[i] ? "CONTESTED" : underAttack ? "UNDER ATTACK" :
                            owner==Control::Neutral ? "CLAIM" : friendly ? "HELD" : "RETAKE";
        if (!f.complete()) {
            const int y=int(site.y)+(hudPoint(site).y<275 ? 154 : -177);
            caption(status,int(site.x),y,17,underAttack?paper:c,true);
        }
    }
}

void drawWreck(Vector2 p,float t) {
    const Color signal=styleFor(Faction::Outcasts).accent;
    const float pulse=.5f+.5f*sinf(t*4);
    DrawCircleGradient(int(p.x),int(p.y),25,Fade(signal,.25f+.2f*pulse),BLANK);
    // Broken plating stays distinct from Veilstone and a pilot's rescue cross.
    for (int i=0;i<5;++i) {
        const Vector2 chip=radial(p,i*2.4f,3+i*2.5f);
        DrawRectanglePro({chip.x,chip.y,9.f-i,4},{4,2},i*51.f+t*12,i%2 ? muted : steel);
    }
    diamond(p,2+2*pulse,signal);
    for (int a : {-30,150}) DrawRing(p,17,19,a,a+60,12,signal);
}

void drawScrap(Vector2 p,float t,const ScrapDrop& drop) {
    if (!visible(p,36)) return;
    const float alpha=std::min(1.f,drop.remaining/2);
    const float radius=std::min(20.f,14.f+.08f*drop.amount);
    DrawCircleGradient(int(p.x),int(p.y),32,Fade(amber,.6f*alpha),BLANK);
    DrawPoly(p,6,radius,30,Fade(ink,alpha));
    DrawPolyLinesEx(p,6,radius,30,2,Fade(amber,alpha));
    DrawScrapIcon(p,.67f*radius,t*40,alpha,drop.amount);
}

void drawCargo(Vector2 p,float t) {
    if (!visible(p,100)) return;
    DrawCircleGradient(int(p.x),int(p.y),cargoRadius,Fade(ice,.25f),BLANK);
    for (int i=0;i<4;++i) {
        const float a=t*26+i*90;
        DrawRing(p,cargoRadius-2,cargoRadius,a,a+58,18,mint);
    }
    // Banded cargo cases have a square silhouette distinct from rescue pods.
    const int x=int(p.x), y=int(p.y+3*sinf(t*2));
    DrawRectangle(x-26,y-18,52,36,ink);
    DrawRectangle(x-23,y-15,46,30,{122,78,44,255});
    DrawRectangle(x-23,y-15,46,6,amber);
    for (int dx : {-17,11}) DrawRectangle(x+dx,y-17,6,34,muted);
    DrawRectangle(x-6,y-4,12,8,mint);
    caption("CARGO POD",x,y-56,15,mint,true);
}

void drawMothership(const Flight& f,Vector2 cam) {
    const auto& boss=f.mothership;
    const auto& style=styleFor(f.opponent());
    const Vector2 hub=offset(boss.core().pos,cam);
    const bool shielded=f.progress<Mothership::pylons;
    const float t=f.elapsed;
    const Color power=style.accent;
    // Each live connection feeds its own section of the central shield.
    for (int i=0;i<Mothership::pylons;++i) {
        const auto& node=boss.nodes[i];
        if (!node.hp) continue;
        const Vector2 p=offset(node.pos,cam);
        DrawLineEx(p,hub,10,Fade(power,.14f));
        DrawLineEx(p,hub,2,Fade(power,.66f));
        for (int k=0;k<4;++k) {
            const float u=fmodf(t*.27f+k*.25f,1.f);
            diamond({p.x+(hub.x-p.x)*u,p.y+(hub.y-p.y)*u},5,power);
        }
    }

    const Texture2D flagship=f.opponent()==Faction::Relay ? lastLightTexture :
        f.opponent()==Faction::Foundry ? furnaceExposed : outcastRook;
    DrawCircleGradient(int(hub.x),int(hub.y),330,Fade(power,.3f),BLANK);
    DrawCenteredSprite(flagship,hub,485,270,f.complete() ? Color{64,65,69,200} : WHITE);
    if (shielded) {
        DrawCircleV(hub,246,Fade(ice,.09f));
        for (int i=0;i<Mothership::pylons;++i) {
            if (!boss.nodes[i].hp) continue;
            const float a=t*14+i*120;
            DrawRing(hub,241,246,a,a+115,64,ice);
            DrawRing(hub,250,252,a+19,a+96,40,Fade(ice,.65f));
        }
    }

    for (int i=0;i<=Mothership::pylons;++i) {
        const auto& node=boss.nodes[i];
        const bool core=i==Mothership::pylons;
        const Vector2 p=offset(node.pos,cam);
        if (!visible(p,140)) continue;
        const float r=node.radius;
        const bool locked=core && shielded;
        const Color c=node.flash>0 ? WHITE : locked ? ice : core ? amber : power;
        DrawPoly(p,8,r,22.5f,steel);
        DrawPoly(p,8,r-5,22.5f,ink);
        if (!node.hp) {
            for (int j=0;j<6;++j)
                DrawPoly(radial(p,j*PI/3,r*.73f),4,7,j*31.f,muted);
            continue;
        }
        for (int j=0;j<8;++j) {
            const float a=j*45+t*(core ? -23.f : 19.f);
            DrawRing(p,r-11,r-5,a,a+34,9,c);
        }
        DrawCircleGradient(int(p.x),int(p.y),r-12,c,Fade(c,.10f));
        DrawPoly(p,6,r*(.33f+.045f*sinf(t*4)),t*25,c);
        diamond(p,r*.15f,WHITE);
        const char* name=core ? (locked ? "CORE SHIELDED" : "EXPOSED CORE") :
                         TextFormat("PYLON %c",'A'+i);
        const int x=int(p.x), y=int(p.y)+(hudPoint(p).y<225 ? int(r)+10 : -int(r)-50);
        DrawRectangle(x-106,y,212,42,dark);
        caption(name,x,y+4,16,c);
        bar(x-86,y+30,172,6,float(node.hp)/node.maxHp,c);
    }

    if (boss.pulse) {
        const float charge=1-boss.timer/Mothership::warningSeconds;
        const Color danger{255,100,79,255};
        auto pulseZone = [&](Vector2 mark) {
            DrawCircleV(mark,blastRadius,Fade(danger,.08f+.16f*charge));
            DrawRing(mark,blastRadius-3,blastRadius,0,360,80,danger);
            DrawRing(mark,blastRadius-11,blastRadius-6,-90,-90+360*charge,80,paper);
            const float radius=blastRadius*(1-charge);
            DrawRing(mark,std::max(0.f,radius-2),radius,0,360,64,danger);
        };
        const auto mark=offset(*boss.pulse,cam);
        pulseZone(mark);
        if (boss.echo) pulseZone(offset(*boss.echo,cam));
        caption(boss.echo ? "DOUBLE PULSE" : "PULSE ZONE",int(mark.x),int(mark.y)-129,16,danger,true);
    }
}

Texture2D flightSprite(const CampaignCraft& craft) {
    return StyledShipTexture(shipFor(craft).texture,ShipStyle::Modern);
}

void drawFighter(const Flight& f,const Enemy& e,Vector2 p) {
    const auto& craft=craftFor(f.opponent(),e.model);
    const auto sprite=flightSprite(craft);
    const hull::Pose body(craft.id,p,flight::forward(e.pilot.direction));
    if (e.pilot.telegraphTimer>0) {
        const auto aim=flight::forward(e.pilot.pendingFireDirection);
        for (int i=0;i<body.guns();++i)
            DrawMuzzleTelegraph(body.muzzle(i),body.shot(i,aim),e.pilot.telegraphTimer);
    }
    DrawFlightShip(sprite,body,e.pilot.direction,e.pilot.hitFlashTimer);
    const bool outcast=f.opponent()==Faction::Outcasts;
    const Color hostile=outcast ? styleFor(f.opponent()).accent : Color{255,117,86,255};
    float markerY=p.y-37;
    if (e.maxHp>rift::fighterStats(EnemyTier::GRUNT).hull)
        bar(int(p.x)-22,int(markerY)-17,44,5,float(e.hp)/e.maxHp,hostile);
    if (outcast && e.magpieHull()) {
        markerY-=14;
        caption("SALVAGER",int(p.x),int(markerY)-27,13,hostile,true);
    }
    for (float side : {-1.f,1.f})
        DrawLineEx({p.x+side*6,markerY-4},{p.x,markerY},2.5f,hostile);
}

void ship(const Flight& f,Vector2 cam,const Escort* wing=nullptr) {
    const float pull=std::min(1.f,f.transit*1.6f);
    const float shrink=1-pull*pull;
    if (shrink<=0) return;
    const Ship& s=wing ? wing->ship : f.player;
    const auto& craft=wing ? craftFor(f.factionId(),wing->craft) : f.leadCraft();
    const auto sprite=flightSprite(craft);
    Vector2 p=offset(s.pos,cam);
    p.x+=(f.rift.x-s.pos.x)*(1-shrink);
    p.y+=(f.rift.y-s.pos.y)*(1-shrink);
    if (!sprite.id) return;
    const hull::Pose body(craft.id,p,s.dir,wing ? wing->roll : f.roll);
    if (!wing && !f.crossing()) {
        // Separate the lead from bright terrain and keep a visible engine
        // point on the narrow Drafts, even when banked edge-on.
        DrawCircleGradient(int(p.x),int(p.y),60,Fade(dark,.9f),Fade(dark,0));
        const float aft=sprite.height*body.along*.42f;
        const Vector2 engine{p.x-s.dir.x*aft,p.y-s.dir.y*aft};
        const Color glow=f.boosting ? ice : amber;
        DrawCircleGradient(int(engine.x),int(engine.y),f.boosting ? 28 : 18,glow,Fade(glow,0));
    }
    const float angle=atan2f(s.dir.y,s.dir.x)*RAD2DEG+90;
    const EquippedHull fitted(body,s.systems,f.elapsed);
    fitted.draw(sprite,body,angle,0,WHITE,shrink);
    if (wing && !f.crossing()) {
        const auto& style=styleFor(f.factionId());
        const char* callsign=wing->pilotId>=0 ? pilotFor(f.factionId(),wing->pilotId).callsign :
                             TextFormat("%s %02d",roleName(wing->role),wing->berth+1);
        const int y=int(p.y+std::max(40.f,fitted.extent+3));
        caption(callsign,int(p.x),y,13,f.effectiveOrder(*wing)==Order::Mine ? violet : style.accent);
        if (s.systems.maxShield)
            bar(int(p.x)-27,y+17,54,3,float(s.systems.shield)/s.systems.maxShield,ice);
        bar(int(p.x)-27,y+22,54,4,float(s.hp)/s.maxHp,mint);
    }
}

}

void Command::tickFlight(float dt) {
    // Let the last explosion play without advancing the sortie or replaying its events.
    UpdateEngineExhaust(dt);
    UpdateEffects(dt);
    for (auto& b : bursts) b.age+=dt;
    bursts.erase(std::remove_if(bursts.begin(),bursts.end(),[](const Burst& b){
        return b.age>(b.kind==Effect::Relic ? relicBurstTime : b.kind==Effect::Harvest ? .6f : .4f);
    }),bursts.end());
    if (deathDelay>0) {
        deathDelay=std::max(0.f,deathDelay-dt);
        if (deathDelay==0) finish(false);
        return;
    }
    const Input input=ReadFlightControls(orders.consumed);
    const bool inbound=flight.approaching(), crossing=flight.crossing();
    const bool pulse=flight.mothership.pulse.has_value();
    const std::array owners{flight.mine.owner[0],flight.mine.owner[1],flight.mine.owner[2]};
    const int shipments=flight.mine.rivalScore;
    const float untilShipment=flight.mine.untilShipment;
    const Vector2 priorCamera=camera(flight);
    flight.update(dt,input);
    SampleCampaignPlaytestLog(flight,input.brake && !flight.roll.dodging(),dt);
    if (!crossing && flight.crossing()) LogCampaignPlaytestEvent(flight,"rift","crossing");
    if (!pulse && flight.mothership.pulse) {
        const auto pos=*flight.mothership.pulse;
        const PlaytestContact target{pos.x,pos.y,0,0,-1};
        LogCampaignPlaytestEvent(flight,"pulse_warning","mothership",flight.mothership.timer,
                                flight.mothership.echo.has_value(),0,0,&target);
    }
    if (flight.mineMission()) {
        for (unsigned i=0; i<owners.size(); ++i)
            if (owners[i]!=flight.mine.owner[i])
                LogCampaignPlaytestEvent(flight,"mine_control","extractor",i,int(flight.mine.owner[i]),int(owners[i]));
        if (!inbound && flight.mine.untilShipment>untilShipment)
            LogCampaignPlaytestEvent(flight,"mine_shipment","result",int(flight.mine.lastShipment),
                                    flight.progress,flight.mine.rivalScore,flight.mine.rivalScore-shipments);
    }
    radio.UpdateCampaign(dt,flight);
    const bool arrived=inbound && !flight.approaching();
    if (arrived) {
        LogCampaignPlaytestEvent(flight,"rift","arrived");
        InitEffects();
        bursts.clear();
    }
    const Vector2 cam=camera(flight);
    // The starfield is drawn at canvas scale, outside the world transform.
    stars.Update(dt,arrived ? Vector2{} : Vector2Scale(offset(cam,priorCamera),flightView::zoom));
    if (!flight.crossing() && flight.player.hp>0) {
        const float length=hull::layout(flight.leadCraft().id).combatScale*flight.roll.lengthFactor();
        EmitEngineExhaust(PilotExhaust(flight.player.pos,flight.player.dir,length,
                                       flight.roll.reversing()?0.f:input.turnRate,
                                       input.brake && !flight.roll.dodging(),flight.boosting));
        for (const auto& wing : flight.wings) {
            const auto& s=wing.ship;
            if (s.hp<=0 || !visible(offset(s.pos,cam),240)) continue;
            const auto& craft=craftFor(flight.factionId(),wing.craft);
            EmitEngineExhaust(PilotExhaust(s.pos,s.dir,hull::layout(craft.id).combatScale,
                                           wing.input.turnRate,wing.input.brake,wing.input.boost));
        }
        for (const auto& e : flight.enemies) {
            if (!e.fighter || !visible(offset(e.pos,cam),240)) continue;
            const auto& craft=craftFor(flight.opponent(),e.model);
            EmitEngineExhaust(FighterExhaust(e.pos,hull::layout(craft.id).combatScale,e.pilot));
        }
    }
    bool pulseHeard=false;
    for (const auto& e : flight.events) {
        Vector2 pos=e.pos;
        // A distant escort can be fighting on another extractor. Its impacts
        // must not shake the player's camera or drown out the local dogfight.
        if (e.type==Effect::ShipDestroyed || e.type==Effect::PylonDown || e.type==Effect::CoreDown ||
            e.type==Effect::Damage || e.type==Effect::BombBlast || e.type==Effect::Blast || e.type==Effect::Destroy ||
            e.type==Effect::Tailshot || e.type==Effect::Hit || e.type==Effect::Fire || e.type==Effect::EnemyFire ||
            e.type==Effect::Salvage || e.type==Effect::Scrap || e.tractored) {
            const auto* tug=e.tractored ? collector(flight,e.berth) : nullptr;
            const float margin=tug ? tug->systems.tractorReach() :
                e.type==Effect::BombBlast || e.type==Effect::Blast ? blastRadius : 90.f;
            if (!visible(offset(pos,cam),margin)) continue;
        }
        if (e.tractored) bursts.push_back({pos,e.type,0,e.amount,e.berth});
        const bool directional=e.incoming.x!=0 || e.incoming.y!=0;
        switch (e.type) {
        case Effect::BombPlaced:
        case Effect::DroneRepair: continue;
        case Effect::Rift: PlaySfx(SfxId::EMP_PULSE); continue;
        case Effect::Fire: PlaySfx(SfxId::LASER_FIRE); break;
        case Effect::EnemyFire: PlaySfx(SfxId::ENEMY_LASER_FIRE); continue;
        case Effect::Hit:
            if (directional) {
                SpawnLaserImpact(e.pos,e.incoming);
                continue;
            }
            PlaySfx(SfxId::LASER_IMPACT);
            break;
        case Effect::Tailshot:
            SpawnFloatingText({pos.x,pos.y-34},"Tailshot!",mint);
            continue;
        case Effect::Repair:
            SpawnHealingText({pos.x,pos.y-36},float(e.amount));
            PlaySfx(SfxId::HEALTH_PICKUP);
            continue;
        case Effect::Rearm:
            SpawnFloatingText({pos.x,pos.y-36},"+1 BOMB",BOMB_GOLD);
            PlaySfx(SfxId::SCRAP_PICKUP);
            continue;
        case Effect::Wave:
            PlaySfx(SfxId::WAVE_ANNOUNCE);
            continue;
        case Effect::ShipDestroyed:
            SpawnShipKillText(e.pos,e.kill);
            SpawnShipExplosion(e.pos);
            continue;
        case Effect::Destroy: PlaySfx(SfxId::EXPLOSION_SMALL); break;
        case Effect::BombBlast:
            SpawnBombDetonation(e.pos, bomb::blastRadius, e.source==DamageSource::EnemyBomb);
            continue;
        case Effect::Blast:
            if (!flight.operation.finale || !pulseHeard) PlaySfx(SfxId::EXPLOSION_LARGE);
            pulseHeard=true;
            break;
        case Effect::Harvest:
            // Let the amount rise from the ship's outer side, clear of the incoming stream.
            if (const auto* ship=collector(flight,e.berth)) pos=ship->pos;
            pos.x+=pos.x<e.pos.x ? -56.f : 56.f;
            PlaySfx(SfxId::SCRAP_PICKUP);
            break;
        case Effect::Collect: PlaySfx(SfxId::SCRAP_PICKUP); break;
        case Effect::Cargo:
            SpawnFloatingText(e.pos,TextFormat("CARGO  %d / %d",e.amount,cargoGoal),mint);
            PlaySfx(SfxId::SCRAP_PICKUP);
            break;
        case Effect::PylonDown:
        case Effect::CoreDown:
            SpawnFloatingText(e.pos,e.type==Effect::CoreDown ? "CORE DESTROYED" :
                e.amount==Mothership::pylons ? "SHIELD DOWN" : "PYLON DOWN",amber);
            if (e.type==Effect::CoreDown) {
                for (int i=0;i<6;++i)
                    SpawnExplosion(radial(e.pos,i*PI/3,125),MEDIUM,false,ImpactMaterial::Metal);
                SpawnExplosion(e.pos,LARGE,true,ImpactMaterial::Metal);
            } else SpawnShipExplosion(e.pos);
            break;
        case Effect::Relic: PlaySfx(SfxId::LEGENDARY_DRAFT_OPEN); break;
        case Effect::Scrap:
            SpawnFloatingText({pos.x,pos.y-62},TextFormat("+%d SCRAP",e.amount),amber);
            PlaySfx(SfxId::SCRAP_PICKUP);
            continue;
        case Effect::Salvage:
            SpawnFloatingText(e.pos,e.amount ? TextFormat("+%d SCRAP  +%d CR",wreckScrap,e.amount) : "SALVAGED  +1 RAIDER",
                              e.amount ? amber : styleFor(Faction::Outcasts).accent);
            if (e.amount) PlaySfx(SfxId::SCRAP_PICKUP);
            continue;
        case Effect::Rescue: PlaySfx(SfxId::HEALTH_PICKUP); break;
        case Effect::Damage:
            if (e.absorbed>0) bursts.push_back({pos,Effect::Damage,0,e.absorbed});
            if (e.berth<0 && e.amount>0) {
                TriggerPlayerHitShake(float(e.amount));
                if (e.source==DamageSource::FriendlyRam || e.source==DamageSource::SquadronBomb) {
                    const char* cause = e.source==DamageSource::FriendlyRam ? "COLLISION" : "SQUADRON BOMB";
                    SpawnFloatingText({pos.x,pos.y-36},TextFormat("%s  -%d",cause,e.amount),BOMB_GOLD);
                }
            }
            if (directional) SpawnLaserImpact(e.pos,e.incoming);
            continue;
        case Effect::Complete: PlaySfx(SfxId::WAVE_ANNOUNCE); break;
        }
        if (e.type!=Effect::Fire) bursts.push_back({pos,e.type,0,e.amount});
    }
    if (flight.failed && flight.player.hp<=0) deathDelay=.72f;
    else if (flight.failed || flight.extracted) finish(false);
}

void Command::drawFlight() const {
    const auto& f=flight;
    Vector2 cam=camera(f);
    if (page==Mission) {
        const Vector2 shake=GetShakeOffset();
        cam.x+=shake.x/flightView::zoom;
        cam.y+=shake.y/flightView::zoom;
    }
    const Vector2 playerPos=offset(f.player.pos,cam);
    float t=f.elapsed;
    // Command::draw is in HUD space. Zoom only the sector and its occupants.
    rlPushMatrix();
    rlScalef(worldToHud,worldToHud,1);
    perimeter(cam);
    const Vector2 riftPos=offset(f.rift,cam);
    starRift.draw(riftPos,f);
    if (f.mineMission() && !f.approaching()) drawMine(f,cam,mineRig,veilTear);
    if (f.operation.finale && !f.approaching()) drawMothership(f,cam);
    else if (f.operation.retrieval) {
        for (Vector2 pod : f.cargo) drawCargo(offset(pod,cam),t);
    } else if ((f.mission==0 || f.mission==2) && !f.riftTarget()) {
        Vector2 site=offset(f.beacon,cam);
        float r=f.mission==0 ? rescueRadius : patrolRadius;
        DrawCircleV(site,r,Fade(mint,.055f));
        DrawRing(site,r-3,r,0,360,120,mint);
        if (f.mission==0) {
            const auto& surveyShip=shipFor(craftFor(f.factionId(),1));
            DrawCenteredSprite(StyledShipTexture(surveyShip.texture,ShipStyle::Modern),site,74,131,{148,161,167,255});
            cross(int(site.x)+38,int(site.y)-36,12,amber);
            DrawCircleLinesV(site,34+fmodf(t,1.5f)*42,Fade(amber,1-fmodf(t,1.5f)/1.5f));
        }
        if (hudPoint(site).x>85 && hudPoint(site).x<uiWidth-85)
            caption(f.mission==0 ? "DISTRESS BEACON" : "PATROL",int(site.x),int(site.y)-72,17,mint);
    }
    const Current* activeTear=f.harvesting();
    for (const auto& c : f.currents) if (c.left) tear(veilTear,f,c,cam);
    for (Vector2 stone : f.stones) {
        Vector2 p=offset(stone,cam);
        DrawCircleGradient(int(p.x),int(p.y),32,{58,166,253,158},{25,73,154,0});
        diamond(p,13+2*sinf(3*t),ice);
        diamond(p,8,{45,120,205,255});
        diamond({p.x-3,p.y-4},4,WHITE);
    }
    if (f.relicPosition) drawRelic(offset(*f.relicPosition,cam),t);
    for (Vector2 wreck : f.wrecks) drawWreck(offset(wreck,cam),t);
    for (const auto& drop : f.scrapDrops) drawScrap(offset(drop.pos,cam),t,drop);
    for (const auto& gate : f.portals) {
        const Vector2 p=offset(gate.pos,cam);
        DrawSpawnPortal(std::clamp(p.x,4.f,flightView::width-4.f),std::clamp(p.y,55.f,flightView::height-55.f),
                        p.x<playerPos.x,1-gate.remaining/rift::spawnWarning,.85f+.15f*sinf(t*7));
    }
    for (const auto& drop : f.supplies) {
        const Vector2 p=offset(drop.pos,cam);
        if (!visible(p,36)) continue;
        if (drop.repair) DrawRepairPickup(p,float(drop.repair),drop.remaining);
        else DrawBombPickup(p,drop.remaining,ShipStyle::Modern);
    }
    const flight::View view{cam,flightView::zoom};
    rlPushMatrix();
    rlTranslatef(-cam.x,-cam.y,0);
    DrawAllEngineExhaust(view);
    for (const auto& bolt : f.bolts) if (bolt.fromEnemy) bolt.Draw(view);
    rlPopMatrix();
    for (auto& e : f.enemies) {
        Vector2 p=offset(e.pos,cam);
        if (!visible(p,170)) continue;
        if (e.fighter) {
            drawFighter(f,e,p);
            continue;
        }
        if (e.fuse>0) {
            DrawCircleV(p,blastRadius,Fade(amber,.07f+.14f*e.fuse));
            DrawRing(p,blastRadius-3,blastRadius,0,360,76,amber);
            DrawRing(p,blastRadius-11,blastRadius-6,-90,-90+360*e.fuse,76,paper);
        }
        if (e.volatileType) creatures.drawVolatile(p,e.fuse,t);
        else creatures.drawZombie(p,e.creatureFacing,e.skullHusk,t);
    }
    // Draw the original Arcade effects in sector coordinates, leaving the HUD fixed.
    rlPushMatrix();
    rlTranslatef(-cam.x,-cam.y,0);
    DrawEffects();
    DrawActiveBombs(f.rack,ShipStyle::Modern,BombWarning::Squadron,view);
    for (const auto& wing : f.wings) DrawActiveBombs(wing.rack,ShipStyle::Modern,BombWarning::Squadron,view);
    DrawActiveBombs(f.hostileBombs,ShipStyle::Modern,BombWarning::Hostile,view);
    for (const auto& bolt : f.bolts) if (!bolt.fromEnemy) bolt.Draw(view);
    rlPopMatrix();
    for (const auto& b : bursts) {
        Vector2 p=offset(b.pos,cam);
        if (b.kind==Effect::Relic) {
            relicPickup(p,playerPos,b.age);
            continue;
        }
        if (b.kind==Effect::Harvest) {
            const float k=b.age/.6f;
            const int x=int(p.x), y=int(p.y)-36-int(k*19);
            const char* text=TextFormat("+%d Aether",b.amount);
            const float alpha=std::min(1.f,4*(1-k));
            caption(text,x+1,y+2,17,Fade(BLACK,alpha));
            caption(text,x,y,17,Fade(mint,alpha));
            continue;
        }
        const float k=b.age/.4f;
        if (b.kind==Effect::Scrap || b.kind==Effect::Repair || b.kind==Effect::Rearm) {
            if (const auto* ship=collector(f,b.berth); ship && ship->hp>0)
                tractorBeam(p,offset(ship->pos,cam),k);
            continue;
        }
        if (b.kind==Effect::Damage) {
            const float r=10+42*k;
            DrawRing(p,r-4,r,0,360,36,Fade(ice,1-k));
            DrawCircleGradient(int(p.x),int(p.y),r,Fade(ice,.48f*(1-k)),BLANK);
            continue;
        }
        Color c=Fade(b.kind==Effect::Collect || b.kind==Effect::Rescue || b.kind==Effect::Cargo ? mint : violet,1-k);
        float r=6+k*(b.kind==Effect::Blast ? blastRadius : b.kind==Effect::Hit ? 20 : 60);
        DrawRing(p,r-4,r,0,360,36,c);
        for (int i=0;i<10;++i) diamond(radial(p,i*2.4f,r*(1+i*.06f)),4-3*k,c);
    }
    for (const auto& wing : f.wings) {
        if (wing.ship.hp>0) ship(f,cam,&wing);
        if (!wing.pod) continue;
        Vector2 pod=offset(wing.ship.pos,cam);
        cross(int(pod.x),int(pod.y),15,amber);
        DrawCircleLinesV(pod,31+sinf(t*5)*5,amber);
        caption(TextFormat("RECOVER %s",pilotFor(f.factionId(),wing.pilotId).callsign),int(pod.x),int(pod.y)-60,16,amber);
    }
    if (f.player.hp>0) ship(f,cam);
    if (f.player.hp>0 && f.channel>0 && !activeTear) {
        DrawRing(playerPos,48,53,-90,-90+360*f.channel,70,mint);
        caption("RESCUING",int(playerPos.x),int(playerPos.y)+60,15,paper);
    }
    rlPopMatrix();
    if (f.player.hp<=0) return;
    starRift.drawTransit(hudPoint(riftPos),f);
    if (!f.crossing()) orbit::draw(f,bridge,hudPoint(playerPos),orders.top());
}
}
