#include "waveBackground.hpp"
#include "lowOrbit.hpp"
#include "carrierDamage.hpp"
#include "carrierWreck.hpp"
#include "ship.hpp"
#include "playfield.hpp"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace waveSky {
namespace {
using Side = ShipAllegiance;
struct Fleet {
    Side side;
    const char* carrierFile;
    const char* escortFile;
    Color drive, fire;
    unsigned char brightness;
    Texture2D carrier[3]{}, escort{};
    carrierWreck::Atlas wreck{};
};
Fleet relay{Side::REBELLION,"texture/backgrounds/relay-carrier.png","texture/backgrounds/relay-escort.png",
            {53,160,240,255},{92,183,211,255},146};
Fleet foundry{Side::EMPIRE,"texture/backgrounds/foundry-carrier.png","texture/backgrounds/foundry-escort.png",
              {255,95,30,255},{227,143,69,255},122};
Fleet outcasts{Side::OUTCASTS,"texture/backgrounds/outcast-carrier.png","texture/backgrounds/outcast-escort.png",
               {251,155,62,255},{197,103,135,255},117};
Texture2D glow{};

Fleet* fleet(Side allegiance) {
    switch (allegiance) {
        case Side::REBELLION: return &relay;
        case Side::EMPIRE: return &foundry;
        case Side::OUTCASTS: return &outcasts;
        default: return nullptr;
    }
}

} // namespace

void halo(Vector2 p,float w,float h,Color color) {
    if (glow.id) DrawTexturePro(glow,{0,0,float(glow.width),float(glow.height)},
                               {p.x,p.y,w,h},{w*.5f,h*.5f},0,color);
}

