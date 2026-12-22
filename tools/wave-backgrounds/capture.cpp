// Offline preview only. Link this in place of main.cpp, enemies.cpp and
// background.cpp so the live game and its saves stay independent of the shoot.
#include "enemies.cpp"
#include "arcadeText.hpp"
#include "game.hpp"
#include "playtestLog.hpp"
#include "riftEquipment.hpp"
#include "scenes.hpp"
#include "shipSelection.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>

namespace {
int tick=-240;
scenes::Scene scene;

// Start from identical positions, then let the real flight model, enemy AI,
// collisions, weapons and HUD run for eight seconds.
void stageFight() {
    player.position={540,704};
    player.direction=62;
    player.velocity={};
    for (auto& e:enemies) e.active=false;
    for (auto& rock:asteroids) rock.active=false;
    AddAsteroidAt({361,275},{42,39},LARGE,13);
    AddAsteroidAt({1375,775},{-51,8},MEDIUM,-22);
    AddAsteroidAt({1566,520},{-8,-35},LARGE,7);
    AddAsteroidAt({1110,250},{-20,18},SMALL,50);
    auto fighter=[](Vector2 p,float dir,EnemyPlaystyle ai) {
        int k=SpawnEnemyAt(GetGruntSpawnChoice(),ai,p,dir,1);
        if (k>=0) enemies[k].enteringScreen=false;
    };
    fighter({1310,302},242,EnemyPlaystyle::PURSUE);
    fighter({1580,932},282,EnemyPlaystyle::FIRING_RUN);
    fighter({108,805},64,EnemyPlaystyle::STALKER);
    fighter({820,175},179,EnemyPlaystyle::FIRING_RUN);
    fighter({1700,594},268,EnemyPlaystyle::STALKER);
    InitEffects();
    InitLasers();
    InitEngineExhaust();
    InitScrapPickups();
    InitPickups();
    player.life=player.maxHealth;
    currentRun.combat={};
    currentRun.combat.enabled=true;
    currentRun.score=currentRun.kills=0;
    enemySpawnTimer=0;
    pendingSpawn={};
}
}

// Clock and pilot controls follow the same fixed-step pattern as the gameplay tests.
float GetFrameTime() { return 1.f/60; }
double GetTime() { return 10.+tick/60.; }
bool IsKeyPressed(int code) {
    return (tick==88 && code==KEY_ONE) || (tick==244 && code==KEY_TWO) || (tick==348 && code==KEY_X);
}
bool IsKeyDown(int code) {
    if (tick<0) return code==KEY_D && tick<-60;
    if (code==KEY_D) return (tick>=58 && tick<89) || (tick>=347 && tick<382);
    if (code==KEY_A) return (tick>=120 && tick<208) || (tick>=231 && tick<283) || (tick>=385 && tick<439);
    if (code==KEY_LEFT_SHIFT) return (tick>=18 && tick<59) || (tick>=263 && tick<298);
    return false;
}

// Use the game's star count, drift rates and radii with a separate random
// stream so changing the background cannot change the recorded encounter.
Stars::Stars() {
    std::minstd_rand rng(4791);
    for (int i=0;i<starCount;++i)
        stars.push_back({float(rng()%gameWidth),float(rng()%gameHeight),2.f+float(rng()%51)*.01f,float(1+rng()%3)});
}
void Stars::Update(float dt,Vector2) {
    for (auto& s:stars) s.y=std::fmod(s.y+dt*s.size*s.speed,float(gameHeight));
}
void Stars::Draw(float) const { scenes::draw(scene,tick/60.f,stars); }

int main(int argc, char** argv) {
    // The render script provides an isolated working directory for run logs and saves.
    if (argc!=2 || !FileExists(".preview-workdir")) return 1;
    const int index=std::atoi(argv[1]);
    if (index<0 || index>scenes::Starfield) return 1;
    scene=scenes::Scene(index);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    SetTraceLogLevel(LOG_NONE);
    InitWindow(960,540,"Rift Fight backgrounds");
    if (!IsWindowReady()) return 1;
    audioMuted=true;
    LoadAllTextures();
    LoadArcadeFont();
    LoadEffectTextures();
    InitShips();
    InitEffects();
    InitEngineExhaust();
    shipSelection.InitShips();
    const auto target=LoadRenderTexture(gameWidth,gameHeight);
    if (!target.id || !scenes::load(scene)) return 1;

    asteroidsMode=false;
    enemiesOn=asteroidsOn=true;
    SetRandomSeed(4741);
    player.SetStarshipType(0);
    game.InitGame();
    BeginWave(4);
    currentRun.time=45.f;
    riftGear::equip(riftGear::Kind::Blades,1);
    riftGear::equip(riftGear::Kind::Shield,1);
    // Let the launch radio finish before filming.
    for (;tick<480;++tick) {
        if (tick==-2) stageFight();
        game.Update();
        if (tick<0) continue;
        if (game.cardDraftOpen || game.gameOver) return 2;
        BeginDrawing();
        BeginTextureMode(target);
        ClearBackground({15,15,20,255});
        game.Draw();
        EndTextureMode();
        EndDrawing();

        Image frame=LoadImageFromTexture(target.texture);
        if (!frame.data || frame.format!=PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 ||
            std::fwrite(frame.data,4,gameWidth*gameHeight,stdout)!=gameWidth*gameHeight) return 3;
        UnloadImage(frame);
    }
    FinishPlaytestLog("preview");
    scenes::unload();
    UnloadRenderTexture(target);
    UnloadArcadeFont();
    UnloadEffectTextures();
    UnloadAllTextures();
    CloseWindow();
}
