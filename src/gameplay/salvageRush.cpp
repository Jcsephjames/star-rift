#include "salvageRush.hpp"
#include "enemies.hpp"
#include "engineExhaust.hpp"
#include "globals.hpp"
#include "playtestLog.hpp"
#include "riftCombat.hpp"
#include "shipCollision.hpp"
#include "waveEvents.hpp"
#include <raymath.h>

namespace salvageRush {
namespace {
// Opaque runs in foundry-escort.png, rotated nose-up for the combat transform.
// The six containers sit entirely inside the original silhouette.
constexpr flight::art::Block blocks[] = {
    {2,31,1,14}, {3,30,1,16}, {4,29,1,18}, {5,28,1,20}, {6,27,1,57},
    {7,27,1,60}, {8,27,1,84}, {9,27,1,85}, {9,19,1,6}, {10,27,1,86},
    {10,18,1,8}, {11,17,1,96}, {12,16,7,97}, {19,16,1,96}, {20,17,1,94},
    {20,5,1,5}, {21,4,1,99}, {22,3,1,99}, {23,2,1,99}, {24,2,1,98},
    {25,2,1,97}, {26,2,1,98}, {27,2,1,99}, {28,3,1,99}, {29,4,1,99},
    {30,17,1,94}, {30,5,1,5}, {31,16,1,96}, {32,16,7,97}, {39,17,1,96},
    {40,27,1,86}, {40,18,1,8}, {41,27,1,85}, {41,19,1,6}, {42,27,1,84},
    {43,27,1,60}, {44,27,1,57}, {45,28,1,20}, {46,29,1,18}, {47,30,1,16},
    {48,31,1,14}
};
constexpr flight::art::Hull hull{51,116,blocks,std::size(blocks)};
constexpr float length = 147.f;
constexpr flight::hull::Layout freighter{hull,{},0,length/hull.height};
Texture2D texture{};

constexpr float speed = gameWidth / 5.2f;
constexpr float stagger = 1.5f;
struct Crossing {
    float lane, delay;
};
Crossing convoy[2]{};
bool fromLeft = false;
float elapsed = 0;

void container(Image& image, int x, int y) {
    auto paint = [&](int dx, int dy, int w, int h, unsigned rgb) {
        ImageDrawRectangle(&image,x+dx,y+dy,w,h,GetColor((rgb<<8)|255));
    };
    paint(-1,-1,21,19,0x241c23);
    paint(0,0,19,17,0x874a26);
    paint(1,1,17,13,0xd48836);
    paint(2,2,15,2,0xffd171);
    paint(1,12,17,2,0xb96928);
    paint(1,15,17,1,0x432927);
    for (int dx : {3,13}) {
        paint(dx,0,3,16,0x463337);
        paint(dx,0,1,15,0x664a3e);
        paint(dx,0,2,2,0xd0a66e);
    }
}
}

void load() {
    if (texture.id) return;
    auto image = LoadImage("texture/backgrounds/foundry-escort.png");
    if (!image.data) return;
    ImageResizeNN(&image,int(length),65);
    for (int i=0; i<3; ++i)
        for (int y : {12,36}) container(image,26+21*i,y);
    ImageRotateCCW(&image);
    texture = LoadTextureFromImage(image);
    UnloadImage(image);
}

void unload() {
    if (texture.id) UnloadTexture(texture);
    texture = {};
}

flight::hull::Pose pose(const Enemy& ship) {
    return {freighter,ship.position,flight::forward(ship.direction)};
}

void begin() {
    // Only launches belong to the wave. An airborne freighter keeps its
    // own heading and cargo until it is destroyed or clears the far edge.
    elapsed = 0;
    for (auto& route : convoy) route.delay = -1;
    if (GetWaveEvent()!=WaveEvent::SalvageRush) return;
    fromLeft = GetRandomValue(0,1);
    convoy[0] = {gameHeight*GetRandomValue(22,32)*.01f,rift::spawnWarning};
    convoy[1] = {gameHeight*GetRandomValue(58,70)*.01f,rift::spawnWarning+stagger};
    if (GetRandomValue(0,1)) std::swap(convoy[0].lane,convoy[1].lane);
}

void update(float dt) {
    if (GetWaveEvent()!=WaveEvent::SalvageRush || dt<=0) return;
    elapsed += dt;
    for (auto& route : convoy) {
        if (route.delay<0 || elapsed<route.delay) continue;
        const float pitch = route.lane < gameHeight*.5f ? 2.5f : -2.5f;
        const float heading = fromLeft ? 90.f+pitch : 270.f-pitch;
        const auto axis = flight::forward(heading);
        const auto velocity = Vector2Scale(axis,speed);
        const auto bounds = flight::hull::bounds({freighter,{},axis});
        const float outside = bounds.reach({1,0}) + flight::maxHitShake + 1.f;
        // EnemyUpdateLoop flies new ships in this same tick. Back up by that
        // step so even a long launch frame leaves the entire hull off screen.
        const Vector2 edge{fromLeft ? -outside : gameWidth+outside,route.lane};
        const auto start = Vector2Subtract(edge,Vector2Scale(velocity,dt));
        Ship cargo{};
        cargo.name = "Freighter";
        cargo.texture = texture;
        cargo.speed = speed;
        cargo.hasLasers = false;
        auto* ship = spawn(cargo,start,heading,50.f);
        if (!ship) continue;
        ship->cargo = true;
        ship->radius = pose(*ship).radius();
        ship->velocity = velocity;
        route.delay = -1;
    }
}

void fly(Enemy& ship, float dt) {
    const auto previous = ship.position;
    const auto axis = flight::forward(ship.direction);
    flight::advance(ship.position,Vector2Scale(axis,ship.ship.speed),dt);
    ship.finishStep(dt,ship.position,previous,ship.direction);
    if (ship.position.x>=0 && ship.position.x<=gameWidth) ship.enteringScreen = false;
    if (axis.x>0 ? ship.position.x>=gameWidth+ship.radius : ship.position.x<=-ship.radius) {
        ship.active = false;
        LogPlaytestEvent("escape","cargo",ship.ship.name.c_str());
        return;
    }
    if (dt<=0) return;
    const auto body = pose(ship);
    for (float x : {14.f,37.f})
        EmitEngineExhaust({body.world(x,104),axis,1.7f,.95f,1.2f,0,false,false,1,true});
}

void drawWarning(flight::View view) {
    if (GetWaveEvent()!=WaveEvent::SalvageRush) return;
    if (view.zoom<=1) view = flight::arena;
    const float x = view.origin.x + (fromLeft ? 0 : view.width());
    for (const auto& route : convoy) {
        const float remaining = route.delay-elapsed;
        if (remaining<0 || remaining>rift::spawnWarning) continue;
        const float y = std::clamp(route.lane,view.origin.y+60,view.origin.y+view.height()-60);
        DrawSpawnPortal(x,y,fromLeft,1-remaining/rift::spawnWarning,.8f+.2f*std::sin(elapsed*7));
    }
}

void drawThrusters(const Enemy& ship) {
    const auto body = pose(ship);
    const float time = currentRun.time;
    for (float x : {14.f,37.f}) {
        const auto nozzle = body.world(x,112);
        const float flame = 39.f+4.f*std::sin(time*56+x)+2.f*std::cos(time*89);
        auto jet = [&](float distance, float width, Color color) {
            DrawLineEx(nozzle,Vector2Subtract(nozzle,Vector2Scale(body.forward,distance)),width,color);
        };
        jet(flame*1.5f,14,{255,112,29,42});
        jet(flame,9,{255,149,49,195});
        jet(flame*.62f,5,{255,236,163,245});
    }
}

void draw(const Enemy& ship) {
    const auto body = pose(ship);
    const float time = currentRun.time;
    DrawFlightShip(texture,body,ship.direction,ship.hitFlashTimer);
    for (float x : {9.f,42.f}) {
        const auto lamp = body.world(x,38);
        DrawCircleV(lamp,7,Fade(ORANGE,.23f+.15f*std::sin(time*12)));
        DrawRectanglePro({lamp.x,lamp.y,4,6},{2,3},ship.direction,{255,209,113,255});
    }
}
}
