#include "fleetMove.hpp"
#include "campaignStyle.hpp"
#include "territoryChart.hpp"
#include "textures.hpp"
#include "globals.hpp"
#include "gameCanvas.hpp"
#include <raymath.h>
#include <cmath>

namespace campaign {
namespace {
float unit(float value) { return std::clamp(value,0.f,1.f); }
float smooth(float t) { t=unit(t); return t*t*(3-2*t); }
Vector2 sideOf(Vector2 v) { return {-v.y,v.x}; }
Vector2 add(Vector2 p, Vector2 dir, float amount) {
    return Vector2Add(p,Vector2Scale(dir,amount));
}

Vector2 position(const FleetMove& m, float t) {
    return Vector2Lerp(Vector2Lerp(m.from,m.bend,t),Vector2Lerp(m.bend,m.to,t),t);
}
Vector2 direction(const FleetMove& m, float t) {
    return Vector2Normalize(Vector2Lerp(Vector2Subtract(m.bend,m.from),Vector2Subtract(m.to,m.bend),t));
}

// Commanders launch from their home port while they still have a base there.
// Otherwise favour the local garrison, then a strong nearby foothold.
Target stagingArea(const Profile& profile, Side side, Target dest) {
    const auto goal=chartPoint(dest);
    Target best;
    int bestPriority=-1;
    float high=-1e6f;
    for (int r=0;r<regionCount;++r) {
        const auto& region=profile.map.regions[r];
        const int strength=region.count(side);
        if (!strength) continue;
        const int priority=side==Side::Friendly && r==profile.home ? 2 : r==dest.region ? 1 : 0;
        if (priority<bestPriority) continue;
        for (int a=0;a<areasPerRegion;++a) {
            if (region.areas[a]!=side || dest.matches(r,a)) continue;
            const float distance=Vector2Distance(chartPoint({r,a}),goal);
            const float score=13*strength - std::abs(distance-165);
            if (priority>bestPriority || score>high) {
                bestPriority=priority;
                high=score;
                best={r,a};
            }
        }
    }
    return best;
}

void ship(Faction faction, int model, Vector2 pos, Vector2 dir, float width, float alpha, float thrust) {
    if (alpha<=0) return;
    const auto texture=StyledShipTexture(shipFor(craftFor(faction,model)).texture,ShipStyle::Modern);
    const Color accent=styleFor(faction).accent;
    const float angle=std::atan2(dir.y,dir.x)*RAD2DEG+90;
    const auto nozzle=add(pos,dir,-width*.34f);
    const auto tail=add(nozzle,dir,-width*thrust);
    DrawCircleGradient(int(pos.x),int(pos.y),width*.95f,Fade(accent,.69f*alpha),BLANK);
    DrawLineEx(nozzle,tail,4,Fade(accent,.63f*alpha));
    DrawLineEx(nozzle,Vector2Lerp(nozzle,tail,.62f),1.8f,Fade(paper,alpha));
    // Edge lighting keeps dark hulls readable against any region colour.
    DrawCenteredSprite(texture,{pos.x+1,pos.y+2},width+5,angle,Fade(BLACK,.9f*alpha));
    DrawCenteredSprite(texture,pos,width+3,angle,Fade(accent,.85f*alpha));
    DrawCenteredSprite(texture,pos,width,angle,Fade(WHITE,alpha));
    // A little extra light picks out the Foundry's dark metal hulls.
    if (faction==Faction::Foundry) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCenteredSprite(texture,pos,width,angle,Fade(WHITE,.73f*alpha));
        EndBlendMode();
    }
    DrawCircleV(nozzle,1.7f,Fade(paper,alpha));
}

void course(const FleetMove& m, float t, Color c, float opacity) {
    const float length=Vector2Distance(m.from,m.bend)+Vector2Distance(m.bend,m.to);
    const int steps=std::max(16,int(length/4));
    Vector2 prev=m.from;
    for (int i=1;i<=steps;++i) {
        const float u=float(i)/steps;
        const auto p=position(m,u);
        if (u<t || i%3) {
            const float fade=opacity*(u<t ? .6f : .8f);
            DrawLineEx(prev,p,5,Fade(ink,fade));
            DrawLineEx(prev,p,u<t ? 2.6f : 1.8f,Fade(c,fade));
        }
        prev=p;
    }
    DrawRing(m.from,9,11,0,360,28,Fade(c,opacity));
    DrawCircleV(m.from,4,Fade(c,opacity));
}

void volley(Vector2 from, Vector2 to, Color c, float phase) {
    if (phase<0 || phase>=1) return;
    const auto tip=Vector2Lerp(from,to,phase);
    DrawLineEx(Vector2Lerp(from,to,std::max(0.f,phase-.25f)),tip,3,c);
    DrawCircleV(tip,2,paper);
}

void pulse(Vector2 at, Color c, float t, float radius) {
    if (t<0 || t>=1) return;
    const float r=9.f+radius*(1-(1-t)*(1-t));
    DrawCircleGradient(int(at.x),int(at.y),r,Fade(c,.65f*(1-t)),BLANK);
    DrawRing(at,r,r+3.f*(1-t),0,360,60,Fade(c,1-t));
}
}

