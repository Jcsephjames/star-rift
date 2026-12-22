#include "arcadeFittings.hpp"
#include "../../tools/cosmox/types.hpp"
#include "arcadeModels.hpp"
#include "fusion/rig.hpp"
#include "riftEquipment.hpp"

namespace arcade3d {
namespace {
using namespace fusion::rig;
using riftGear::Fusion;
using riftGear::Kind;
using riftGear::Slot;

// The deck, wings and bells use the Flight Deck sockets. The extra forward
// hardpoint and barrel heights are measured on the corresponding GLB skins.
// The Magpie's cradle stays on its cab, behind the open recovery jaws.
struct Sockets { float gunY, foreY, foreZ; };
constexpr Sockets sockets[]{
    {.83f, .87f,-2.16f}, {.80f, .99f,-2.5f}, {1.87f,1.72f,-.95f}, {1.94f,1.22f,-2.25f},
    {.81f,1.06f,-2.5f},  {.68f,1.15f,-2.5f}, { .59f, .89f,-2.5f}, {0,    1.07f,-2.f},
    {1.35f,1.53f,-1.75f},{.79f, .91f,-2.f},  {1.03f,1.61f, 0},    { .96f, .88f,-1.f},
    {1.48f,1.22f,-2.25f},{.78f,1.24f,-1.25f}
};
static_assert(std::size(sockets)==fusion::mounts.size());

// Compact, flat-shaded metalwork. The showroom rig contains tiny rivets and
// display drones that would obscure the live fighters and projectiles here.
// Batch all the opaque faces in one pass, including the moving linkages.
struct Metal {
    Vector3 light;
    Color tint;

    void face(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Vector3 normal,Color colour) const {
        const float brightness=colour.b>205 || colour.r==255 ? 1.f :
            .55f+.45f*std::max(0.f,Vector3DotProduct(normal,light));
        const auto t=ColorTint(colour,tint);
        rlColor4ub(t.r*brightness,t.g*brightness,t.b*brightness,t.a);
        for (auto p:{a,b,c,c,d,a}) rlVertex3f(p.x,p.y,p.z);
    }

    void bar(Vector3 a,Vector3 b,float w,float h,Color c,float taper=1) const {
        const auto dir=Vector3Normalize(b-a);
        const auto side=Vector3Normalize(Vector3CrossProduct(fabsf(dir.y)>.99f?X:Y,dir));
        const auto up=Vector3CrossProduct(dir,side);
        const Vector3 u=side*(w*.5f),v=up*(h*.5f);
        const Vector3 d[]{Vector3Negate(u+v),u-v,u+v,v-u};
        const Vector3 normals[]{Vector3Negate(up),side,up,Vector3Negate(side)};
        face(a+d[3],a+d[2],a+d[1],a+d[0],Vector3Negate(dir),c);
        face(b+d[0]*taper,b+d[1]*taper,b+d[2]*taper,b+d[3]*taper,dir,c);
        for (int i=0;i<4;++i) {
            int j=(i+1)%4;
            face(a+d[i],a+d[j],b+d[j]*taper,b+d[i]*taper,normals[i],c);
        }
    }
    void plate(Vector3 centre,float w,float h,float length,Color c) const {
        bar(centre-Z*(length*.5f),centre+Z*(length*.5f),w,h,c);
    }
    void hub(Vector3 p,float radius,float h,Color c) const {
        // Eight facets, with cap triangles sharing the centre.
        const auto top=p+Y*h;
        for (int i=0;i<8;++i) {
            Vector3 a=radial(i*PI/4)*radius,b=radial((i+1)*PI/4)*radius;
            face(p+a,top+a,top+b,p+b,radial((i+.5f)*PI/4),c);
            face(top,top+b,top+a,top,Y,c);
            face(p,p+a,p+b,p,Vector3Negate(Y),c);
        }
    }
};

struct Fittings : Metal {
    int id;
    const fusion::Mounts& m;
    float t,thrust,kick;
    const riftGear::Rack* rack;
    Color exhaust;
    const cosmox::Paint* look;

