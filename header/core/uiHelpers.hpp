#pragma once
#ifndef UI_HELPERS_HPP
#define UI_HELPERS_HPP

#include "raylib.h"
#include "globals.hpp"
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include <cstdio>

inline void FormatRunClock(float time, char* output, size_t size) {
    const int seconds = time > 0.0f ? int(time) : 0;
    if (seconds < 60) std::snprintf(output, size, "%ds", seconds);
    else std::snprintf(output, size, "%d:%02d", seconds / 60, seconds % 60);
}

inline void FormatSprintTime(int timeMs, char* output, size_t size) {
    if (timeMs <= 0) std::snprintf(output, size, "—");
    else std::snprintf(output, size, "%d:%02d.%03d", timeMs / 60000, timeMs / 1000 % 60, timeMs % 1000);
}

inline void DrawCenteredText(const char* text, int y, int fontSize, Color color) {
    int x = uiWidth / 2 - MeasureText(text, fontSize) / 2;
    DrawText(text, x, y, fontSize, color);
}

inline void DrawControlsOverlay(const char* dismissText = "Press C to close") {
    DrawRectangle(0, 0, uiWidth, uiHeight, (Color){ 0, 0, 0, 180 });

    const int panelWidth = 724;
    const int panelHeight = 724;
    const float panelX = (uiWidth - panelWidth) / 2.0f;
    const float panelY = (uiHeight - panelHeight) / 2.0f;
    const Rectangle panel = { panelX, panelY, (float)panelWidth, (float)panelHeight };
    const int paddingX = 32;
    const int paddingTop = 22;
    const int paddingBottom = 28;
    const int titleSize = 26;
    const int fontSize = 16;
    const int lineHeight = 22;
    const int sectionGap = 12;
    const int keysColumnWidth = 235;
    const float contentLeft = panelX + paddingX;
    const float keysX = contentLeft;
    const float actionX = contentLeft + keysColumnWidth;
    const float contentWidth = panelWidth - 2 * paddingX;

    DrawRectangleRounded(panel, 0.05f, 8, (Color){ 25, 25, 35, 240 });
    DrawRectangleRoundedLines(panel, 0.05f, 8, WHITE);

    const bool gamepad = ArcadePad() >= 0;
    const char* title = gamepad ? "GAMEPAD CONTROLS" : "KEYBOARD CONTROLS";
    DrawArcadeText(title, panelX + panelWidth / 2 - ArcadeWidth(title, titleSize) / 2, panelY + paddingTop, titleSize, WHITE);

    int y = panelY + paddingTop + titleSize + 18;

    auto drawSection = [&](const char* heading) {
        DrawArcadeText(heading, contentLeft, y, fontSize, YELLOW);
        y += lineHeight + 4;
    };

    auto drawLine = [&](const char* keys, const char* action) {
        DrawArcadeText(keys, keysX, y, fontSize, LIGHTGRAY);
        DrawArcadeText(action, actionX, y, fontSize, WHITE);
        y += lineHeight;
    };

    auto drawSeparator = [&]() {
        y += 6;
        DrawLine(contentLeft, (float)y, contentLeft + contentWidth, (float)y, (Color){ 70, 70, 90, 255 });
        y += sectionGap;
    };
    auto equipmentControls = [&]() {
        drawSection("Rift Fight · Equipment cards · Four slots");
        drawLine(gamepad ? PAD_SOUTH_TEXT " → " PAD_EAST_TEXT " → " PAD_WEST_TEXT " → " PAD_NORTH_TEXT
                         : "1 → 2 → 3 → 4", "Assigned to active gear in pick order");
        drawLine("Active gear", "Tap the control shown below each item");
        drawLine("Bomb Bay", "Bombers start with Bomb Bay in slot 1");
        drawLine("Repair Drones", "Auto-repair · use one slot and no button");
    };

    if (gamepad) {
        drawSection("Flight");
        drawLine("Automatic", "Fly forward and fire equipped lasers");
        drawLine("Left stick / D-pad ← →", "Turn left or right");
#ifdef STAR_RIFT_VITA
        drawLine("Push stick fully", "Tighter turn with equipment cards");
        drawLine(PAD_TIGHT_TEXT " + steer", "Tighter turn in Classic or Asteroids");
#else
        drawLine(PAD_TIGHT_TEXT " + steer", "Tighter turn");
#endif
        drawLine("Hold " PAD_L_TEXT " / " PAD_R_TEXT, "Boost / brake (D-pad ↓ also brakes)");
        drawLine("Flick right stick", "Dodge 90 m in that direction (100 boost)");
        drawLine("Flick towards tail", "Brake and reverse (100 boost)");
        drawLine(PAD_SOUTH_TEXT " / " PAD_NORTH_TEXT, "Bomb / Dispatch flip in Classic or Asteroids");
        drawLine("Start", "Pause / resume");
        drawSeparator();
        equipmentControls();
        drawLine("D-pad ↑", "Dispatch · turn around instantly");
        drawSeparator();
        drawSection("Menus, Drafts & Run Summary");
        drawLine("Left stick / D-pad", "Navigate / browse cards");
        drawLine(PAD_ROLL_TEXT, "Change faction in ship selection");
        drawLine(PAD_R_TEXT " / " PAD_L_TEXT, "Open Crew Hall / return to Open Deck");
#ifndef STAR_RIFT_VITA
        drawLine("LT / RT", "Browse ships or flights on Open Deck");
#endif
        drawLine(PAD_NORTH_TEXT, "Cycle difficulty on ship selection");
        drawLine(PAD_SOUTH_TEXT " / " PAD_EAST_TEXT, "Confirm / go back");
        drawLine(PAD_WEST_TEXT, "Restart after a run");
        drawLine(PAD_NORTH_TEXT, "Show or hide controls on main menu");
    } else {
        drawSection("Menus & Ship Selection");
        drawLine("W / S or Up / Down", "Navigate menu options");
        drawLine("ENTER", "Select option or confirm ship");
        drawLine("C", "Toggle controls");
        drawLine("Tab / Shift + Tab", "Change faction");
        drawLine("A / D, Left / Right", "Browse ships");
        drawLine("W / S", "Change difficulty");
        drawLine("H", "Switch between Open Deck and Crew Hall");
        drawLine("BACKSPACE", "Back to menu");

        drawSeparator();
        drawSection("In-Game");
        drawLine("Automatic", "Fly forward and fire equipped lasers");
        drawLine("Q / E", "Tighter turn");
        drawLine("A / D or Left / Right", "Standard turn");
        drawLine("S", "Brake");
        drawLine("LEFT SHIFT", "Boost");
        drawLine("Z / X", "Roll left / right (100 boost)");
        drawLine("Ctrl", "Dispatch · turn around instantly");
        drawLine("Space", "Drop a bomb in Classic or Asteroids");
        drawLine("P / Esc / Backspace", "Pause or resume (also right click)");
        drawSeparator();
        equipmentControls();
    }

    const int dismissY = panelY + panelHeight - paddingBottom - fontSize;
    DrawArcadeText(dismissText, panelX + panelWidth / 2 - ArcadeWidth(dismissText, fontSize) / 2, dismissY, fontSize, RED);
}

#endif