namespace {
void plume(float x,float y,float r,Color color,float t) {
    const float length=r*(.94f+.06f*std::sin(16*t+y));
    halo({x-length*3,y},length*16,r*5,Fade(color,.26f));
    halo({x-length,y},length*6,r*2.6f,Fade(color,.4f));
    const Color core=ColorLerp(color,WHITE,.45f);
    for (int i=-3;i<=3;++i) {
        const float k=i/3.f;
        const float width=length*(1-k*k*.86f)*(1+.1f*std::sin(17*t+4*i+y));
        const float top=y+r*(k*.72f-.12f);
        DrawRectangleRec({x-width*9,top,width*9,r*.24f},Fade(color,.13f));
        DrawRectangleRec({x-width*3.6f,top,width*3.6f,r*.24f},Fade(color,.3f));
        DrawRectangleRec({x-width,top,width,r*.24f},Fade(core,.58f));
    }
    for (int i=0;i<7;++i) {
        const float phase=t*(.85f+.07f*(i%4))+i*.38197f;
        const float f=phase-std::floor(phase);
        const float dy=std::sin(7.1f*i+y)*(1+f)*r;
        DrawRectangleRec({x-f*length*12,y+dy,r*(1-f)*1.65f,r*.13f},Fade(core,(1-f)*.48f));
    }
}

// Local sprite coordinates, bow right. Keep all drive effects on the nozzles
// even when the rival is flying the opposite course.
void engines(const Fleet& f,bool large,float t) {
    auto pair=[&](float x,float offset,float radius) {
        const float mid=large ? 84.5f : 25.5f;
        for (int side:{-1,1}) plume(x,mid+side*offset,radius,f.drive,t);
    };
    if (&f==&relay) {
        if (!large) return pair(5,18,3.2f);
        plume(5,84.5f,8.5f,f.drive,t);
        pair(13,18,6);
        pair(22,34,4);
        pair(8,61,7);
    } else if (&f==&foundry) {
        if (!large) return pair(3,11,5);
        plume(4,84.5f,10,f.drive,t);
        pair(12,25,9);
        pair(28,53,7);
    } else {
        if (!large) return pair(6,6,3);
        plume(11,84.5f,9,f.drive,t);
        pair(35,21,7);
        pair(66,42,6);
    }
}

struct Pose {
    Vector2 middle;
    float angle,scale;
    Vector2 point(float x,float y) const {
        const Vector2 p{(x-208)*scale,(y-84.5f)*scale};
        return Vector2Add(middle,Vector2Rotate(p,angle*DEG2RAD));
    }
};

// Local to the torn edge, so the wake follows either ship through a return pass.
// Time drives every particle, including pauses, without touching combat RNG.
void burningHull(const Fleet& f,int stage,float t,float sinceHit) {
    const Vector2 p=carrierDamage::site(f.side,stage);
    const float vent=stage==1 ? -1.f : 1.f;
    t+=p.x*.036f+p.y*.07f;
    const float flicker=.87f+.09f*std::sin(17*t)+.04f*std::sin(36*t);
    halo(p,85,66,Fade({235,77,21,255},.67f*flicker));
    for (int i=0;i<16;++i) {
        const float speed=.61f+.04f*(i%3);
        const float cycle=t*speed+.618f*i;
        const float age=cycle-std::floor(cycle);
        if (age>sinceHit*speed) continue;
        const float spread=std::sin(13.7f*i+2*age);
        const float x=p.x-105*age+spread*12, y=p.y+vent*age*(49+16*spread);
        const float r=4+age*11;
        DrawRectangleRec({x-r,y-r,2*r,2*r},Fade({76,63,65,255},.34f*(1-age)));
        DrawRectangleRec({x-age*35,y+spread*12,4-2*age,3-2*age},
                         Fade({245,123,39,255},.85f*(1-age)));
    }
    // Short flares give way to a flickering burn along the exposed ribs.
    for (int i=0;i<3;++i) {
        const float phase=(11+stage+i)*t+i*5;
        const float x=p.x+(i-1)*11.f, y=p.y+vent*(i==1 ? 0 : 5);
        const float flare=1+.55f*std::max(0.f,1-sinceHit*2);
        const float h=(i==1 ? 30.f : 18.f)*flare*(1+.3f*std::sin(phase)+.17f*std::sin(4*t+i));
        for (int j=5;j>=0;--j) {
            const float k=j/5.f, r=7-4.5f*k;
            const float bend=k*(.48f*h+4*std::sin(phase-3*k));
            const auto heat=ColorLerp({255,192,76,255},{212,55,18,255},k);
            DrawRectangleRec({x-bend-r,y+vent*h*k-r,2*r,2*r+2},Fade(heat,.86f-.42f*k));
        }
    }
}

void vessel(const Fleet& f,Pose pose,float t,bool large,int brightness,int damage=0,float sinceHit=2) {
    damage=std::min(damage,2);
    const auto sprite=large ? f.carrier[damage] : f.escort;
    const float extent=(sprite.width*.55f+(large ? 112 : 46))*pose.scale;
    if (!sprite.id || !flight::arena.visible(pose.middle,extent)) return;
    rlPushMatrix();
    rlTranslatef(pose.middle.x,pose.middle.y,0);
    rlRotatef(pose.angle,0,0,1);
    rlScalef(pose.scale,pose.scale,1);
    rlTranslatef(-sprite.width*.5f,-sprite.height*.5f,0);
    engines(f,large,t);
    const auto b=static_cast<unsigned char>(brightness);
    DrawTexture(sprite,0,0,{b,b,b,255});
    if (large) {
        for (int sign:{-1,1}) {
            if (&f==&foundry) {
                halo({139.5f,84.5f+35*sign},55,55,Fade(f.drive,.19f+.08f*std::sin(4*t+sign)));
            } else if (&f==&relay) {
                const float pulse=std::pow(std::max(0.f,std::cos(t*4.2f+.3f*sign)),9.f);
                halo({10,84.5f+sign*61},26,34,Fade(f.drive,.27f));
                for (Vector2 p : {Vector2{40,84.5f+sign*76}, Vector2{366,84.5f+sign*18}}) {
                    halo(p,15,15,Fade({205,132,65,255},pulse*.65f));
                    DrawRectangleRec({p.x-1,p.y-1,2,2},Fade({208,155,85,255},.25f+.6f*pulse));
                }
            }
        }
        if (&f==&outcasts) halo({190,84.5f},72,26,{43,203,222,55});
        for (int i=1;i<=damage;++i) burningHull(f,i,t,i==damage ? sinceHit : 2);
    }
    rlPopMatrix();
}

void convoy(const Fleet& f,const Sequence& sky) {
    const float t=sky.seconds;
    if (t>13.f) return;
    const bool patrol=sky.scene()==Scene::Patrol;
    const bool returning=sky.wave==4 || (sky.battles%2 && !patrol);
    const float heading=patrol ? 9 : returning ? 169 : -13;
    auto pass=[&](float offset,float lane,float speed,float size,int light,bool large=false) {
        const float along=offset+(t-5.5f)*speed;
        const Vector2 delta=Vector2Rotate({along,lane},heading*DEG2RAD);
        const Vector2 p{screenWidth*.5f+delta.x,screenHeight*.5f+delta.y};
        vessel(f,{p,heading,size},t+lane,large,light*f.brightness/162,large ? sky.battles : 0);
    };
    // The scouts enter from off screen ahead of the hull. Let the planet
    // recede behind them without fading or teleporting a formation into view.
    pass(560,-184,354,.72f,122);
    pass(397,-258,354,.63f,117);
    pass(-210,-270,337,.85f,151);
    pass(212,213,395,.98f,152);
    pass(100,265,395,.76f,125);
    if (patrol) return;
    pass(-522,215,318,.74f,144);
    pass(-650,147,318,.62f,122);
    pass(0,0,388,1.68f,162,true);
}

// The upper ship travels left, the lower one travels right. Swap the
// formations on each return so they re-enter from the edge they left.
Pose course(bool upper,float t) {
    const float dt=t-6, along=dt*(115+3.95f*dt*dt);
    const float side=upper ? -1.f : 1.f;
    return {{960+side*along,540+side*(240-.08f*along)},upper ? 175.4f : -4.6f,1.04f};
}

Vector2 muzzle(const Fleet& f,Pose pose,int shot,bool broadside) {
    // Once the bows cross, switch to the inboard gun decks. In local
    // coordinates the other lane is above both ships, even on the return course.
    if (broadside) {
        if (&f==&foundry) return pose.point(shot ? 243 : 193,36);
        if (&f==&outcasts) return shot ? pose.point(225,39) : pose.point(247,61);
        return shot ? pose.point(164,54) : pose.point(134,64);
    }
    if (&f==&foundry) return shot ? pose.point(394,41.5f) : pose.point(411,84.5f);
    if (&f==&outcasts) return pose.point(330,84.5f+(shot ? -23 : 23));
    return shot ? pose.point(342,68.5f) : pose.point(278,65.5f);
}

constexpr float flightTime=.48f;
constexpr float launchAt(int volley,int shot=0) { return 2.02f+.89f*volley+.15f*shot; }
constexpr int breachVolley(bool upperTarget) { return upperTarget ? 4 : 5; }

struct Formation {
    const Fleet& fleet;
    int prior;
    bool upper;