void FleetMove::start(const Profile& p, const TurnResult& preview) {
    *this={};
    if (!preview.target.valid()) return;
    if (preview.actor==Side::Friendly) {
        leaderCraft=p.berths[p.leadBerth()].craft;
        for (const auto& wing : p.escorts()) wingCraft[wingCount++]=wing.craft;
    } else {
        wingCount=2;
        wingCraft={1,1};
        if (preview.previousSite!=Side::Neutral && preview.previousSite!=Side::Friendly)
            clashTime=.74f;
    }
    origin=stagingArea(p,preview.actor,preview.target);
    to=chartPoint(preview.target);
    // A fleet can launch straight from its mothership before capturing a site.
    from=origin.valid() ? chartPoint(origin) : mothershipPoint(p,preview.actor);
    const auto mid=Vector2Lerp(from,to,.5f);
    auto normal=sideOf(Vector2Normalize(Vector2Subtract(to,from)));
    if (Vector2DotProduct(normal,Vector2Subtract({428,306},mid))<0) normal=Vector2Negate(normal);
    const float distance=Vector2Distance(from,to);
    bend=add(mid,normal,std::clamp(distance*.29f,64.f,122.f));
    bend.x=std::clamp(bend.x,34.f,822.f);
    bend.y=std::clamp(bend.y,111.f,502.f);
    flightTime=1.25f+std::min(1.1f,distance/545.f);
}

float FleetMove::progress() const {
    return flightTime>0 ? unit(elapsed/flightTime) : 1;
}
float FleetMove::reveal() const {
    if (elapsed>=flightTime+clashTime+revealTime) return 1;
    return unit((elapsed-flightTime-clashTime)/revealTime);
}

bool FleetMove::update(float dt, bool skip) {
    const bool moving=travelling();
    const float arrival=flightTime+clashTime;
    elapsed=skip && moving ? arrival : std::min(elapsed+dt,arrival+revealTime);
    return moving && !travelling();
}

void drawFleetMove(const Profile& p, const TurnResult& turn, const FleetMove& m) {
    if (!turn.target.valid() || m.reveal()>=1) return;
    const auto actor=p.factionFor(turn.actor);
    const auto colour=styleFor(actor).accent;
    const float reveal=m.reveal();
    const auto site=chartPoint(turn.target);
    const auto holder=p.map.regions[turn.target.region].areas[turn.target.area];
    const bool captured=holder==turn.actor;
    constexpr float pixels=uiScale/gameCanvas::divisor;
    BeginScissorMode(0,int(75*pixels),int(856*pixels),int(463*pixels));
    if (m.flightTime>0) {
        const float time=m.elapsed;
        const float flight=m.progress();
        const float opacity=1-smooth(reveal*1.3f);
        const bool battle=m.clashTime>0;
        // Stop on the actual curve just short of the defenders. Subtracting
        // a fixed screen offset would pull the squadron off tight local arcs.
        const float approach=Vector2Distance(m.bend,m.to);
        const float stop=battle ? 1-std::min(.36f,24.f/std::max(1.f,approach)) : 1;
        const float travel=(.3f*flight+.7f*smooth(flight))*stop;
        const auto dir=direction(m,travel);
        const auto normal=sideOf(dir);
        const auto nose=position(m,travel);
        course(m,travel,colour,opacity);
        const float bracket=22+3*std::cos(time*6);
        for (int i=0;i<4;++i) {
            const float angle=90*i+time*36;
            DrawRing(site,bracket,bracket+2.5f,angle,angle+54,12,Fade(colour,opacity));
        }
        auto leader=nose;
        if (battle) {
            const auto defender=p.factionFor(turn.previousSite);
            const auto dc=styleFor(defender).accent;
            const auto approach=direction(m,1);
            const float clash=(time-m.flightTime)/m.clashTime;
            const float guardAlpha=smooth((flight-.45f)*3)*(1-smooth(reveal*(captured ? 4.f : 1.5f)));
            const auto guard=add(site,approach,17-12*smooth(clash));
            ship(defender,0,guard,Vector2Negate(approach),32,guardAlpha,.24f);
            for (int i=0;i<3;++i) {
                volley(add(leader,normal,i%2 ? 7 : -7),guard,colour,(clash-.29f*i)*4.5f);
                volley(guard,add(leader,normal,4),dc,(clash-.29f*i-.13f)*4.5f);
            }
            if (m.fighting()) pulse(Vector2Lerp(leader,guard,.52f),paper,std::fmod(clash*3,1.f),12);
            if (!m.travelling()) {
                pulse(captured ? guard : leader,amber,reveal*2.3f,24);
                const float departure=smooth(reveal*1.9f);
                leader=captured ? Vector2Lerp(leader,site,departure) : add(leader,dir,-55*departure);
            }
        }
        const float spread=smooth(flight*4);
        for (int i=0;i<m.wingCount;++i) {
            // The third escort closes the diamond behind the two flanks.
            const int flank=i==2 ? 0 : i ? 1 : -1;
            const float swing=std::sin(time*4+flank)*2;
            const auto wing=add(add(leader,dir,(flank ? -29 : -58)*spread),normal,flank*(18+swing)*spread);
            ship(actor,m.wingCraft[i],wing,dir,23,opacity*spread,.57f+swing*.08f);
        }
        ship(actor,m.leaderCraft,leader,dir,36,opacity,.58f+.12f*std::sin(time*31));
    }
    const bool incoming=p.map.defending() && turn.actor!=Side::Friendly;
    if (!m.travelling() && holder!=Side::Neutral &&
        (holder!=turn.previousSite || incoming || m.clashTime>0)) {
        const auto tint=incoming ? colour : styleFor(p.factionFor(holder)).accent;
        pulse(site,tint,reveal,42);
        pulse(site,paper,reveal*1.7f,22);
    }
    EndScissorMode();
}
}
