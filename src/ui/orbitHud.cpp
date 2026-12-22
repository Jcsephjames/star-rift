#include "orbitHud.hpp"
#include "bridge.hpp"
#include "campaignStyle.hpp"
#include "flightHud.hpp"
#include "playfield.hpp"
#include "globals.hpp"
#include "textures.hpp"
#include <raymath.h>
#include <rlgl.h>

namespace campaign::orbit {
namespace {
using flightHud::navy, flightHud::frost, flightHud::soft;
using flightHud::hull, flightHud::boost, flightHud::gold;
constexpr Color route{117,249,178,255}, hostile{255,148,92,255}, grid{117,231,212,255};
constexpr Color shard{98,186,255,255}, aether{207,143,255,255};
constexpr Color riftLight{222,162,255,255};

// Screen angles run clockwise from the right, as in raylib's DrawRing.
Vector2 polar(Vector2 p, float angle, float r) {
    return {p.x+std::cos(angle*DEG2RAD)*r,p.y+std::sin(angle*DEG2RAD)*r};
}
float bearing(Vector2 v) { return std::atan2(v.y,v.x)*RAD2DEG; }
void tick(float angle, float from, float to, float width, Color c) {
    DrawLineEx(polar(hub,angle,from),polar(hub,angle,to),width,c);
}
void arc(float r, float width, float start, float end, Color c) {
    if (end>start) DrawRing(hub,r-width/2,r+width/2,start,end,1+int((end-start)*.4f),c);
}
void chevron(Vector2 p, float angle, float r, float width, Color c) {
    for (int side : {-1,1})
        DrawLineEx(polar(p,angle,.55f*r),polar(p,angle+side*132,r),width,c);
}
void pointer(float heading, float r, Color c) {
    const float angle=heading-90;
    const Vector2 tip=polar(hub,angle,r), tail=polar(hub,angle+180,r*.23f);
    DrawTriangle(tip,polar(hub,angle-140,r*.83f),tail,c);
    DrawTriangle(tip,tail,polar(hub,angle+140,r*.83f),c);
}
void tearIcon(Vector2 p, float r) {
    for (int a=-100;a<260;a+=120) {
        Vector2 elbow=polar(p,a+62,r*.55f);
        DrawLineEx(polar(p,a,r),elbow,r*.29f,aether);
        DrawLineEx(elbow,polar(p,a+104,r*.83f),r*.29f,aether);
    }
    DrawCircleV(p,r*.2f,aether);
}
void riftIcon(Vector2 p, bool primary) {
    const float size=primary ? 1.f : .82f;
    const Vector2 path[]={{3,-7},{-2,0},{2,0},{-3,7}};
    DrawCircleV(p,8*size,navy);
    for (int i=1;i<4;++i) {
        const Vector2 a=Vector2Add(p,Vector2Scale(path[i-1],size));
        const Vector2 b=Vector2Add(p,Vector2Scale(path[i],size));
        DrawLineEx(a,b,4*size,{137,52,230,255});
        DrawLineEx(a,b,1.9f*size,primary ? frost : riftLight);
    }
}

void dial(float sweep) {
    DrawCircleV(hub,radius+15,Fade(navy,.96f));
    DrawCircleV(hub,radius,{8,29,42,255});
    DrawCircleGradient(int(hub.x),int(hub.y),radius,{12,65,68,145},{12,48,54,20});
    for (int a=0;a<360;a+=90) tick(a,11,radius-1,1,Fade(grid,.23f));
    for (float r : {radius/3,2*radius/3}) {
        arc(r,1,0,360,Fade(grid,.3f));
        for (int a=0;a<360;a+=30) tick(a,r-1.7f,r+1.7f,1,Fade(grid,.38f));
    }
    for (int i=0;i<27;++i)
        DrawCircleSector(hub,radius-2,sweep-54+2*i,sweep-52+2*i,2,Fade(route,.0056f*i));
    tick(sweep,9,radius-2,1.1f,Fade(route,.64f));
    arc(radius,1.3f,0,360,{64,146,146,255});
    for (int a=0;a<360;a+=6) {
        const bool major=a%30==0;
        tick(a,radius-(major?6:3),radius-1,major?1.5f:1.f,Fade(grid,major?.86f:.46f));
    }
    for (int i=-2;i<=2;++i) tick(-90+5*i,83,i?88:91,i?1.6f:2.6f,i?grid:frost);
}

void patrolBoundary(Vector2 delta) {
    const float distance=Vector2Length(delta);
    if (distance>=range+patrolRadius) return;
    // Clip the patrol circle to the scope, even when its centre is off the dial.
    float half=180;
    if (distance+patrolRadius>range) {
        float cosine=(distance*distance+patrolRadius*patrolRadius-range*range)/(2*distance*patrolRadius);
        half=std::acos(std::clamp(cosine,-1.f,1.f))*RAD2DEG;
    }
    const float angle=bearing(delta)+180, scale=plotRadius/range;
    const Vector2 centre=Vector2Add(hub,Vector2Scale(delta,scale));
    DrawRing(centre,patrolRadius*scale-1,patrolRadius*scale+.5f,angle-half,angle+half,60,Fade(route,.65f));
}

Color siteColour(const Flight& f, int i) {
    const Control owner=f.mine.owner[i];
    if (owner==Control::Neutral) return ice;
    return styleFor(owner==Control::Friendly ? f.factionId() : f.opponent()).accent;
}

int guidedSite(const Flight& f, Vector2 toGoal) {
    if (!f.mineMission() || f.riftTarget()) return -1;
    for (int i=0;i<3;++i)
        if (Vector2Equals(Vector2Subtract(mine::sites[i],f.player.pos),toGoal)) return i;
    return -1;
}

void extractorContacts(const Flight& f, Vector2 toGoal, Vector2 exit) {
    const int goal=guidedSite(f,toGoal);
    Vector2 marks[4]{exit};
    for (int i=0;i<3;++i) {
        const Vector2 delta=Vector2Subtract(mine::sites[i],f.player.pos);
        // Keep co-linear sites on their bearing, staggering the labels inwards.
        const float angle=bearing(delta);
        float r=std::max(22.f,Vector2Distance(project(delta).point,hub));
        auto overlaps=[&](float distance) {
            const Vector2 point=polar(hub,angle,distance);
            for (int j=0;j<=i;++j)
                if (Vector2Distance(point,marks[j])<18) return true;
            // Offset the label rather than hiding a raider inside its objective.
            for (const auto& e : f.enemies)
                if (e.fighter && Vector2Distance(point,fighterContact(f.player.pos,e.pos).point)<16) return true;
            return false;
        };
        for (float d=plotRadius;overlaps(r) && d>=22;d-=20)
            if (!overlaps(d)) r=d;
        const Vector2 p=marks[i+1]=polar(hub,angle,r);
        DrawCircleV(p,9,navy);
        if (i==goal) DrawRing(p,8,10,0,360,24,frost);
        centre(TextFormat("%c",'A'+i),int(p.x),int(p.y)-7,14,siteColour(f,i));
    }
}

void fighterContacts(const Flight& f) {
    const bool outcasts=f.opponent()==Faction::Outcasts;
    const Color threat=outcasts ? styleFor(f.opponent()).accent : Color{255,94,73,255};
    for (const auto& e : f.enemies) {
        if (!e.fighter) continue;
        const auto contact=fighterContact(f.player.pos,e.pos);
        const Vector2 p=contact.point;
        if (!contact.inRange) {
            const float angle=bearing(Vector2Subtract(p,hub));
            chevron(p,angle,6,5,navy);
            chevron(p,angle,6,2.5f,threat);
        } else if (Vector2Equals(p,hub)) {
            DrawRing(hub,12,15,0,360,24,threat);
        } else {
            // The dark outline keeps the live heading distinct from bright
            // objective rings, the sweep beam and friendly chevrons.
            const float heading=e.pilot.direction-90.f;
            DrawPoly(p,3,8,heading,navy);
            DrawPoly(p,3,6.2f,heading,threat);
            DrawCircleV(p,1.6f,frost);
            if (outcasts && e.magpieHull()) DrawRing(p,7,8.5f,0,360,20,threat);
        }
    }
}

void contacts(const Flight& f, Vector2 toGoal) {
    auto relative=[&](Vector2 pos) { return Vector2Subtract(pos,f.player.pos); };
    const Vector2 target=project(toGoal).point;
    const float distance=Vector2Distance(target,hub), angle=bearing(toGoal);
    const bool riftTarget=f.riftTarget();
    for (float r=15;r<distance-10;r+=7) tick(angle,r,r+3,1.2f,Fade(riftTarget?riftLight:route,.64f));
    if (!riftTarget && f.mission==2 && !f.operation.finale) patrolBoundary(toGoal);
    if (!riftTarget && f.operation.finale) {
        for (const auto& node : f.mothership.nodes) {
            if (!node.hp) continue;
            const auto n=project(relative(node.pos));
            if (!n.inRange) continue;
            const bool core=&node==&f.mothership.core();
            DrawPoly(n.point,6,core ? 8 : 6,0,navy);
            DrawPoly(n.point,6,core ? 6 : 4,0,core && f.progress<Mothership::pylons ? ice : gold);
        }
    }
    for (const auto& pod : f.cargo) {
        const auto p=project(relative(pod));
        if (p.inRange) DrawPoly(p.point,4,4,45,route);
    }
    for (Vector2 stone : f.stones) {
        const auto s=project(relative(stone));
        if (s.inRange) DrawPoly(s.point,4,3.2f,0,shard);
    }
    for (const auto& drop : f.scrapDrops) {
        const auto s=project(relative(drop.pos));
        if (s.inRange) DrawPoly(s.point,6,3.5f,30,Fade(amber,std::min(1.f,drop.remaining/2)));
    }
    for (const Current& tear : f.currents) {
        if (!tear.left) continue;
        const auto t=project(relative(tear.pos));
        if (!t.inRange) continue;
        DrawCircleV(t.point,6,navy);
        tearIcon(t.point,5.3f);
    }
    for (const Enemy& enemy : f.enemies) {
        if (enemy.fighter) continue;
        const float strength=f.radar.strength(enemy.echo,f.elapsed);
        if (strength<=0) continue;
        const auto e=project(relative(enemy.echo.position),12);
        if (!e.inRange) continue;
        DrawCircleV(e.point,7.6f,Fade(hostile,.16f*strength));
        DrawPoly(e.point,3,5.8f,-90,Fade(navy,strength));
        DrawPoly(e.point,3,4.7f,-90,Fade(hostile,strength));
    }
    // Keep the exit visible even when both bearings coincide on the rim.
    const Vector2 exitDelta=relative(f.rift);
    Vector2 riftMarker=project(exitDelta,19).point;
    if (Vector2Equals(riftMarker,hub)) riftMarker=polar(hub,f.heading+90,19);
    if (!riftTarget && Vector2Distance(riftMarker,target)<15)
        riftMarker=polar(hub,bearing(Vector2Subtract(riftMarker,hub)),distance>38 ? distance-16 : distance+16);
    riftIcon(riftMarker,riftTarget);
    if (!riftTarget && f.mineMission()) extractorContacts(f,toGoal,riftMarker);
    else if (!riftTarget && distance<14) arc(11,1.6f,0,360,route);
    else if (!riftTarget) {
        DrawCircleV(target,7,navy);
        for (int a=0;a<360;a+=90) DrawLineEx(polar(target,a,6),polar(target,a+90,6),1.9f,route);
        DrawPoly(target,4,2.5f,0,route);
    }
    for (const auto& wing : f.wings) {
        if (wing.ship.hp>0) {
            const Vector2 mark=project(relative(wing.ship.pos),14).point;
            chevron(mark,bearing(wing.ship.dir),4.2f,2,f.effectiveOrder(wing)==Order::Mine ? aether : route);
        }
    }
    for (const auto& wing : f.wings) {
        if (!wing.pod) continue;
        const Vector2 delta=relative(wing.ship.pos);
        Vector2 mark=project(delta,17).point;
        // Separate a pod and a goal on the same bearing without changing direction.
        if (distance>=14 && Vector2Distance(mark,target)<14)
            mark=polar(hub,bearing(delta),distance+(distance>40?-15:15));
        DrawCircleV(mark,6,navy);
        cross(int(mark.x),int(mark.y),5,amber);
    }
    fighterContacts(f);
    pointer(f.heading,13,navy);
    pointer(f.heading,10,frost);
}

void gauge(float start, float fill, bool rightSide, Color track, Color colour) {
    constexpr float span=142, r=radius+10;
    arc(r,8,start,start+span,track);
    const float begin=start+(rightSide?span*(1-fill):0);
    arc(r,8,begin,begin+span*fill,colour);
    for (int i=1;i<10;++i) tick(start+i*span/10,r-5,r+5,1.6f,navy);
}
void gauges(const Flight& f) {
    const float health=float(f.player.hp)/f.player.maxHp;
    const float reserve=f.stalled?0.f:f.boost;
    const Color energy=f.stalled?amber:boost;
    gauge(109,health,false,{72,39,61,255},hull);
    gauge(-71,reserve,true,{31,61,83,255},energy);
    const auto& systems=f.player.systems;
    if (systems.maxShield) {
        const float fill=float(systems.shield)/systems.maxShield;
        arc(radius+20,5,109,251,navy);
        arc(radius+20,5,109,109+142*fill,ice);
        const bool waiting=systems.rechargeDelay>0;
        const float width=waiting ? 166.f : 126.f;
        DrawRectangleRounded({hub.x-width*.5f,hub.y-117,width,23},.8f,8,{6,13,27,222});
        const char* readout=waiting ? TextFormat("SHIELD %d/%d   %ds",systems.shield,systems.maxShield,
                                                 int(std::ceil(systems.rechargeDelay))) :
                                      TextFormat("SHIELD %d/%d",systems.shield,systems.maxShield);
        centre(readout,int(hub.x),int(hub.y)-113,15,systems.shield ? ice : amber);
    }
    const float rollCost=flight::Roll::cost/f.boostCapacity();
    tick(71-142*rollCost,82,92,2,gold);

    const int x=int(hub.x), y=int(hub.y)+100;
    DrawRectangleRounded({hub.x-readoutWidth/2,hub.y+86,readoutWidth,29},.94f,14,{6,13,27,222});
    for (int side : {-1,1}) DrawRectangle(x+side*34-1,y-7,2,15,{43,65,83,255});
    flightHud::hullIcon({hub.x-98,float(y)});
    flightHud::boostIcon({hub.x+49,float(y)},energy);
    centre(TextFormat("%d%%",int(std::round(health*100))),x-63,y-9,18,hull);
    centre(TextFormat("%d%%",int(std::round(reserve*100))),x+83,y-9,18,energy);

    const Texture2D bomb=StyledBombTexture(ShipStyle::Modern);
    const Color ammo=f.rack.ammo ? gold : soft;
    if (bomb.id) DrawCenteredSprite(bomb,{hub.x-17,float(y)},21,0,f.rack.ammo ? WHITE : Fade(WHITE,.5f));
    else centre("B",x-17,y-9,18,ammo);
    centre(TextFormat("%d/%d",f.rack.ammo,f.rack.capacity),x+13,y-9,18,ammo);

    if (f.stalled) {
        DrawRectangleRounded({hub.x-81,hub.y+115,162,23},.78f,10,{6,13,27,222});
        centre("BOOST STALLED",x,y+19,15,amber);
    } else if (f.roll.cooldown>0) {
        const float ready=1-f.roll.cooldown/(flight::Roll::duration+flight::Roll::recovery);
        bar(x-56,y+20,112,3,ready,gold);
    }
}

void mineHeader(const Flight& f) {
    // The player's score stays on the left for both campaigns.
    DrawRectangleRounded({474,12,540,78},.28f,6,{6,13,27,226});
    auto score=[&](Faction team,int count,int x) {
        const auto& style=styleFor(team);
        const Color c=style.accent;
        const bool friendly=team==f.factionId();
        const bool scored=f.mine.untilShipment>mine::shipmentSeconds-1.8f &&
            f.mine.lastShipment==(friendly?Control::Friendly:Control::Rival);
        centre(TextFormat("%s %d/%d",style.shortName,count,mine::shipments),x,23,20,c);
        for (int j=0;j<mine::shipments;++j)
            DrawRectangle(x-74+30*j,49,27,5,j<count?c:Color{47,65,82,255});
        centre(scored?"+1 SHIPMENT":friendly?"YOU":"RIVAL",x,61,16,scored?frost:soft);
    };
    score(f.factionId(),f.progress,564);
    score(f.opponent(),f.mine.rivalScore,924);
    const int seconds=int(std::ceil(std::min(f.mine.untilShipment,mine::shipmentSeconds)));
    centre(TextFormat("Shipment %ds",seconds),744,23,20,seconds<=3?gold:frost);
    centre(TextFormat("Wave %d",f.mine.wave),685,56,17,soft);
    for (int i=0;i<3;++i) {
        const int x=742+32*i;
        const Color c=siteColour(f,i);
        const bool held=f.mine.owner[i]==Control::Friendly;
        DrawRectangle(x-13,52,26,25,held?c:Fade(c,.18f));
        centre(TextFormat("%c",'A'+i),x,55,18,held?navy:c);
        if (f.mine.takeover[i]>0)
            bar(x-13,77,26,4,f.mine.takeover[i]/mine::takeoverSeconds,hull);
    }
}

void missionHeader(const Flight& f, float distance) {
    if (f.mineMission() && !f.riftTarget()) {
        mineHeader(f);
        return;
    }
    const char* instruction;
    if (f.approaching()) instruction="Fly through the Star Rift";
    else if (f.complete()) instruction=distance<500 ? "Fly through the rift to extract" : "Return to the Star Rift";
    else if (f.operation.finale) instruction=f.progress<Mothership::pylons ?
        TextFormat("Destroy shield pylons   %d / %d",f.progress,Mothership::pylons) :
        "Destroy the exposed core";
    else if (f.operation.retrieval) instruction=TextFormat("Fly through cargo pods   %d / %d",f.progress,f.goal);
    else if (f.mission==0) instruction=distance<500 ? "Circle the distress beacon" : "Reach the distress beacon";
    else if (f.mission==1) instruction=TextFormat("Harvest Aether   %d / %d",f.progress,f.goal);
    else instruction=TextFormat("%s   %d / %d",distance>patrolRadius?"Reach patrol zone":"Destroy hostiles",f.progress,f.goal);

    // A soft backing keeps the two lines readable over stars and effects.
    DrawRectangleGradientV(515,0,410,115,{15,15,20,224},{15,15,20,0});
    const char* name=TextToUpper(TextFormat("%s   /   %s %d",contractFor(f.operation).name,
                                f.operation.finale ? "THREAT" : "LV",f.operation.difficulty));
    flightHud::heading(name,720,25,13,2.25f);
    centre(instruction,719,45,21,navy);
    centre(instruction,721,48,21,navy);
    centre(instruction,720,46,21,frost);
    if (f.operation.finale && !f.complete()) {
        const auto& rival=styleFor(f.opponent());
        if (f.approaching())
            centre(TextFormat("ASSAULT    /    %s MOTHERSHIP",rival.shortName),720,76,16,rival.accent);
        else if (f.inPulseZone())
            centre("LEAVE THE PULSE ZONE",720,76,16,hull);
        else if (f.progress==Mothership::pylons) {
            const auto& core=f.mothership.core();
            bar(591,79,258,6,float(core.hp)/core.maxHp,gold);
        } else centre(TextFormat("%s MOTHERSHIP",rival.shortName),720,76,16,rival.accent);
    } else if (f.wave && !f.complete()) {
        const float age=f.elapsed-(f.wave-1)*rift::openingWaveSeconds;
        const auto& rival=styleFor(f.opponent());
        centre(TextFormat("%s    /    WAVE %d    /    %d %s",rival.shortName,f.wave,f.kills,f.kills==1 ? "KILL" : "KILLS"),
               720,76,15,age<2 ? rival.accent : soft);
    } else if (f.approaching() && (f.operation.defence || f.operation.contested)) {
        const auto& rival=styleFor(f.opponent());
        centre(TextFormat("%s    /    %s    /    %d CR",f.operation.defence ? "DEFEND" : "CONTESTED",
                          rival.shortName,f.operation.credits),720,76,16,rival.accent);
    } else if (f.approaching() && f.opponent()==Faction::Outcasts) {
        const char* hint="Outcast Magpies turn wrecks into Shrike raiders";
        const float offset=ArcadeWidth(hint,16)*.5f+29;
        DrawCenteredSprite(outcastMagpie,{720-offset,84},42,0,WHITE);
        centre(hint,720,76,16,styleFor(f.opponent()).accent);
        DrawCenteredSprite(outcastShrike,{720+offset,84},34,0,WHITE);
    } else if (f.approaching())
        centre(TextFormat("%s    /    %d CR",regionNames[f.operation.region],f.operation.credits),720,76,16,soft);
}

void direction(Vector2 point, Vector2 delta, Color colour, const char* prefix) {
    const float angle=bearing(delta);
    chevron(point,angle,11,3.4f,colour);
    chevron(polar(point,angle,8),angle,11,2.6f,Fade(colour,.65f));
    const char* text=TextFormat("%s%d m",prefix,int(Vector2Length(delta)));
    const float width=ArcadeWidth(text,16)+10;
    DrawRectangleRounded({point.x-width/2,point.y+14,width,21},.4f,6,{15,15,20,175});
    centre(text,int(point.x)+1,int(point.y)+18,16,navy);
    centre(text,int(point.x),int(point.y)+16,16,colour);
}

void navigation(const Flight& f, Vector2 ship, Vector2 toGoal,float ordersTop) {
    const float squadronBottom=squadronTop+rowPitch*int(f.wings.size());
    // Only marker positions are in HUD units. Bearings, distances and radar
    // contacts continue to use the actual sector coordinates.
    auto marker=[&](Vector2 delta) {
        return edgeMarker(Vector2Add(ship,flightView::hudPoint(delta)),ordersTop,squadronBottom);
    };
    const Indicator goal=marker(toGoal);
    if (goal.visible) {
        const int site=guidedSite(f,toGoal);
        const char* prefix=site>=0 ? TextFormat("%c  ",'A'+site) : "";
        if (!f.riftTarget()) {
            if (f.operation.retrieval) prefix="CARGO  ";
            if (f.operation.finale) prefix=f.progress<Mothership::pylons ? "PYLON  " : "CORE  ";
        }
        direction(goal.point,toGoal,f.riftTarget()?riftLight:route,prefix);
    }
    // Keep off-screen rescue labels apart even when several pilots ejected together.
    Vector2 markers[berthCount]{goal.point};
    int count=goal.visible ? 1 : 0;
    for (const auto& wing : f.wings) {
        if (!wing.pod) continue;
        const Vector2 toPod=Vector2Subtract(wing.ship.pos,f.player.pos);
        Indicator pod=marker(toPod);
        if (!pod.visible) continue;
        const Vector2 inset=Vector2Scale(Vector2Subtract({720,405},pod.point),.28f);
        for (int i=0;i<count;++i)
            if (std::abs(pod.point.x-markers[i].x)<135 && std::abs(pod.point.y-markers[i].y)<56)
                pod.point=Vector2Add(pod.point,inset);
        if (count<berthCount) markers[count++]=pod.point;
        direction(pod.point,toPod,amber,TextFormat("%s  ",pilotFor(f.factionId(),wing.pilotId).callsign));
    }
}

void squadronStatus(const Flight& f,const Bridge& bridge) {
    const Faction faction=f.factionId();
    const int scrapX=f.wings.empty() ? 18 : squadronRight+8;
    DrawRectangleRounded({float(scrapX),squadronTop,156,35},.35f,6,{6,13,27,216});
    DrawPoly({float(scrapX+17),squadronTop+17.f},6,6,30,amber);
    label(TextFormat("SCRAP   %d",f.scrap),scrapX+31,squadronTop+9,17,amber);
    int y=squadronTop+22;
    for (const auto& wing : f.wings) {
        DrawRectangleRounded({18,float(y-22),squadronRight-18,44},.29f,6,{6,13,27,216});
        const Texture2D face=bridge.pilotPortrait(faction,wing.pilotId);
        if (face.id) {
            DrawTexturePro(face,{0,0,float(face.width),-float(face.height)},
                           {21,float(y-19),38,38},{},0,WHITE);
        } else {
            centre(pilotFor(faction,wing.pilotId).callsign,40,y-6,11,paper);
        }

        constexpr int x=95;
        if (wing.ship.hp>0) {
            const auto& ship=shipFor(craftFor(faction,wing.craft));
            const Texture2D sprite=StyledShipTexture(ship.texture,ShipStyle::Modern);
            const auto& systems=wing.ship.systems;
            if (sprite.id) {
                // With the nose facing right, the source width is the wingspan.
                const float span=systems.maxShield ? 26.f : 32.f;
                const float scale=std::min(44.f/sprite.height,span/sprite.width);
                DrawFlightShip(sprite,{flight::hull::layout(ship.type),scale,{x,y-19+span/2},{1,0}},90);
            }
            if (systems.maxShield) bar(x-22,y+9,44,3,float(systems.shield)/systems.maxShield,ice);
            const float hp=float(wing.ship.hp)/wing.ship.maxHp;
            bar(x-22,y+15,44,3,hp,hp<.3f ? amber : mint);
        } else if (wing.pod || wing.rescued) {
            centre(pilotFor(faction,wing.pilotId).callsign,x,y-16,13,paper);
            centre(wing.pod ? "RECOVER" : "ABOARD",x,y+1,12,wing.pod ? amber : mint);
        } else {
            centre("LOST",x,y-7,14,soft);
        }
        y+=rowPitch;
    }
}
} // namespace

void draw(const Flight& f,const Bridge& bridge,Vector2 playerOnScreen,float ordersTop) {
    const Vector2 toGoal=Vector2Subtract(f.waypoint(),f.player.pos);
    missionHeader(f,Vector2Length(toGoal));
    navigation(f,playerOnScreen,toGoal,ordersTop);
    squadronStatus(f,bridge);

    const float scale=scaleAt(playerOnScreen);
    rlPushMatrix();
    rlTranslatef(1440*(1-scale),0,0);
    rlScalef(scale,scale,1);
    dial(f.radar.angle(f.elapsed));
    contacts(f,toGoal);
    gauges(f);
    rlPopMatrix();
}
} // namespace campaign::orbit