    void draw(float t) const {
        const auto p=course(upper,t);
        const float sinceHit=t-launchAt(breachVolley(upper))-flightTime;
        const bool torn=sinceHit>=0 && prior<2;
        vessel(fleet,p,t,true,fleet.brightness,prior+int(torn),torn ? sinceHit : 2);
        vessel(fleet,{p.point(15,233),p.angle,.66f},t,false,fleet.brightness*3/4);
        if (!torn || sinceHit>1.6f) return;
        // Tumbling plates retain the carrier's momentum at impact.
        const auto lip=carrierDamage::site(fleet.side,prior+1);
        const auto atHit=course(upper,t-sinceHit);
        const float sign=prior==0 ? -1.f : 1.f;
        for (int i=0;i<8;++i) {
            const float vx=116+std::sin(3.88f*i)*91, vy=sign*(45+(i*87)%115);
            const auto pos=atHit.point(lip.x+vx*sinceHit,lip.y+vy*sinceHit);
            const float size=(i%3==0 ? 14.f : 8.f)*(1-.29f*sinceHit);
            const Color c=i%2 ? Color{111,78,58,255} : Color{81,88,102,255};
            DrawRectanglePro({pos.x,pos.y,size,size*.52f},{size*.5f,size*.26f},
                             (i+1)*75*sinceHit,Fade(c,1-sinceHit/1.6f));
        }
    }
};

// The breaking shot, the torn sprite and the fire share one position and clock.
// These salvos never enter the projectile, hit detection or audio systems.
void salvo(const Formation& attacker,const Formation& target,float t,int volley,int shot) {
    const float launch=launchAt(volley,shot), age=t-launch;
    constexpr float tail=.65f;
    if (age<-.14f || age>flightTime+tail) return;
    const bool breach=volley==breachVolley(target.upper) && !shot && target.prior<2;
    const Vector2 aim=breach ? carrierDamage::site(target.fleet.side,target.prior+1)
        : Vector2{108.f+float((volley*57+shot*89)%184),shot ? 75.f : 95.f};
    const Color color=attacker.fleet.fire;
    const bool broadside=launch>=4.65f;
    if (age<.13f) {
        auto gun=muzzle(attacker.fleet,course(attacker.upper,t),shot,broadside);
        const float hot=1-std::abs(age)/.14f;
        halo(gun,48,48,Fade(color,.55f*hot));
        DrawRectangleV({gun.x-3,gun.y-3},{6,6},Fade(color,hot));
    }
    if (age<0) return;
    if (age<flightTime) {
        const auto from=muzzle(attacker.fleet,course(attacker.upper,launch),shot,broadside);
        const auto to=course(target.upper,launch+flightTime).point(aim.x,aim.y);
        const float f=age/flightTime;
        const auto head=Vector2Lerp(from,to,f);
        const auto back=Vector2Lerp(from,to,std::max(0.f,f-.18f));
        DrawLineEx(back,head,5,Fade(color,.10f));
        DrawLineEx(Vector2Lerp(back,head,.32f),head,2,Fade(color,.58f));
        halo(head,15,15,Fade(color,.5f));
    } else {
        const float f=(age-flightTime)/tail;
        const auto hit=course(target.upper,t).point(aim.x,aim.y);
        const float flash=breach ? 122.f : 72.f;
        halo(hit,flash,flash,Fade({239,127,49,255},.58f*(1-f)));
        for (int i=0;i<13;++i) {
            const float a=2.4f*i+volley;
            const float reach=(16+(i*31)%40)*f*(2-f);
            const float size=(1-f)*(i%3==0 ? 9 : 4);
            Vector2 p{hit.x+std::cos(a)*reach-size*.5f, hit.y+std::sin(a)*reach-size*.5f};
            DrawRectangleV(p,{size,size},Fade(i%3 ? Color{207,108,43,255} : Color{245,185,95,255},.76f*(1-f)));
        }
    }
}

void battle(const Fleet& friendly,const Fleet& hostile,const Sequence& sky) {
    const float t=sky.seconds;
    if (t>12.5f) return;
    const bool returning=sky.battles%2!=0;
    const Formation ally{friendly,sky.battles,returning};
    const Formation foe{hostile,sky.rivalPasses(),!returning};
    const Formation& upper=returning ? ally : foe;
    const Formation& lower=returning ? foe : ally;
    upper.draw(t);
    lower.draw(t);
    for (int i=0;i<9;++i)
        for (int shot=0;shot<2;++shot)
            salvo(i%2 ? upper : lower,i%2 ? lower : upper,t,i,shot);
}

// Arrive during the flagship warning and stand off its port quarter. The
// burning carrier stays in view however long the boss fight takes.
Pose stationGuard(float t) {
    const float approach=std::max(0.f,1-t/4.4f);
    return {{506-850*approach*approach+88*std::sin(t*.074f),
             331-143*approach*approach+27*std::sin(t*.125f)},9.5f+1.4f*std::sin(t*.094f),1.12f};
}

} // namespace