    bool has(Kind k) const {
        return rack && rack->enabled && riftGear::slotFor(k,*rack)<rack->count;
    }
    void guns() const {
        const bool plasma=has(Kind::Plasma);
        const auto beam=look?look->colors[5]:plasma?cyan:brass;
        if (plasma && !has(Kind::Sniper)) {
            // The plasma beam comes from the nose, even on the melee Sickle.
            const auto emitter=pos(m.nose)+Y*.36f+Z*.22f;
            plate(emitter,.54f,.36f,.66f,iron);
            plate(emitter+Y*.20f,.20f,.11f,.64f,beam);
            plate(emitter-Z*.32f,.46f,.3f,.17f,ivory);
        }
        if (look && look->reward==2) {
            // Crimson Blades are fixed cosmetic fins. The equipment blades
            // below still deploy at their original gameplay positions.
            for (int side:{-1,1}) {
                const auto root=pos(m.wingFor(side))+Y*.15f;
                const auto edge=root+X*(side*.39f)-Z*.81f;
                bar(root,edge,.39f,.14f,{227,42,75,255},.04f);
                bar(root+Y*.08f,edge+Y*.06f,.08f,.04f,{255,174,140,255},.1f);
            }
        }
        if (id==7) return; // Rivet Sickle has no stock barrels.
        const auto& layout=flight::hull::layout(id);
        for (int i=0;i<layout.guns();++i) {
            const float height=id==6 && i==2 ? .89f : sockets[id].gunY;
            const auto muzzle=mountPoint(id,layout.mounts[i],height)+Y*.12f;
            // The short jaw and chisel-tip mounts grip from the front.
            const bool shortMount=id==10 || id==11 || id==13;
            const auto breech=muzzle+Z*(shortMount?.18f:.55f);
            plate(breech-Y*.10f,.35f,.25f,.38f,iron);
            const auto tip=muzzle+Z*(kick*(shortMount?.12f:.26f));
            bar(tip,tip+Z*(shortMount?.44f:.85f),.19f,.19f,steel,1.32f);
            plate(tip+Z*.075f,.25f,.24f,.15f,kick>.68f?ivory:beam);
            if (plasma || look) plate(breech+Y*.13f,.13f,.05f,.37f,beam);
        }
    }

    void engines() const {
        const bool overdrive=has(Kind::Overdrive),flame=has(Kind::Flame);
        const bool solar=rack && riftGear::fused(Fusion::SolarEngine,*rack);
        const float boost=ease(.55f,1.f,thrust);
        for (int side:{1,-1}) {
            if (side<0 && m.singleEngine()) break;
            const auto p=pos(m.engineFor(side));
            const auto bell=p+Z*(.09f+.11f*thrust);
            const float radius=solar?.48f:overdrive?.39f:.27f;
            bar(p-Z*.20f,bell,radius*2,radius*2,iron,1.08f);
            plate(bell,radius*2.20f,radius*2.20f,.105f,overdrive?brass:steel);
            const auto jet=bell+Z*(.16f+.18f*thrust+.035f*sinf(36*t+side));
            bar(bell,jet,radius*1.65f,radius*1.65f,exhaust,.55f);
            if (solar || flame || overdrive) {
                // A rotating collar flares open under boost, exposing a hot core.
                const int fins=solar?8:4;
                for (int i=0;i<fins;++i) {
                    const float a=2*PI*i/fins+t*.9f;
                    const Vector3 out{cosf(a),sinf(a),0};
                    const auto hinge=p+out*radius;
                    const auto tip=bell+out*(radius+.06f+boost*(solar?.32f:.11f))
                                   +Z*(.23f+(solar?.42f:.14f)*boost);
                    bar(hinge-Z*.28f,hinge,.18f,.19f,steel);
                    bar(hinge,tip,.23f,.18f,i%2?brass:flame?ember:ivory,.66f);
                }
            }
        }
    }

    // The shield deploys the ram. A collision releases the separate orbiting
    // cutters, which continue to be drawn by drawMelee at their hit locations.
    void blades(const Slot& s) const {
        const bool ram=s.fusion==Fusion::Juggernaut;
        const float open=deploy(s),spin=ram?deploy(s.partner):open;
        for (int side:{-1,1}) {
            const auto wing=pos(m.wingFor(side));
            const auto base=wing+Y*.15f-Z*.30f;
            const auto rotor=base+Y*(.14f+.20f*open)-Z*(.12f+open*(ram?1.06f:.55f))
                             -X*(side*open*(ram?.52f:.15f));
            bar(wing,rotor,.34f,.23f,steel);
            bar(wing+Y*.12f,rotor+Y*.12f,.13f,.10f,brass);
            hub(rotor,.32f,.13f,iron);
            const auto centre=rotor+Y*.16f;
            for (int j=0;j<3;++j) {
                const float a=side*(2*PI*j/3+t*2+12*(ram?s.partner.span-s.partner.left:s.span-s.left));
                const auto tip=centre+radial(a)*(.31f+.21f*open);
                bar(centre,tip,.16f,.12f,steel);
                bar(tip,tip+radial(a+side*1.8f)*(.17f+.22f*open),.16f,.11f,
                    look && look->reward==2 ? red : spin>.1f?ivory:brass,.24f);
            }
            hub(centre+Y*.05f,.17f,.09f,ram?cyan:ember);
        }
    }

