#include "arcadeBosses.hpp"
#include "../../tools/cosmox/designs.hpp"
#include "arcadeModels.hpp"
#include "enemies.hpp"
#include "fusionMounts.hpp"
#include <array>
#include <initializer_list>
#include <raymath.h>
#include <rlgl.h>

namespace arcade3d {
namespace {
constexpr Color iron{44,43,51,255}, steel{109,116,124,255}, brass{218,154,77,255};
constexpr Color ember{255,98,42,255}, hot{255,239,168,255}, mint{121,251,220,255};

// Combat refits bridge gaps in the display models that are solid in the
// original contact masks. Each section runs from port to starboard in
// layout pixels, at a height measured on the GLB. Close the underside too
// so the blade supports are still visible during an inverted roll.
struct Section { float left,right,row; };
struct Keel {
    int id;
    Matrix placement;
    Color tint;

    void rail(std::initializer_list<Section> profile, float base, float rise, Color paint,
              bool mirror=false) const {
        auto section = [&](Section s) {
            constexpr float width=flight::art::lastLight.width;
            if (mirror) s={width-s.right,width-s.left,s.row};
            const float lip = (s.right-s.left)*.18f;
            auto point = [&](float x,float y) {
                return Vector3Transform(mountPoint(id,{x,s.row},y),placement);
            };
            return std::array<Vector3,4>{point(s.left,base),point(s.left+lip,base+rise),
                                         point(s.right-lip,base+rise),point(s.right,base)};
        };
        const Color metal = ColorTint(paint,tint);
        auto face = [&](Vector3 a,Vector3 b,Vector3 c,Vector3 d) {
            const auto n = Vector3Normalize(Vector3CrossProduct(b-a,c-a));
            const float shade = .54f+.54f*std::max(0.f,Vector3DotProduct(n,{-.5f,.73f,-.46f}));
            rlColor4ub(metal.r*shade,metal.g*shade,metal.b*shade,metal.a);
            for (auto p : {a,b,c,d}) rlVertex3f(p.x,p.y,p.z);
        };
        auto first = section(*profile.begin());
        face(first[0],first[1],first[2],first[3]);
        for (auto row=profile.begin()+1; row!=profile.end(); ++row) {
            auto next = section(*row);
            for (int i=0; i<4; ++i) {
                const int j = (i+1)%4;
                face(first[i],next[i],next[j],first[j]);
            }
            first=next;
        }
        face(first[3],first[2],first[1],first[0]);
    }

    void sickle(const cosmox::Paint* look) const {
        // A forged blade saddle spans the two narrow hangar cross-struts.
        const auto coat=[&](int part,Color stock) {
            if (!look) return stock;
            if (look->reward==0) return GOLD;
            if (look->reward==2 && part==2) return Color{227,42,75,255};
            if (look->preset<=0 && ColorIsEqual(look->colors[part],cosmox::factoryPaint(id).colors[part]))
                return stock;
            return look->colors[part];
        };
        rail({{20,23,1},{19,25,9},{16,26,16},{15,26,24},{18,23,33},{19,21,35}},.17f,.44f,coat(0,steel));
        rail({{10,13,7},{5,12,13},{5,12,17},{7,13,24},{10,13,30}},.23f,.46f,coat(1,{126,77,47,255}));
        rail({{7,24,17},{5,29,20},{7,26,24},{11,23,27}},.11f,.36f,coat(0,{80,65,57,255}));
        rail({{8,23,19},{7,22,20.4f},{9,21,21.1f}},.48f,.16f,coat(2,brass));
        rail({{21,22,2},{20,22,4},{20,21,9}},.61f,.15f,coat(1,{177,100,56,255}));
        rail({{19,21,8},{18,21,15},{18,22,25},{19,21,30}},.6f,.19f,coat(2,brass));
        rail({{25,28,11},{24,31,16},{24,33,19},{25,29,23}},.22f,.35f,coat(1,{143,86,53,255}));
    }

