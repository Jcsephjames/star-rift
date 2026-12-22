#include "arcadeModels.hpp"
#include "arcadeDamage.hpp"
#include "arcadeCosmox.hpp"
#include "arcadeWake.hpp"
#include "runModifiers.hpp"
#if !defined(STAR_RIFT_VITA) && !defined(STAR_RIFT_KODI_BUILD)
#include "../../tools/cosmox/renderer.hpp"
#endif
#include "arcadeBosses.hpp"
#include "arcadeFittings.hpp"
#include "enemies.hpp"
#include "flightDeck.hpp"
#include "fusionMounts.hpp"
#include "globals.hpp"
#include "raiderHunt.hpp"
#include "riftEquipment.hpp"
#include <rlgl.h>
#include <array>
#include <string>

namespace arcade3d {
Overhead::Overhead(float layer) : previous(rlGetMatrixModelview()) {
    const float height = screenHeight / previous.m5;
    const float x = (.5f*screenWidth-previous.m12)/previous.m0;
    const float z = (.5f*screenHeight-previous.m13)/previous.m5;
    BeginMode3D({{x,500.f-layer,z},{x,0,z},{0,0,-1},height,CAMERA_ORTHOGRAPHIC});
}
Overhead::~Overhead() {
    EndMode3D();
    rlSetMatrixModelview(previous);
}

namespace {
// Neutral fill preserves the GLB's painted panels in shadow. Only surfaces
// facing the sun pick up a metallic highlight as the ship rolls.
constexpr char vertex[] = R"glsl(
#ifdef GL_ES
precision highp float;
#define ATTR attribute
#define PASS varying mediump
#else
#define ATTR in
#define PASS out
#endif
ATTR vec3 vertexPosition;
ATTR vec3 vertexNormal;
ATTR vec2 vertexTexCoord;
uniform mat4 mvp, matNormal;
uniform vec4 bounds;
PASS vec3 n;
PASS vec2 uv, hull;
void main() {
    n = normalize(mat3(matNormal)*vertexNormal);
    uv = vertexTexCoord;
    hull = (vertexPosition.xz-bounds.xy)*bounds.zw;
    gl_Position = mvp*vec4(vertexPosition,1.0);
}
)glsl";
constexpr char fragment[] = R"glsl(
#ifdef GL_ES
precision mediump float;
#define PASS varying
#define SAMPLE texture2D
#define color gl_FragColor
#else
#define PASS in
#define SAMPLE texture
out vec4 color;
#endif
PASS vec3 n;
PASS vec2 uv, hull;
uniform sampler2D texture0;
uniform vec4 tint;
uniform vec4 state; // health, hit flash, hazard paint, exposed Furnace
vec4 showDamage(vec3 lit,vec2 hull);
void main() {
    if (state.w > 0.5 && abs(hull.y-0.5)<0.17) discard;
    // At flight scale a single pixel can span many painted rivets. Sample
    // within that footprint without changing the shared hangar texture.
#ifdef GL_ES
    vec3 base = SAMPLE(texture0,uv).rgb*tint.rgb;
#else
    vec2 dx = dFdx(uv)*0.21;
    vec2 dy = dFdy(uv)*0.21;
    vec3 base = (SAMPLE(texture0,uv-dx-dy).rgb+SAMPLE(texture0,uv+dx-dy).rgb+
                 SAMPLE(texture0,uv-dx+dy).rgb+SAMPLE(texture0,uv+dx+dy).rgb)*0.25*tint.rgb;
#endif
    if (state.z>0.5 && hull.y>=0.34 && hull.y<0.94) {
        float band = step(0.44,hull.y)-step(0.72,hull.y)+step(0.81,hull.y);
        base = mix(base,mix(vec3(0.09,0.08,0.065),vec3(1,0.78,0.18),band),0.77);
    }
    vec3 normal = normalize(n);
    vec3 sun = normalize(vec3(-0.58,0.83,-0.52));
    vec3 eye = vec3(0,1,0);
    float key = max(dot(normal,sun),0.0);
    vec3 reflection = reflect(-eye,normal);
    float glint = pow(max(dot(reflection,sun),0.0),23.0);
    vec3 lit = base*(vec3(0.60)+key*vec3(0.70,0.67,0.62));
    lit += vec3(1.0,0.94,0.85)*glint*0.36;
    color = showDamage(lit,hull);
}
)glsl";

