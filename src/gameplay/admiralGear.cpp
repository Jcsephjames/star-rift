#include "admiralGear.hpp"
#include "arenaHull.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "playtestLog.hpp"
#include "riftEquipment.hpp"

namespace riftGear {
namespace {
constexpr float relayPeriod=.6f, siphonPeriod=.5f, siphonRange=380.f;
struct Link { Vector2 origin, offset; };
std::array<Link,3> arcs{};
int arcCount=0;

// The rack owns the clock. Pausing a draft freezes both pulses and their art.
// Pulse immediately, then at each interval strictly inside the active span.
struct Pulses {
    int count=0;
    void update(Kind kind,float period,void (*pulse)()) {
        if (!active(kind)) { count=0; return; }
        const float t=elapsed(kind), span=t+remaining(kind);
        // Overclock can clear the cooldown before the previous burst ends.
        if (t+.0001f<(count-1)*period) count=0;
        while (count*period<=t+.0001f && count*period<span-.0001f) {
            pulse();
            ++count;
        }
    }
} relay, siphon;

Enemy* closest(Vector2 origin,float range,bool wrap=true,unsigned excluded=0) {
    Enemy* target=nullptr;
    float best=range*range;
    for (int i=0;i<MAX_ENEMIES;++i) {
        auto& enemy=enemies[i];
        if (!enemy.active || enemy.enteringScreen || (excluded & FleetContacts::bit(i))) continue;
        const auto gap=ContactOffset(origin,enemy.position,wrap && enemy.wraps());
        const float distance=Vector2LengthSqr(gap);
        if (distance<best) { target=&enemy; best=distance; }
    }
    return target;
}

void discharge() {
    arcCount=0;
    unsigned visited=0;
    Vector2 from=player.position;
    bool wrap=true;
    const float damage=10.f+10.f*growth(level(Kind::Relay));
    for (auto& arc : arcs) {
        auto* target=closest(from,arcCount ? 260.f : 420.f,wrap,visited);
        if (!target) break;
        visited|=FleetContacts::bit(target-enemies);
        arc={from,ContactOffset(from,target->position,wrap && target->wraps())};
        ++arcCount;
        from=target->position;
        wrap=target->wraps();
        DamageEnemyWithEquipment(*target,damage,name(Kind::Relay));
    }
}

void drain() {
    auto* target=closest(player.position,siphonRange);
    if (!target) return;
    const float before=target->health;
    DamageEnemyWithEquipment(*target,6.f+6.f*growth(level(Kind::Siphon)),name(Kind::Siphon));
    const float drained=before-std::max(0.f,target->health);
    const float healed=std::min({2.f,drained,player.maxHealth-player.life});
    if (healed<=0) return;
    player.life+=healed;
    rack.stats[int(Kind::Siphon)].restored+=healed;
    SpawnHealingText(player.position,healed);
    LogPlaytestEvent("healing","equipment",name(Kind::Siphon),healed,drained);
}

// Draw the short segment on both sides of an arena seam, including corners.
template<class Draw>
void drawLink(Link link,Draw draw) {
    const auto d=link.offset;
    const float length=Vector2Length(d);
    if (length<1.f) return;
    const Vector2 normal{-d.y/length,d.x/length};
    for (int y=-int(yWrapping);y<=int(yWrapping);++y) for (int x=-1;x<=1;++x) {
        const Vector2 from{link.origin.x+x*gameWidth,link.origin.y+y*gameHeight};
        if (!flight::arena.visible(Vector2Add(from,Vector2Scale(d,.5f)),length*.5f+18)) continue;
        draw([&](float along,float side) {
            return Vector2Add(from,Vector2Add(Vector2Scale(d,along),Vector2Scale(normal,side)));
        });
    }
}

void drawRelay() {
    const float t=elapsed(Kind::Relay);
    const float flash=1.f-(t-(relay.count-1)*relayPeriod)/.23f;
    if (flash<=0) return;
    constexpr Color cyan{72,238,255,255};
    for (int i=0;i<arcCount;++i) drawLink(arcs[i],[&](auto point) {
        auto prev=point(0,0);
        for (int n=1;n<=10;++n) {
            const float noise=std::sin(n*47.4f+i*11.f+std::floor(t*28)*13.f);
            const auto p=point(n*.1f,n==10 ? 0.f : noise*10);
            DrawLineEx(prev,p,10,Fade(cyan,.28f*flash));
            DrawLineEx(prev,p,4,Fade(cyan,flash));
            DrawLineEx(prev,p,1.7f,Fade(WHITE,flash));
            prev=p;
        }
        DrawCircleV(prev,5,Fade(WHITE,flash));
        DrawCircleLinesV(prev,16-11*flash,Fade(cyan,flash));
    });
}

void drawSiphon() {
    const auto* target=closest(player.position,siphonRange);
    if (!target) return;
    const auto gap=ContactOffset(target->position,player.position,target->wraps());
    const float t=elapsed(Kind::Siphon);
    drawLink({target->position,gap},[&](auto point) {
        constexpr Color rose{255,100,142,255}, mint{139,255,186,255};
        DrawLineEx(point(0,0),point(1,0),8,Fade(rose,.25f));
        for (int side : {-1,1}) {
            auto strand=[&](float u) {
                return point(u,side*7*std::sin(PI*u)*std::sin(4*PI*u-12*t));
            };
            auto prev=strand(0);
            for (int i=1;i<=20;++i) {
                const auto next=strand(i*.05f);
                DrawLineEx(prev,next,2,Fade(rose,.8f));
                prev=next;
            }
            const auto packet=strand(std::fmod(t/siphonPeriod+(side>0 ? .5f : 0.f),1.f));
            DrawCircleV(packet,8,Fade(mint,.35f));
            DrawCircleV(packet,4,mint);
            DrawCircleV(packet,2,WHITE);
        }
    });
}

void drawDrive(const flight::hull::Pose& body) {
    constexpr Color amber{255,146,45,255}, hot{255,245,173,255};
    const float width=body.model.sprite.width*body.scale*.5f+8;
    const float t=elapsed(Kind::Drive);
    for (int side : {-1,1}) {
        auto point=[&](float forward,float out) {
            return Vector2Add(body.centre,Vector2Add(Vector2Scale(body.forward,forward),
                                                     Vector2Scale(body.right,side*(width+out))));
        };
        const auto nose=point(17,0), tail=point(-52-7*std::sin(41*t),0);
        DrawLineEx(nose,tail,10,Fade(amber,.28f));
        DrawLineEx(nose,tail,3,amber);
        DrawLineEx(nose,point(-21,0),2,hot);
        for (int i=0;i<3;++i) {
            const float u=std::fmod(t*2+i/3.f,1.f);
            const float f=52*u-27;
            DrawLineEx(point(f,5),point(f+11,0),4,Fade(hot,1-u));
            DrawLineEx(point(f,5),point(f-11,8),4,Fade(amber,1-u));
        }
    }
}
}

void resetAdmiralGear() {
    relay=siphon={};
    arcCount=0;
}

void updateAdmiralGear(float dt) {
    if (dt<=0 || player.life<=0 || game.gameOver) return;
    relay.update(Kind::Relay,relayPeriod,discharge);
    siphon.update(Kind::Siphon,siphonPeriod,drain);
}

void drawAdmiralGear() {
    if (player.life<=0 || game.gameOver) return;
    if (active(Kind::Relay)) drawRelay();
    if (active(Kind::Siphon)) drawSiphon();
    if (active(Kind::Drive)) {
        const auto body=player.pose();
        drawDrive(body);
        arena::wrappedCopies(body,drawDrive,body.radius()+65);
    }
}
}