// A pixel cloud expands, cools to embers, then disperses as soot. Local
// deterministic phases keep the distant fire independent of gameplay RNG.
void detonation(Vector2 p,float age,float radius,float phase) {
    if (age<0 || age>=1.75f) return;
    const float f=age/1.75f, heat=std::max(0.f,1-age*1.12f);
    const float extent=radius*(1-std::exp(-5*age));
    halo(p,radius*3.8f,radius*3.1f,Fade({247,86,24,255},.65f*heat));
    for (int i=0;i<32;++i) {
        const float a=2.4f*i+phase;
        const float k=1-i/32.f;
        const float d=extent*(.24f+.78f*k+.13f*std::sin(5*a))*(.78f+.65f*f);
        const float r=std::max(1.f,std::round(radius*(.14f+.1f*std::cos(7*a))*(1-f)));
        const float x=std::round((p.x+std::cos(a)*d)*.25f)*4;
        const float y=std::round((p.y+std::sin(a)*d*.86f)*.25f)*4;
        const float light=std::clamp(heat*1.8f-.62f*k+.17f*std::sin(i*11.f),0.f,1.f);
        const auto base=ColorLerp({60,53,58,255},{218,66,21,255},std::min(1.f,light*2));
        const auto color=ColorLerp(base,{255,213,116,255},std::max(0.f,2*light-1));
        DrawRectangleRec({x-r,y-r,2*r,2*r},Fade(color,.86f*(1-f)));
    }
    halo(p,radius*1.7f,radius*1.4f,Fade({255,205,110,255},heat*.95f));
}