// Keep the same hull damage for custom paint and the rest of the fleet.
constexpr char damage[] = R"glsl(
uniform float clockPulse;
vec4 hullDamage(vec2 hull, float health, float pulse);
vec4 showDamage(vec3 lit,vec2 hull) {
    vec4 exposed = hullDamage(hull,state.x,clockPulse);
    lit = mix(lit,exposed.rgb,exposed.a);
    return vec4(mix(lit,vec3(1.0,0.90,0.78),state.y*0.8),tint.a);
}
)glsl";

struct Paint {
    Shader shader{};
    int bounds, tint, state, pulse;

    void attach(Shader value) {
        shader=value;
        bounds=GetShaderLocation(shader,"bounds");
        tint=GetShaderLocation(shader,"tint");
        state=GetShaderLocation(shader,"state");
        pulse=GetShaderLocation(shader,"clockPulse");
    }
} paint;

struct Hull {
    int id = -1;
    const Model* model = nullptr;
    Fit fit;
    Fit opened;
    Vector4 bounds{}; // minimum X/Z and reciprocal width/length
};
std::array<Hull,std::size(flight::hull::modern)> hulls;

#if !defined(STAR_RIFT_VITA) && !defined(STAR_RIFT_KODI_BUILD)
struct PilotCoating {
    cosmox::CoatedHull coating;
    Paint material{};
    bool failed=false;

    bool bind(const Hull& hull,const cosmox::Paint& look,const Matrix& m) {
        if (failed) return false;
        if (!material.shader.id || hull.id!=coating.shipId) {
            const std::string output=std::string(R"glsl(
uniform vec4 bounds, tint, state;
vec4 showDamage(vec3 lit,vec2 hull);
void main() {
    vec2 hull = (position.xz-bounds.xy)*bounds.zw;
    outputColor = showDamage(paintedSurface()*tint.rgb,hull);
}
)glsl")+damage+arcadeDamage::layer;
            if (!coating.prepare(hull.id,*hull.model,output.c_str())) {
                failed=true;
                TraceLog(LOG_WARNING,"CosmoX combat shader unavailable. Using standard hull lighting.");
                return false;
            }
            material.attach(coating.shader);
        }
        // The orthographic camera looks straight down at every wrap copy.
        coating.apply(look,currentRun.time,{m.m12,10000.f,m.m14});
        return true;
    }
} pilot;
#endif

bool available(int id) {
    return enabled() && id>=0 && id<int(hulls.size()) && hulls[id].model;
}

void drawHull(const Hull& hull, Matrix placement, Color tint, float health, float flash,
              bool hazard=false, bool exposed=false, const cosmox::Paint* look=nullptr) {
#if !defined(STAR_RIFT_VITA) && !defined(STAR_RIFT_KODI_BUILD)
    const auto& pass=look && pilot.bind(hull,*look,placement) ? pilot.material : paint;
#else
    const auto& pass=paint;
#endif
    // Limited GL implementations retain a tinted hull even without GLSL 330.
    const auto fittingTint=tint;
    if (look && &pass==&paint) {
        tint=fallbackTint(hull.id,*look,tint);
        hazard=look->preset==3;
    }
    const Vector4 state{health,std::clamp(flash/.15f,0.f,1.f),float(hazard),float(exposed)};
    const auto colour=ColorNormalize(tint);
    const float pulse=std::sin(currentRun.time*33.f);
    SetShaderValue(pass.shader,pass.bounds,&hull.bounds,SHADER_UNIFORM_VEC4);
    SetShaderValue(pass.shader,pass.tint,&colour,SHADER_UNIFORM_VEC4);
    SetShaderValue(pass.shader,pass.state,&state,SHADER_UNIFORM_VEC4);
    SetShaderValue(pass.shader,pass.pulse,&pulse,SHADER_UNIFORM_FLOAT);
    const Model& model=*hull.model;
    const auto transform=MatrixMultiply(model.transform,placement);
    for (int i=0; i<model.meshCount; ++i) {
        auto material=model.materials[model.meshMaterial[i]];
        material.shader=pass.shader;
        DrawMesh(model.meshes[i],material,transform);
    }
    drawKeel(hull.id,placement,fittingTint,look);
}

