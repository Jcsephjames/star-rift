#include "playtestLog.hpp"
#include "globals.hpp"
#include "player.hpp"
#include "enemies.hpp"
#include "difficulty.hpp"
#include "runModifiers.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <locale>
#include <string>

#ifndef PLAYTEST_BUILD_ID
#define PLAYTEST_BUILD_ID "unknown"
#endif

namespace {
std::ofstream logFile;
void Field(const char* value) {
    logFile << '"';
    for (; *value; ++value) {
        if (*value == '"') logFile << '"';
        logFile << *value;
    }
    logFile << '"';
}
}

void StartPlaytestLog() {
    FinishPlaytestLog("restart");
    std::error_code error;
    std::filesystem::create_directories("playtest-logs", error);
    if (error) return;
    const auto stamp = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    logFile.clear();
    logFile.imbue(std::locale::classic());
    logFile.open("playtest-logs/run-" + std::to_string(stamp) + ".csv");
    if (!logFile) return;
    logFile << "time_s,wave,event,kind,subject,amount,raw,shield,context,hull,max_hull,boosting,braking,score,scrap,schema,build_id,player_x,player_y,player_vx,player_vy,heading_deg,damage_cooldown,object_x,object_y,object_vx,object_vy,object_slot,actual_closing_speed,game_approach_speed,base_ram,outgoing_ram,speed_factor,incoming_base,incoming_final,player_arc,enemy_arc,melee_mult,collision_mult,melee_taken_mult,melee_dr\n";
    LogPlaytestEvent("run_start", asteroidsMode ? "asteroids" : "rift", player.ship.name.c_str());
    LogPlaytestEvent("settings", "difficulty", GetDifficultyName(runDifficulty));
}

void FinishPlaytestLog(const char* outcome) {
    if (!logFile.is_open()) return;
    LogPlaytestEvent("run_end", outcome);
    logFile.close();
}

void LogPlaytestEvent(const char* event, const char* kind, const char* subject, float amount, float raw, float shield, float context, const PlaytestContact* contact) {
    if (!logFile.is_open()) return;
    logFile << currentRun.time << ',' << (asteroidsMode || !enemiesOn ? 0 : GetEnemyWave()) << ',';
    Field(event); logFile << ','; Field(kind); logFile << ','; Field(subject);
    logFile << ',' << amount << ',' << raw << ',' << shield << ',' << context << ','
            << player.life << ',' << player.maxHealth << ',' << player.isBoosting << ',' << player.isBraking
            << ',' << currentRun.score << ',' << currentRun.scrap << ",3,";
    Field(PLAYTEST_BUILD_ID);
    logFile << ',' << player.position.x << ',' << player.position.y
            << ',' << (player.travelVelocity.x + player.velocity.x) << ',' << (player.travelVelocity.y + player.velocity.y) << ',' << player.direction
            << ',' << player.damageCooldown;
    if (contact) {
        logFile << ',' << contact->x << ',' << contact->y << ',' << contact->vx << ',' << contact->vy
                << ',' << contact->slot << ',' << contact->actualClosingSpeed << ',' << contact->gameApproachSpeed
                << ',' << contact->baseRam << ',' << contact->outgoingRam
                << ',' << contact->speedFactor << ',' << contact->incomingBase << ',' << contact->incomingFinal
                << ',' << contact->playerArc << ',' << contact->enemyArc;
    } else logFile << ",,,,,,,,,,,,,,";
    logFile << ',' << runMods.meleeDamageMult << ',' << runMods.collisionDamageMult
            << ',' << runMods.meleeDamageTakenMult << ',' << runMods.meleeDamageReduction;
    logFile << '\n';
    logFile.flush();
}

void ApplyLoggedDamage(const char* kind, const char* source, float raw, float mitigated, float context) {
    const float healthDamage = AbsorbShieldDamage(mitigated);
    const float actual = std::min(std::max(player.life, 0.0f), healthDamage);
    player.life -= healthDamage;
    LogPlaytestEvent("player_hit", kind, source, actual, raw, mitigated - healthDamage, context);
}
