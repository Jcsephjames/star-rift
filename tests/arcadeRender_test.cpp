// Exercise the real Flight Deck assets and shader on a private render target.
#include "arcadeModels.hpp"
#include "arcadeCosmox.hpp"
#include "laserManager.hpp"
#include "runModifiers.hpp"
#include "arcadePickups.hpp"
#include "arenaHull.hpp"
#include "bombs.hpp"
#include "enemies.hpp"
#include "flightDeck.hpp"
#include "globals.hpp"
#include "metaProgression.hpp"
#include "pickups.hpp"
#include "riftDrones.hpp"
#include "riftEquipment.hpp"
#include "scrap.hpp"
#include "textures.hpp"
#include <cassert>
#include <cstdio>

static void paintedPilot(RenderTexture2D target) {
    auto& fleet=arcadeCosmox::profile;
    arcade3d::Attitude motion;
    player.position={510,280};
    // Freeze the simulation while changing just one visual channel at a time.
    const auto render=[&](bool bolts=false,bool enemy=false) {
        BeginDrawing();
        BeginTextureMode(target);
        ClearBackground(BLANK);
        BeginMode2D({{510,280},player.position,0,3.f});
        if (bolts) {
            activeLasers.clear();
            activeLasers.emplace_back(player.position,Vector2{0,-1},300,Vector2{6,19},1,500,enemy);
            DrawLasers(flight::arena);
            activeLasers.clear();
        } else assert(arcade3d::drawPlayer(player.pose(),motion,{},WHITE,false));
        EndMode2D();
        EndTextureMode();
        EndDrawing();
        auto image=LoadImageFromTexture(target.texture);
        assert(IsImageValid(image));
        // Compare the same frame on this GPU, without a machine-specific golden image.
        ImageFlipVertical(&image);
        unsigned fingerprint=0;
        for (int y=150;y<635;++y) for (int x=385;x<635;++x)
            fingerprint=fingerprint*31+unsigned(ColorToInt(GetImageColor(image,x,y)));
        UnloadImage(image);
        return fingerprint;
    };
    const auto stock=render(),stockBolt=render(true),enemyBolt=render(true,true);
    assert(fleet.store(0,0,"Demo",cosmox::presets[6].paint));
    auto& design=fleet.designs[0].paint;
    design.colors[5]=MAGENTA;
    assert(render(true)!=stockBolt && render(true,true)==enemyBolt);
    runMods.campaignHull=100;
    assert(render()==stock && render(true)==stockBolt);
    runMods.campaignHull=0;
    const auto coated=render();
    assert(coated!=stock);
    design.colors[3]=RED;
    assert(render()!=coated); // Requires the material shader, not just a hull tint.
    auto distinct=[&](int& style,int count) {
        std::vector<unsigned> frames;
        for (int i=0;i<count;++i) {
            style=i;
            const auto frame=render();
            assert(std::find(frames.begin(),frames.end(),frame)==frames.end());
            frames.push_back(frame);
        }
        style=0;
    };
    distinct(design.exhaust,cosmox::exhaustCount);
    distinct(design.trail,cosmox::trailCount);
    // An equipped design must also work once the preview is replaced by
    // samples of the actual moving engine outlets.
    for (int step=24;step>=0;--step) {
        auto body=player.pose();
        body.centre.y+=3.f*step;
        assert(arcade3d::recordTrail(0,body,motion,1.f/60,true));
    }
    distinct(design.trail,cosmox::trailCount);
    design.trail=1;
    const auto ribbons=render();
    design.trailColor=RED;
    assert(render()!=ribbons);
    motion={};
    assert(fleet.erase(0,0) && render()==stock);
}