// Project each GLB nozzle onto the arena. The projection collapses when
// the ship points directly up during a reversal, leaving only the old gas.
void jets(int id, Matrix placement, float thrust, Color color, float opacity=1) {
    const Vector2 rear{placement.m8,placement.m10};
    const float scale=Vector2Length(rear);
    if (scale<.01f) return;
    for (int i=0;i<outletCount(id);++i) {
        const auto p=Vector3Transform(outlet(id,i),placement);
        const Vector2 start{p.x,p.z};
        const float flicker=.055f*std::sin(currentRun.time*47+i*2);
        const auto tip=start+rear*(.48f+thrust*thrust*1.92f+flicker);
        drawJet(start,tip,scale*(.32f+.26f*thrust),color,opacity*(.48f+.5f*thrust));
    }
}
} // namespace

bool recordTrail(int id,const flight::hull::Pose& body,Attitude& a,float dt,
                 bool wraps,const flight::Roll& roll,bool flip) {
    if (!available(id)) {
        if (a.trail.bells) a.trail={};
        return false;
    }
    const auto m=hulls[id].fit.placement(body,a,roll);
    a.trail.update(dt,id,body,m,a.thrust,roll,flip,wraps);
    return true;
}

bool enabled() {
    return ArcadeModelsEnabled() && paint.shader.id && !campaign::raiderHuntActive();
}

void prepare(FlightDeck& deck) {
    if (!ArcadeModelsEnabled() || paint.shader.id) return;
    const bool es = rlGetVersion()==RL_OPENGL_ES_20 || rlGetVersion()==RL_OPENGL_ES_30;
    const std::string version=es ? "#version 100\n" : "#version 330\n";
    auto shader=LoadShaderFromMemory((version+vertex).c_str(),(version+fragment+damage+arcadeDamage::layer).c_str());
    if (!shader.id || shader.id==rlGetShaderIdDefault()) {
        // Raylib may return the default program with a new locations array.
        if (shader.locs && shader.locs!=rlGetShaderLocsDefault()) MemFree(shader.locs);
        arcadeModels=false;
        TraceLog(LOG_WARNING,"Arcade lighting unavailable. Using Modern sprites.");
        return;
    }
    paint.attach(shader);
    for (int id=0;id<int(hulls.size());++id) {
        const auto& model=deck.GetCombatHull(id);
        if (!model.meshCount || !IsModelValid(model)) continue;
        const auto box=GetModelBoundingBox(model);
        const auto span=Vector3Subtract(box.max,box.min);
        if (span.x<=0 || span.z<=0) continue;
        auto& hull=hulls[id];
        hull.id=id;
        hull.model=&model;
        hull.fit=Fit(box,flight::hull::layout(id).sprite);
        if (id==flight::art::furnaceId)
            hull.opened=Fit(box,flight::art::furnaceOpen);
        hull.bounds={box.min.x,box.min.z,1.f/span.x,1.f/span.z};
    }
}

void unload() {
#if !defined(STAR_RIFT_VITA) && !defined(STAR_RIFT_KODI_BUILD)
    pilot.coating.unloadShader();
    pilot={};
#endif
    if (paint.shader.id) UnloadShader(paint.shader);
    paint={};
    hulls={};
    resetDebris();
}

Vector3 mountPoint(int id, Vector2 point, float glbY) {
    if (id<0 || id>=int(hulls.size()) || !hulls[id].model) return {0,glbY,0};
    const auto& fit=hulls[id].fit;
    const auto& art=flight::hull::layout(id).sprite;
    return {fit.pivot.x+(point.x-art.width*.5f)/fit.units.x,glbY,
            fit.pivot.z+(point.y-art.height*.5f)/fit.units.z};
}