    static float deploy(const riftGear::Component& c) {
        return ease(0,.20f,std::min(c.span-c.left,c.left));
    }
    float sinceShot(const Slot& s) const {
        return riftGear::cooldown(s.type,rack->mods,*rack)-s.recharge;
    }
    void launcher(Vector3 p,const Slot& s) const {
        // Missile Swarm launches on the input frame. Open in the last part
        // of recharge so the volley can leave without a gameplay delay.
        const bool volley=s.type==Kind::Missiles,carrier=s.fusion==Fusion::CarrierGroup;
        const float open=volley?std::max(1-ease(0,.4f,s.recharge),1-ease(.08f,.34f,sinceShot(s))):deploy(s);
        plate(p,.86f,.32f,1.02f,iron);
        for (int side:{-1,1}) {
            const auto round=p+X*(side*.185f)+Y*.18f;
            if ((volley && s.recharge<.45f) || carrier) {
                bar(round+Z*.34f,round-Z*.33f,.20f,.17f,ivory);
                bar(round-Z*.33f,round-Z*.59f,.22f,.20f,red,.1f);
            }
            const auto door=p+X*(side*(.205f+.28f*open))+Y*(.30f-.08f*open);
            plate(door,.39f,.105f,.99f,steel);
            plate(door+Y*.064f,.22f,.06f,.74f,volley?brass:cyan);
            if (!volley) {
                const auto rail=door+X*(side*.26f);
                plate(rail,.18f,.19f,1.16f,ivory);
                plate(rail-Z*(open*.4f),.13f,.22f,.32f,carrier?red:cyan);
            }
        }
    }
    void cannon(Vector3 p,const Slot& s) const {
        const bool rail=s.fusion==Fusion::RailCannon;
        const float wind=rail && s.left>0 ? ease(0,s.span,s.span-s.left) : 0;
        const float recoil=s.left>0 ? 0.f : 1-ease(0,.24f,sinceShot(s));
        plate(p,.68f,.33f,.74f,iron);
        for (int side:{-1,1}) {
            const auto base=p+X*(side*.20f)+Y*.15f;
            const auto tip=base-Z*(.89f+.54f*wind-.42f*recoil);
            bar(base+Z*.20f,tip,.235f,.27f,steel,.77f);
            plate(tip,.29f,.31f,.19f,brass);
            bar(base+Y*.14f,tip+Y*.14f,.12f,.044f,look?look->colors[5]:rail?cyan:ivory);
        }
    }