namespace {
void shockwave(Vector2 p,float age) {
    if (age<0 || age>2.5f) return;
    const float flash=std::max(0.f,1-age*2);
    halo(p,810,37,Fade({255,192,94,255},.84f*flash));
    halo(p,235,165,Fade({255,245,177,255},flash));
    if (age<1.25f) {
        const float radius=310*(1-std::exp(-2.5f*age));
        DrawRing(p,std::max(0.f,radius-4),radius,0,360,72,
                 Fade({255,154,74,255},.38f*(1-age/1.25f)));
    }
    for (int i=0;i<68;++i) {
        const float a=i*2.4f, life=1.1f+(i%9)*.17f;
        if (age>life) continue;
        const float speed=82+(i*149)%284;
        const Vector2 unit{std::cos(a),std::sin(a)};
        const auto head=Vector2Add(p,Vector2Scale(unit,speed*age));
        const auto tail=Vector2Subtract(head,Vector2Scale(unit,2+speed*.06f*(1-age/life)));
        const Color metal=i%3 ? Color{234,119,44,255} : Color{255,211,129,255};
        DrawLineEx(tail,head,2+i%3,Fade(metal,.86f*(1-age/life)));
    }
}

// Positions are relative to the last intact frame, never to the new wave's
// camera, opponent or clock. Each plate inherits a rightward drift and spin.
void scatter(const Fleet& f,Pose p,float age) {
    if (!f.wreck.texture.id) return;
    const float fade=std::clamp((wreckSeconds-1-age)/4.f,0.f,1.f);
    for (int i=0;i<carrierWreck::count;++i) {
        const auto& part=f.wreck.pieces[i];
        const auto c=part.center;
        const float dx=(c.x-208)*.51f, dy=(c.y-84.5f)*1.14f;
        const float vx=34+dx+std::sin(i*5.1f)*24;
        const float vy=12+dy+std::cos(i*3.5f)*24;
        const auto pos=p.point(c.x+vx*age,c.y+vy*age);
        const float spin=(i%2 ? 1 : -1)*(11+(i*43)%38);
        const float angle=p.angle+age*spin;
        const float w=part.source.width*p.scale,h=part.source.height*p.scale;
        if (!flight::arena.visible(pos,w+h)) continue;
        const float heat=std::max(0.f,1-age/5);
        const auto tint=ColorLerp({97,99,109,255},{203,134,101,255},heat);
        DrawTexturePro(f.wreck.texture,part.source,{pos.x,pos.y,w,h},{w*.5f,h*.5f},angle,Fade(tint,fade));
        if (i%3==0) {
            const auto hot=Vector2Add(pos,Vector2Rotate({-w*.27f,h*.1f},angle*DEG2RAD));
            detonation(hot,age-.12f*i,24+i*2.f,i);
        }
    }
    // Smaller, cooler shards coast beyond the large sections.
    for (int i=0;i<38;++i) {
        const float a=i*2.4f, speed=31+(i*13)%69;
        const auto pos=p.point(208+std::cos(a)*(70+age*speed)+age*51,
                               84+std::sin(a)*(27+age*speed)+age*19);
        const float size=3+(i*37)%11;
        const auto metal=ColorLerp({63,65,79,255},{198,95,49,255},std::max(0.f,1-age/3));
        DrawRectanglePro({pos.x,pos.y,size,size*.46f},{size*.5f,size*.23f},
                         i*31+age*(50+i*3),Fade(metal,.85f*fade));
    }
}

void destruction(const Fleet& f,const Wreck& wreck) {
    constexpr float split=.58f;
    const float t=wreck.age;
    const float local=wreck.carrierTime+std::min(split,t);
    const Pose p=stationGuard(local);
    if (t<split) vessel(f,p,local,true,f.brightness,2);
    else scatter(f,p,t-split);
    if (t>3.1f) return;
    // The two old breaches ignite first, followed by the core and bow.
    for (int i:{1,2}) {
        auto q=carrierDamage::site(f.side,i);
        detonation(p.point(q.x,q.y),t-.23f*(i-1),50,1.7f*i);
    }
    detonation(p.point(330,80),t-.41f,64,2);
    detonation(p.middle,t-split,121,1);
    detonation(p.point(104,89),t-.81f,76,4);
    shockwave(p.middle,t-split);
}
} // namespace