bool drawPlayer(const flight::hull::Pose& body, const Attitude& a,
                const flight::Roll& roll, Color tint, bool hazard) {
    const int id=player.ship.type;
    if (!available(id)) return false;
    const auto& hull=hulls[id];
    const auto m=hull.fit.placement(body,a,roll);
    const Color stock=player.ship.allegiance==ShipAllegiance::EMPIRE ?
        Color{255,163,73,255} : Color{90,225,255,255};
    const auto* look=runMods.campaignHull ? nullptr : arcadeCosmox::equipped(id);
    const Color exhaust=look ? look->colors[4] :
        riftGear::level(riftGear::Kind::Flame) ? Color{255,128,48,255} : stock;
    if (player.life>0) {
        const int style=look ? look->trail : -1;
        const Color trail=look && style ? look->trailColor : exhaust;
        BeginBlendMode(BLEND_ADDITIVE);
        a.trail.draw(body.centre,trail,style,tint.a/255.f,currentRun.time,true);
        EndBlendMode();
        if (look) drawFlightWake(id,m,*look,a.thrust,tint.a/255.f,currentRun.time,!a.trail.bells);
        else jets(id,m,a.thrust,exhaust,tint.a/255.f);
    }
    const Overhead camera(210); // Keep the pilot visible above a passing station.
    drawHull(hull,m,tint,player.life/std::max(1.f,player.maxHealth),0,hazard && !look,false,look);
    drawFittings(id,m,&riftGear::rack,currentRun.time,a.thrust,a.recoil,tint,exhaust,look);
    return true;
}

bool drawEnemy(const Enemy& enemy, const flight::hull::Pose& body) {
    if (enemy.cargo && enabled()) {
        const Overhead camera;
        drawFreighter(enemy,body,currentRun.time);
        return true;
    }
    const int id=enemy.ship.type;
    if (!available(id)) return false;
    const bool station=enemy.tier==EnemyTier::DEATH_STAR;
    const auto& hull=hulls[id];
    const auto& a=enemy.attitude;
    const auto m=(enemy.exposed() ? hull.opened : hull.fit).placement(body,a.bank,a.pitch);
    constexpr Color exhaust{255,163,73,255};
    if (!station) {
        a.trail.draw(body.centre,exhaust,-1,1,currentRun.time,false);
        jets(id,m,a.thrust,exhaust);
    }
    const Overhead camera(station ? -170 : 0);
    drawHull(hull,m,WHITE,enemy.health/std::max(1.f,enemy.maxHealth),
             enemy.hitFlashTimer,false,enemy.exposed());
    if (!station) drawFittings(id,m,nullptr,currentRun.time,a.thrust,a.recoil,WHITE,exhaust);
    drawBossFittings(enemy,body,m,currentRun.time);
    return true;
}

bool drawEscort(int id, const flight::hull::Pose& body, const Attitude& a,
                float health, float flash, Color tint) {
    if (!available(id)) return false;
    const auto& hull=hulls[id];
    const auto m=hull.fit.placement(body,a.bank,a.pitch);
    constexpr Color exhaust{101,255,215,255};
    a.trail.draw(body.centre,exhaust,-1,1,currentRun.time,false);
    jets(id,m,a.thrust,exhaust);
    const Overhead camera(90);
    drawHull(hull,m,tint,health,flash);
    drawFittings(id,m,nullptr,currentRun.time,a.thrust,a.recoil,tint,exhaust);
    return true;
}