    void module(Vector3 p,const Slot& s) const {
        const auto k=s.type;
        const float open=deploy(s);
        if (k==Kind::Missiles || k==Kind::Interceptors) return launcher(p,s);
        if (k==Kind::Scrap || k==Kind::Repair || k==Kind::Swarm) {
            plate(p,.78f,.29f,.82f,iron);
            plate(p+Y*.17f,.65f,.095f,.68f,ivory);
            if (k==Kind::Repair || s.fusion==Fusion::SalvageBay) {
                plate(p+Y*.24f,.53f,.07f,.17f,{19,147,111,255});
                plate(p+Y*.24f,.17f,.07f,.53f,{19,147,111,255});
            }
            if (k!=Kind::Repair) for (int side:{-1,1}) {
                auto fork=p+X*(side*.35f);
                bar(fork+Z*.28f,fork-Z*(.54f+.23f*open),.14f,.41f,ember);
            }
            return;
        }
        if (k==Kind::Bomb || k==Kind::Mines || k==Kind::Decoy) {
            plate(p,.78f,.27f,.79f,iron);
            for (int i:{-1,1}) plate(p+X*(i*.28f)+Y*.16f,.16f,.16f,.78f,brass);
            hub(p+Y*.13f,.24f,.17f,k==Kind::Mines?ember:red);
            if (k==Kind::Decoy) {
                hub(p+Y*.30f,.14f,.11f+.38f*open,cyan);
                if (s.fusion==Fusion::TrojanBeacon) for (int side:{-1,1}) {
                    auto fin=p+X*(side*(.39f+.19f*open));
                    plate(fin,.21f,.38f,1.02f,iron);
                    for (int j:{-1,0,1}) plate(fin+Y*.23f+Z*(j*.29f),.19f,.09f,.18f,red);
                }
            }
            return;
        }

        const bool gravity=k==Kind::Gravity;
        const auto light=gravity || k==Kind::Phase ? Color{203,146,255,255} :
                         k==Kind::Drive || k==Kind::Siege ? ember :
                         k==Kind::Cloak || k==Kind::Siphon ? mint : cyan;
        hub(p-Y*.15f,.415f,.24f,iron);
        hub(p+Y*.09f,.34f,.10f,steel);
        hub(p+Y*.19f,.24f,.09f+.13f*open,light);
        hub(p+Y*(.28f+.13f*open),.14f,.05f,gravity?black:ivory);
        if (k==Kind::Siphon || k==Kind::Relay || k==Kind::Siege) {
            // Split collector forks and a broad, front-facing siege emitter.
            for (int side:{-1,1}) {
                auto root=p+X*(side*.37f);
                auto end=root+X*(side*.18f*open)-Z*(.46f+.24f*open);
                bar(root+Z*.24f,end,.19f,.27f,steel);
                plate(end,.22f,.31f,.23f,light);
            }
            if (k==Kind::Siege) plate(p-Z*(.46f+.24f*open),.95f,.22f,.16f,brass);
            return;
        }
        const bool singularity=s.fusion==Fusion::SingularityMine;
        const int segments=singularity?6:3;
        for (int i=0;i<segments;++i) {
            auto a=t*1.5f+i*2*PI/segments;
            auto arm=p+radial(a)*((singularity?.52f:.37f)+.16f*open)+Y*.15f;
            bar(arm,arm+radial(a+1.85f)*(singularity?.46f:.30f),.13f,.16f,gravity?light:brass);
            if (singularity) plate(arm,.20f,.24f,.20f,i%2?ivory:brass);
        }
    }

    void draw() const {
        guns();
        engines();
        if (!rack) return;
        const auto& f=sockets[id];
        const Vector3 fore{m.nose.x,f.foreY,f.foreZ};
        const auto shift=has(Kind::Blades)?Z*.38f:Vector3{};
        const Vector3 stations[]{pos(m.deck),pos(m.portWing)+shift,pos(m.wing)+shift,fore};
        int n=0;
        if (rack->enabled) for (int i=0;i<rack->count;++i) {
            const auto& s=rack->slots[i];
            if (s.fusion==Fusion::Juggernaut || s.type==Kind::Blades) blades(s);
            else if (s.type==Kind::Sniper) cannon(fore+Y*.14f,s);
            else if (s.type!=Kind::Overdrive && s.type!=Kind::Flame && s.type!=Kind::Plasma)
                module(stations[n++]+Y*.14f,s);
        }
        if (rack->prototype.type && (rack->prototype.ready() || rack->prototype.left>0) &&
            n<int(std::size(stations))-int(has(Kind::Sniper))) {
            Slot sample{*rack->prototype.type,1};
            sample.span=rack->prototype.span;
            sample.left=rack->prototype.left;
            module(stations[n]+Y*.14f,sample);
        }
    }
};
} // namespace

void drawFittings(int shipId,Matrix placement,const riftGear::Rack* equipment,
                  float time,float thrust,float recoil,Color tint,Color exhaust,const cosmox::Paint* look) {
    if (shipId<0 || shipId>=int(fusion::mounts.size()) || !tint.a) return;
    constexpr Vector3 sun{-.42f,.79f,-.45f};
    const auto brightness=[sun](Vector3 v){return Vector3DotProduct(Vector3Normalize(v),sun);};
    const Vector3 light{brightness({placement.m0,placement.m1,placement.m2}),
                        brightness({placement.m4,placement.m5,placement.m6}),
                        brightness({placement.m8,placement.m9,placement.m10})};
    rlPushMatrix();
    rlMultMatrixf(MatrixToFloat(placement));
    rlBegin(RL_TRIANGLES);
    Fittings{{light,tint},shipId,fusion::mountsFor(shipId),time,thrust,recoil,equipment,exhaust,look}.draw();
    rlEnd();
    rlPopMatrix();
}
} // namespace arcade3d
