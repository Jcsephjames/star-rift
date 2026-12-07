#pragma once
struct PlaytestContact {
    float x, y, vx, vy;
    int slot;
    float actualClosingSpeed = 0, gameApproachSpeed = 0;
    float baseRam = 0, outgoingRam = 0;
    float speedFactor = 0, incomingBase = 0, incomingFinal = 0;
    float playerArc = 1, enemyArc = 1;
};
void StartPlaytestLog();
void FinishPlaytestLog(const char* outcome);
void LogPlaytestEvent(const char* event, const char* kind = "", const char* subject = "", float amount = 0, float raw = 0, float shield = 0, float context = 0, const PlaytestContact* contact = nullptr);
void ApplyLoggedDamage(const char* kind, const char* source, float raw, float mitigated, float context = 0);