namespace {
// Split the original triangle paint into twelve rigid sections. Pieces are
// cosmetic only. The same deterministic flight works for a replay or pause.
struct Breakup {
    int id = -1;
    Vector2 centre, forward, drift;
    float scale, age;
};
std::array<Breakup,12> debris;
constexpr float debrisLife=.72f;

void pieces(const Hull& hull, Matrix placement, float age, float alpha, bool wreck=false) {
    std::array<Matrix,12> parts;
    const auto b=hull.bounds;
    const float motion=wreck ? .065f+.028f*age : .37f*(1-std::exp(-5*age))+.55f*age;
    for (int i=0; i<12; ++i) {
        const float x=(i%3-1)/3.f, z=(i/3-1.5f)/4.f;
        const float speed=motion*(1.2f+.17f*((i*7)%11));
        const float spin=motion*(i%2 ? 1 : -1)*(1.1f+i%5);
        const float px=b.x+(x+.5f)/b.z, pz=b.y+(z+.5f)/b.w, py=hull.fit.pivot.y;
        auto m=MatrixTranslate(-px,-py,-pz);
        m=MatrixMultiply(m,MatrixRotateZ(spin));
        m=MatrixMultiply(m,MatrixRotateY(spin*.78f));
        m=MatrixMultiply(m,MatrixTranslate(px+x*speed/b.z,py,pz+z*speed/b.w));
        parts[i]=MatrixMultiply(m,placement);
    }
    const auto& model=*hull.model;
    const float heat=std::exp(-age*3);
    for (int j=0; j<model.meshCount; ++j) {
        const auto& mesh=model.meshes[j];
        const auto& mat=model.materials[model.meshMaterial[j]];
        if (!mesh.vertices || !mesh.texcoords) continue;
        rlBegin(RL_TRIANGLES);
        // Changing primitive mode resets rlgl to its white texture.
        rlSetTexture(mat.maps[MATERIAL_MAP_ALBEDO].texture.id);
        for (int t=0;t<mesh.triangleCount;++t) {
            int index[3];
            Vector3 points[3];
            Vector3 centre{};
            for (int k=0;k<3;++k) {
                const int i=index[k]=mesh.indices ? mesh.indices[3*t+k] : 3*t+k;
                auto v=mesh.vertices+3*i;
                points[k]={v[0],v[1],v[2]};
                centre=Vector3Add(centre,points[k]);
            }
            const int x=std::clamp(int((centre.x-3*b.x)*b.z),0,2);
            const int z=std::clamp(int((centre.z/3-b.y)*b.w*4),0,3);
            const auto& transform=parts[z*3+x];
            for (auto& point:points) point=Vector3Transform(point,transform);
            const auto normal=Vector3CrossProduct(points[1]-points[0],points[2]-points[0]);
            if (normal.y<=0) continue;
            const float key=std::max(0.f,Vector3DotProduct(Vector3Normalize(normal),{-.51f,.73f,-.46f}));
            rlColor4ub(152+100*key,117+113*key-55*heat,104+140*key-72*heat,255*alpha);
            for (int k=0;k<3;++k) {
                const auto uv=mesh.texcoords+2*index[k];
                rlTexCoord2f(uv[0],uv[1]);
                rlVertex3f(points[k].x,points[k].y,points[k].z);
            }
        }
        rlEnd();
        rlSetTexture(0);
    }
}
} // namespace

void breakApart(int id, const flight::hull::Pose& body, Vector2 velocity) {
    if (!available(id)) return;
    // Replace the oldest effect first during a large blast.
    auto& slot=*std::max_element(debris.begin(),debris.end(),[](auto& a,auto& b) {
        return (a.id<0 ? debrisLife : a.age) < (b.id<0 ? debrisLife : b.age);
    });
    slot={id,body.centre,body.forward,Vector2Scale(velocity,.24f),body.scale,0};
}

void resetDebris() { debris={}; }
void updateDebris(float dt) {
    for (auto& d:debris) if (d.id>=0 && (d.age+=dt)>=debrisLife) d.id=-1;
}

void drawDebris() {
    if (!enabled()) return;
    for (const auto& d:debris) if (d.id>=0) {
        const auto& hull=hulls[d.id];
        const auto centre=Vector2Add(d.centre,Vector2Scale(d.drift,d.age));
        const flight::hull::Pose pose{flight::hull::layout(d.id),d.scale,centre,d.forward};
        const Overhead camera(-50);
        pieces(hull,hull.fit.placement(pose,0,0),d.age,std::min(1.f,(debrisLife-d.age)*3.f));
    }
}

bool drawWreck(int id, const flight::hull::Pose& body, float age, float alpha) {
    if (!available(id)) return false;
    const Overhead camera(-50);
    const auto& hull=hulls[id];
    pieces(hull,hull.fit.placement(body,.26f*std::sin(age*3),0),age,alpha,true);
    return true;
}

bool drawFinale(int id, Vector2 centre, float size, float angle, float age, float fade, bool exposed) {
    if (!available(id)) return false;
    const auto& hull=hulls[id];
    const auto& model=flight::hull::layout(id,ShipStyle::Modern,exposed);
    const flight::hull::Pose body{model,size/model.sprite.width,centre,flight::forward(angle)};
    const auto m=(exposed ? hull.opened : hull.fit).placement(body,0,0);
    const Overhead camera;
    if (age<0) {
        Enemy station{};
        station.ship.type=id;
        station.tier=EnemyTier::DEATH_STAR;
        station.telegraphTimer=exposed ? .1f : 0.f;
        drawHull(hull,m,WHITE,.27f,0,false,exposed);
        drawBossFittings(station,body,m,currentRun.time+age);
    } else pieces(hull,m,age,fade);
    return true;
}
} // namespace arcade3d
