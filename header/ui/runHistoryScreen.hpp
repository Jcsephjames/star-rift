#pragma once
#ifndef RUN_HISTORY_SCREEN_HPP
#define RUN_HISTORY_SCREEN_HPP

#include "raylib.h"
#include "runHistory.hpp"
#include <cstddef>

class RunHistoryScreen {
public:
    RunHistoryScreen();

    void Update();
    void Draw() const;
    bool BackClicked() const;

private:
    RunHistoryMode activeTab;
    int selectedIndex;
    bool showBosses = false;

    static void FormatPlayTime(float seconds, char* buffer, size_t bufferSize);
    void DrawTabs() const;
    void DrawRunList() const;
    void DrawRiftDetails() const;
    void DrawAsteroidsDetails() const;
};

#endif
