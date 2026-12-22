#pragma once
#include <raylib.h>
#include <string>
struct PlaytestContact {
    float x, y, vx, vy;
    int slot;
    float actualClosingSpeed = 0, gameApproachSpeed = 0;
    float baseRam = 0, outgoingRam = 0;
    float speedFactor = 0, incomingBase = 0, incomingFinal = 0;
    float playerArc = 1, enemyArc = 1;
    unsigned enemyId = 0;
};
void StartPlaytestLog();
void FinishPlaytestLog(const char* outcome);
// The current Arcade event log, retained after a successful finish for the debrief.
const std::string& PlaytestLogPath();
void RecordPrimaryBolts(unsigned count);
void RecordPrimaryHit();
void LogPlaytestEvent(const char* event, const char* kind = "", const char* subject = "", float amount = 0, float raw = 0, float shield = 0, float context = 0, const PlaytestContact* contact = nullptr);
void ApplyLoggedDamage(const char* kind, const char* source, float raw, float mitigated,
                       float context = 0, Vector2 asteroidNormal = {}, unsigned sourceSpawnId = 0);

void SamplePlaytestLog(float dt);
namespace campaign { struct Flight; }
void StartCampaignPlaytestLog(const campaign::Flight& flight, unsigned seed);
void SampleCampaignPlaytestLog(const campaign::Flight& flight, bool braking, float dt);
void LogCampaignPlaytestEvent(const campaign::Flight& flight, const char* event, const char* kind,
                             float amount = 0, float raw = 0, float shield = 0, float context = 0,
                             const PlaytestContact* object = nullptr);