    void lastLight() const {
        constexpr Color teal{52,109,119,255}, ivory{237,220,182,255};
        for (bool mirror : {false,true}) {
            // The prongs carry a tapered outboard gun support, ribbed
            // docking rails and two heavily plated aft shoulders.
            rail({{38,48,9},{23,55,15},{21,48,32},{29,48,55},{30,47,73},
                  {31,55,90},{30,62,108},{32,58,124},{42,52,133}},.17f,.56f,teal,mirror);
            rail({{40,47,10},{27,52,17},{25,44,36},{30,42,45}},.73f,.23f,ivory,mirror);
            rail({{42,45,31},{41,45,71},{47,51,85},{49,56,94},{49,58,112}},.74f,.22f,steel,mirror);
            for (float z : {42.f,50.f,58.f,66.f})
                rail({{37,46,z},{38,46,z+2}},.94f,.11f,brass,mirror);
            rail({{50,52,69},{49,52,76},{44,54,84}},.49f,.42f,teal,mirror);
            rail({{39,44,77},{38,49,87},{36,55,104},{40,55,113}},.98f,.22f,ivory,mirror);
            rail({{42,48,88},{44,50,93}},1.2f,.06f,{233,117,49,255},mirror);
        }
        rail({{76,80,94},{70,86,101},{65,91,110}},.32f,.42f,teal);
    }
};

// A raised housing with a sloping lip. The four faces catch the light
// independently as the ship turns beneath the overhead camera.
void housing(Vector3 p, float w, float d, float bevel, Color paint, Vector2 forward) {
    const float x = w*.5f, z = d*.5f;
    const Vector3 corners[]{{-x,0,-z},{-x,0,z},{x,0,z},{x,0,-z}};
    const Vector3 lid[]{{-x+bevel,bevel,-z+bevel},{-x+bevel,bevel,z-bevel},
                        {x-bevel,bevel,z-bevel},{x-bevel,bevel,-z+bevel}};
    const float nose = -.5f*(forward.x+forward.y), side = .5f*(forward.y-forward.x);
    const float light[]{-side,-nose,side,nose};
    auto vertex = [&](Vector3 v) { rlVertex3f(p.x+v.x,p.y+v.y,p.z+v.z); };
    rlBegin(RL_QUADS);
    for (int i=0; i<4; ++i) {
        const int j = (i+1)%4;
        const auto edge = ColorBrightness(paint,light[i]*.62f-.13f);
        rlColor4ub(edge.r,edge.g,edge.b,255);
        vertex(corners[i]); vertex(corners[j]); vertex(lid[j]); vertex(lid[i]);
    }
    rlColor4ub(paint.r,paint.g,paint.b,255);
    for (const auto v : lid) vertex(v);
    rlEnd();
}

// The three bomb loads on an admiral are a wing pair and an aft reserve.
// Dropping the last charge visibly empties the racks.
void charge(fusion::Point p) {
    const float y = p.y+.18f;
    DrawCube({p.x,p.y,p.z},.51f,.24f,.95f,iron);
    DrawCylinderEx({p.x,y,p.z-.46f},{p.x,y,p.z+.46f},.22f,.18f,8,{170,54,38,255});
    for (float z : {p.z-.27f,p.z+.27f})
        DrawCube({p.x,y+.15f,z},.45f,.16f,.095f,brass);
    DrawCube({p.x-.055f,y+.22f,p.z},.11f,.04f,.33f,hot);
}

void commandModule(const Enemy& ship, const fusion::Mounts& mounts, float time) {
    const bool elite = ship.tier==EnemyTier::ELITE;
    const Color trim = elite ? steel : brass;
    const auto p = mounts.deck;
    rlPushMatrix();
    rlTranslatef(p.x,p.y,p.z);
    DrawCylinder({0,-.12f,0},.42f,.48f,.29f,8,iron);
    DrawCylinder({0,.17f,0},.33f,.4f,.1f,8,trim);
    DrawCylinder({0,.27f,0},.24f,.28f,.08f,8,iron);
    DrawCylinder({0,.35f,0},.155f,.17f,.09f,8,elite ? mint : hot);
    if (!elite) {
        rlRotatef(time*95,0,1,0);
        for (float side : {-1.f,1.f}) {
            DrawCube({side*.38f,.36f,0},.32f,.16f,.11f,trim);
            DrawCube({side*.5f,.41f,0},.11f,.17f,.38f,hot);
        }
    }
    rlPopMatrix();
}

// A faceted hemisphere, hottest just above the centre. The moving bands
// use the run clock so the reactor holds its shape during a draft or pause.
void reactor(float time, float pulse, bool firing) {
    constexpr int sectors=20, rings=6;
    auto vertex = [&](int row,int column) {
        const float a = column*2*PI/sectors, pitch = row*.5f*PI/rings;
        const float r = std::sin(pitch), x = r*std::cos(a), z = r*std::sin(a);
        const float y = std::cos(pitch);
        const float turbulence = std::sin(5*a+9*r+time*4)*r;
        const float heat = std::clamp(.76f*y-.22f*(x+z)+.1f*turbulence+.09f*pulse,0.f,1.f);
        const auto base = ColorLerp({120,27,12,255},ember,std::min(1.f,2*heat));
        const auto c = ColorLerp(base,firing ? hot : Color{255,175,52,255},heat*heat);
        rlColor4ub(c.r,c.g,c.b,255);
        rlVertex3f(x*.91f,2.12f+y*.85f,z*.78f-.05f);
    };
    rlBegin(RL_QUADS);
    for (int i=0; i<rings; ++i) for (int j=0; j<sectors; ++j) {
        vertex(i,j); vertex(i,j+1); vertex(i+1,j+1); vertex(i+1,j);
    }
    rlEnd();
}

void furnace(float time, bool exposed, bool firing) {
    // The casting is split at 33% and 67% of the GLB's Z span. Its facing
    // stays fixed while the aim and the three shot origins move independently.
    if (!exposed) {
        for (float side : {-1.f,1.f}) {
            const float x = side*1.12f;
            DrawCylinder({x,3.84f,0},.39f,.5f,.55f,10,iron);
            DrawCylinder({x,4.39f,0},.33f,.37f,.06f,10,brass);
            DrawCylinder({x,4.45f,0},.27f,.27f,.03f,10,iron);
            for (float dz : {-.13f,0.f,.13f})
                housing({x,4.5f,dz},.39f,.078f,.023f,ember,{0,-1});
            for (float dx : {-.3f,.3f}) DrawCylinder({x+dx,4.46f,0},.038f,.046f,.06f,6,hot);
        }
        return;
    }
    const float pulse = .5f+.5f*std::sin(time*(firing ? 20 : 5));
    // Caps on the sliced shells, a heated seam and paired guide pistons.
    for (float sign : {-1.f,1.f}) {
        const float z = -.083f+sign*.9f;
        housing({0,2.3f,z},4.61f,.25f,.09f,iron,{0,-1});
        housing({0,2.43f,z},4.37f,.1f,.035f,brass,{0,-1});
        for (float side : {-1.f,1.f}) {
            DrawCube({side*1.58f,2.62f,z-sign*.08f},1.f,.07f,.039f,ember);
            housing({side*.67f,2.62f,z-sign*.065f},.36f,.2f,.055f,steel,{0,-1});
            housing({side*.67f,2.74f,z-sign*.15f},.21f,.15f,.03f,brass,{0,-1});
            // The segmented induction rails leave both lateral openings clear.
            for (int i=0; i<4; ++i) {
                const float a = i*.21f+.36f;
                const auto point = [&](float t, float height=2.22f) -> Vector3 {
                    return {side*1.76f*std::sin(t),height,sign*1.04f*std::cos(t)-.08f};
                };
                DrawCylinderEx(point(a),point(a+.19f),.065f,.05f,6,iron);
                DrawCylinderEx(point(a,2.27f),point(a+.13f,2.27f),.032f,.024f,6,ember);
            }
        }
    }
    // The core is always exposed during an opening. Only a live volley
    // lights its three emission ports, matching the existing warning lanes.
    reactor(time,pulse,firing);
}

void flagship(const Enemy& ship, const flight::hull::Pose& body, Matrix placement, float time) {
    const bool foundry = ship.ship.type==flight::art::furnaceId;
    const bool relay = ship.ship.type==flight::art::lastLightId;
    if (foundry) {
        furnace(time,ship.exposed(),ship.furnaceOpeningFires);
        if (!ship.exposed() || !ship.furnaceOpeningFires) return;
    }
    const bool charging = ship.telegraphTimer>0 || ship.volleyCount;
    const Color flash = relay ? mint : hot;
    const Matrix inverse = MatrixInvert(placement);
    for (int i=0; i<body.guns(); ++i) {
        const auto muzzle = body.muzzle(i);
        const auto p = Vector3Transform({muzzle.x,0,muzzle.y},inverse);
        if (foundry) {
            DrawCylinder({p.x,3.08f,p.z},.13f,.16f,.11f,10,ember);
            DrawCylinder({p.x,3.19f,p.z},.08f,.1f,.06f,10,hot);
            continue;
        }
        // The inward prongs of Last Light carry its two parallel barrels.
        // Rook Prime seats the same broadside guns on the cargo pods.
        const float y = relay ? 1.48f : 1.59f;
        const float side = p.x<0 ? -1.f : 1.f;
        if (relay) {
            const auto brace = [&](float h,float width,Color paint) {
                DrawCylinderEx({side*2.16f,1.16f+h,-2.13f},{p.x,y+h,p.z+.55f},width,width*.75f,8,paint);
            };
            brace(0,.27f,iron);
            brace(.13f,.19f,steel);
            brace(.25f,.095f,{232,213,165,255});
        }
        const auto base = Vector3{p.x,y-.19f,p.z+.73f};
        DrawCylinder(base,.33f,.39f,.29f,10,iron);
        DrawCylinder({base.x,y+.1f,base.z},.25f,.33f,.08f,10,relay ? steel : brass);
        housing({p.x,y+.2f,p.z+.64f},.44f,.53f,.095f,iron,body.forward);
        housing({p.x,y+.3f,p.z+.4f},.25f,.64f,.07f,steel,body.forward);
        DrawCube({p.x,y+.39f,p.z+.39f},.084f,.035f,.48f,charging ? flash : iron);
        housing({p.x,y+.4f,p.z+.08f},.3f,.16f,.036f,charging ? flash : brass,body.forward);
        for (float dx : {-.22f,.22f})
            DrawCylinder({p.x+dx,y+.22f,p.z+.77f},.036f,.049f,.09f,6,brass);
    }
}
} // namespace

void drawKeel(int id, Matrix placement, Color tint, const cosmox::Paint* look) {
    if (id!=7 && id!=flight::art::lastLightId) return;
    const Keel keel{id,placement,tint};
    rlBegin(RL_QUADS);
    if (id==7) keel.sickle(look);
    else keel.lastLight();
    rlEnd();
}

void drawBossFittings(const Enemy& ship, const flight::hull::Pose& body, Matrix placement, float time) {
    if (ship.tier==EnemyTier::GRUNT || (ship.tier==EnemyTier::RARE && !ship.bombs.ammo)) return;
    rlPushMatrix();
    rlMultMatrixf(MatrixToFloat(placement));
    if (ship.tier==EnemyTier::DEATH_STAR) flagship(ship,body,placement,time);
    else {
        const auto& mounts = fusion::mountsFor(ship.ship.type);
        if (ship.tier!=EnemyTier::RARE) commandModule(ship,mounts,time);
        if (ship.bombs.ammo>=1) charge(mounts.wingFor(-1));
        if (ship.bombs.ammo>=2) charge(mounts.wingFor(1));
        if (ship.bombs.ammo>=3) {
            auto aft = mounts.deck;
            aft.z-=1.15f;
            aft.y+=.13f;
            charge(aft);
        }
    }
    rlPopMatrix();
}

void drawFreighter(const Enemy& ship, const flight::hull::Pose& body, float time) {
    // The freighter has no hangar model. Build its stepped deck in the
    // original 51 by 116 hull coordinates so the cargo and exhaust line up.
    rlPushMatrix();
    rlTranslatef(body.centre.x,0,body.centre.y);
    rlRotatef(-ship.direction,0,1,0);
    rlScalef(body.across,body.scale,body.along);
    rlTranslatef(-25.5f,0,-58);
    const float flash = std::clamp(ship.hitFlashTimer/.15f,0.f,1.f);
    auto panel = [&](float x,float y,float z,float w,float d,float bevel,Color paint) {
        housing({x,y,z},w,d,bevel,ColorLerp(paint,WHITE,.67f*flash),body.forward);
    };
    constexpr Color bronze{138,83,51,255}, ochre{209,122,48,255};
    panel(25.5f,0,53,12,102,2,bronze);
    panel(25.5f,1,29,27,25,3,steel);
    panel(25.5f,4,21,16,23,3,brass);
    panel(25.5f,7,20,14,9,1.7f,iron);
    panel(25.5f,9,19,11,5,1.2f,{107,190,192,255});
    for (float x : {23.f,28.f}) DrawCube({x,10.4f,19},1.3f,.4f,5,iron);
    for (float side : {-1.f,1.f}) {
        const float x = 25.5f+side*11.5f;
        panel(x,0,65,16,76,2.5f,iron);
        panel(x,2.5f,100,12,25,2.4f,bronze);
        for (float z : {97.f,101.f,105.f,109.f}) panel(x,5,z,13,2.4f,.7f,steel);
        panel(x,5,111,9,3,.7f,hot);
        panel(x+side*7,1,38,7,14,2,bronze);
        const float blink = .5f+.5f*std::sin(time*12);
        panel(x+side*5,4,38,3.7f,6,.7f,ColorLerp(ember,hot,blink));
        for (float z : {54.f,70.5f,87.f}) {
            panel(x+side,3,z,16,16,1.1f,iron);
            panel(x+side,4.1f,z,14,14,1.7f,ochre);
            for (float dx : {-4.f,0.f,4.f})
                panel(x+side+dx,5.9f,z,1.85f,6,.54f,brass);
            for (float dz : {-4.5f,4.5f}) {
                panel(x+side,5.8f,z+dz,15,2.4f,.48f,iron);
                DrawCube({x+side,6.4f,z+dz},3.8f,.36f,2,brass);
            }
        }
    }
    panel(25.5f,3,62,8,64,1.5f,bronze);
    for (int i=0; i<11; ++i) panel(25.5f,4.6f,37+5*i,6,3,.6f,iron);
    rlPopMatrix();
}
} // namespace arcade3d