const carrierWreck::Atlas& wreckAtlas(ShipAllegiance side) {
    const auto* f=fleet(side);
    return f ? f->wreck : relay.wreck;
}

void load() {
    if (glow.id) return;
    lowOrbit::load();
    for (Fleet* f:{&relay,&foundry,&outcasts}) {
        // Bake both scars once. A hit only changes which sprite is drawn.
        Image hull=LoadImage(f->carrierFile);
        if (hull.data) {
            ImageFormat(&hull,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            for (int i=0;i<=2;++i) {
                if (i) carrierDamage::breach(hull,f->side,i);
                f->carrier[i]=LoadTextureFromImage(hull);
            }
            f->wreck=carrierWreck::bake(hull,f->side);
            UnloadImage(hull);
        }
        f->escort=LoadTexture(f->escortFile);
    }
    auto image=GenImageGradientRadial(64,64,0,WHITE,{255,255,255,0});
    glow=LoadTextureFromImage(image);
    UnloadImage(image);
    if (glow.id) SetTextureFilter(glow,TEXTURE_FILTER_BILINEAR);
}

void unload() {
    lowOrbit::unload();
    for (Fleet* f:{&relay,&foundry,&outcasts}) {
        for (auto& hull:f->carrier) {
            if (hull.id) UnloadTexture(hull);
            hull={};
        }
        if (f->wreck.texture.id) UnloadTexture(f->wreck.texture);
        f->wreck={};
        if (f->escort.id) UnloadTexture(f->escort);
        f->escort={};
    }
    if (glow.id) UnloadTexture(glow);
    glow={};
}

void draw(const Sequence& sky,Side pilot) {
    if (!sky.active()) return;
    lowOrbit::draw(sky);
    if (sky.wreck.active()) {
        if (const auto* lost=fleet(sky.wreck.faction)) destruction(*lost,sky.wreck);
    }
    const auto scene=sky.scene();
    if (scene==Scene::Orbit || scene==Scene::Aftermath) return;
    const auto* hostile=fleet(sky.rival);
    if (scene==Scene::Flagship) {
        if (!sky.wreck.active() && hostile)
            vessel(*hostile,stationGuard(sky.seconds),sky.seconds,true,hostile->brightness,2);
        return;
    }
    const auto* friendly=fleet(pilot);
    if (!friendly || !friendly->carrier[0].id) return;
    if (scene!=Scene::Battle) convoy(*friendly,sky);
    else if (hostile && hostile!=friendly && hostile->carrier[0].id) battle(*friendly,*hostile,sky);
}
} // namespace waveSky