int main() {
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(960,540,"Rift Arcade renderer check");
    assert(IsWindowReady());
    auto target=LoadRenderTexture(screenWidth,screenHeight);
    assert(IsRenderTextureValid(target));
    debugging=false;
    LoadAllTextures();
    InitShips();
    InitMetaProgression();
    FlightDeck deck;
    player.SetStarshipType(0);
    player.InitPlayer();
    arcadeModels=true;
    arcade3d::prepare(deck);
    assert(ArcadeModelsEnabled());

    BeginDrawing();
    BeginTextureMode(target);
    ClearBackground(BLANK);
    // Use a non-trivial zoom and offset. All subsequent draws, including
    // ordinary HUD primitives, must retain the caller's 2D camera.
    const Camera2D camera{{130,80},{25,10},0,1.2f};
    BeginMode2D(camera);
    Vector2 centres[std::size(flight::hull::modern)];
    for (int i=0;i<int(std::size(centres));++i) {
        Enemy enemy{};
        enemy.ship=i==flight::art::furnaceId ? DeathStarShip :
                   i==flight::art::lastLightId ? LastLightShip : *GetShipForType(i);
        assert(enemy.ship.type==i);
        enemy.tier=i<MAX_SHIPS ? EnemyTier::GRUNT : EnemyTier::DEATH_STAR;
        enemy.position={120.f+(i%4)*360,96.f+(i/4)*192};
        centres[i]=GetWorldToScreen2D(enemy.position,camera);
        enemy.health=enemy.maxHealth=100;
        assert(arcade3d::drawEnemy(enemy,enemy.pose()));
    }
    DrawCircleV(camera.target,4,MAGENTA);
    EndMode2D();
    player.position={1,1};
    player.Draw(gameWidth,gameHeight);
    EndTextureMode();
    EndDrawing();
    auto image=LoadImageFromTexture(target.texture);
    assert(IsImageValid(image));
    ImageFlipVertical(&image);
    auto visible=[&](int x,int y,int extent) {
        int count=0;
        for (int j=y;j<y+extent;++j) for (int i=x;i<x+extent;++i)
            if (GetImageColor(image,i,j).a>100) ++count;
        return count;
    };
    for (auto p:centres) assert(visible(int(p.x)-40,int(p.y)-40,80)>150);
    assert(ColorIsEqual(GetImageColor(image,130,80),MAGENTA));
    for (int x:{0,screenWidth-36}) for (int y:{0,screenHeight-36})
        assert(visible(x,y,36)>40);
    UnloadImage(image);
    paintedPilot(target);

    // A bomber kill can award all three drops at one point. A full bay
    // still needs the refill drawn, but the collector must ignore it.
    const Vector2 loot{830,330};
    riftGear::reset(false);
    InitBombs();
    AddBombCapacity(1);
    InitPickups();
    InitScrapPickups();
    SpawnBomberPickup(*GetShipForType(3),loot);
    SpawnHealthPickup(loot,10,{});
    SpawnScrapPickup(loot,20,{},"ship","test");
    assert(!NearestBombRefill(loot) && Vector2Equals(*NearestBombDrop(loot),loot));
    const auto scrap=arcade3d::dropCentre(loot,arena::Pickup::Scrap);
    const auto repair=arcade3d::dropCentre(loot,arena::Pickup::Repair);
    const auto refill=arcade3d::dropCentre(loot,arena::Pickup::Bomb);
    assert(Vector2Distance(scrap,repair)>22 && Vector2Distance(scrap,refill)>22);
    assert(Vector2Distance(repair,refill)>22);
    // A pair drifting in opposite directions must not cross over visually.
    const Vector2 left{420,310},right{432,310};
    SpawnHealthPickup(left,5,{-10,0});
    SpawnScrapPickup(right,5,{10,0},"ship","test");
    assert(arcade3d::dropCentre(left,arena::Pickup::Repair).x<left.x);
    assert(arcade3d::dropCentre(right,arena::Pickup::Scrap).x>right.x);
    SpawnHealthPickup({gameWidth+1,gameHeight+1},50,{});
    player.position={480,700};
    riftGear::reset(true);
    assert(riftGear::equip(riftGear::Kind::Repair,4));
    riftGear::flashRepairDrones();
    const float health=player.life;
    BeginDrawing();
    BeginTextureMode(target);
    ClearBackground(BLANK);
    DrawPickups();
    DrawScrapPickups();
    DrawBombs(flight::arena);
    riftGear::drawDrones();
    EndTextureMode();
    EndDrawing();
    image=LoadImageFromTexture(target.texture);
    ImageFlipVertical(&image);
    for (auto p:{scrap,repair,refill}) assert(visible(int(p.x)-8,int(p.y)-8,16)>65);
    for (int x:{0,screenWidth-20}) for (int y:{0,screenHeight-20})
        assert(visible(x,y,20)>8);
    for (int x:{425,505}) for (int y:{645,725}) assert(visible(x,y,30)>35);
    assert(player.life==health && GetBombAmmo()==1);
    assert(Vector2Equals(NearestScrapPickup(loot,1)->position,loot));
    assert(Vector2Equals(NearestRepairPickup(loot,1)->position,loot));
    UnloadImage(image);

    // Use the handheld render resolution and camera zoom on the host. Fill
    // the entire pickup pool so we also exercise rlgl's batch boundaries.
    auto small=LoadRenderTexture(screenWidth/2,screenHeight/2);
    assert(IsRenderTextureValid(small));
    InitScrapPickups();
    InitPickups();
    InitBombs();
    constexpr int amounts[]={5,11,23,60};
    Vector2 grid[MAX_SCRAP_PICKUPS];
    for (int i=0;i<MAX_SCRAP_PICKUPS;++i) {
        grid[i]={100.f+200*(i%8),55.f+110*(i/8)};
        SpawnScrapPickup(grid[i],amounts[i%4],{},"ship","test");
    }
    BeginDrawing();
    BeginTextureMode(small);
    ClearBackground(BLANK);
    BeginMode2D({{}, {}, 0, 1.2f});
    DrawScrapPickups();
    EndMode2D();
    EndTextureMode();
    EndDrawing();
    image=LoadImageFromTexture(small.texture);
    ImageFlipVertical(&image);
    for (auto p:grid) assert(visible(int(p.x*.6f)-9,int(p.y*.6f)-9,18)>20);
    UnloadImage(image);
    UnloadRenderTexture(small);
    arcadeModels=false;
    assert(!arcade3d::drawPlayer(player.pose(),{},{},WHITE,false));
    arcade3d::unload();
    deck.Unload();
    UnloadAllTextures();
    UnloadRenderTexture(target);
    CloseWindow();
    std::puts("Rendered the fleet, seam copies, overlapping drops, repair drones and a full scrap field");
}
