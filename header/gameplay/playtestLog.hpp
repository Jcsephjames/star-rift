#pragma once
void StartPlaytestLog();
void FinishPlaytestLog(const char* outcome);
void LogPlaytestEvent(const char* event, const char* kind = "", const char* subject = "", float amount = 0, float raw = 0, float shield = 0, float context = 0);
void ApplyLoggedDamage(const char* kind, const char* source, float raw, float mitigated, float context = 0);
