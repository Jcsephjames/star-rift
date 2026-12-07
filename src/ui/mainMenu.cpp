#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include "raylib.h"
#include "mainMenu.hpp"
#include "globals.hpp"
#include "game.hpp"
#include "textures.hpp"
#include "metaProgression.hpp"
#include "audio.hpp"
#include "uiHelpers.hpp"
#include <cmath>

void MainMenu::Update() {
    if (IsKeyPressed(KEY_C) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)) {
        showControls = !showControls;
    }
    if (showControls) {
        return;
    }

    if ((IsKeyPressed(KEY_S) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN))) {
        menuSelection++;
        if (menuSelection > menuOptions) {
            menuSelection = 0; // Loop back to the first option
        }
        PlaySfx(SfxId::MENU_NAVIGATE);
    }
    if ((IsKeyPressed(KEY_W) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_UP))) {
        menuSelection--;
        if (menuSelection < 0) {
            menuSelection = menuOptions; // Loop back to the last option
        }
        PlaySfx(SfxId::MENU_NAVIGATE);
    }
    
    if (ConfirmPressed()) {
        PlaySfx(SfxId::MENU_CONFIRM);
        switch (menuSelection) 
        {
            case 0: { // Rift Fight
                asteroidsMode = false;
                yWrapping = false;
                asteroidsOn = true;
                enemiesOn = true;
                startGame = true;
                break;
            }
            case 1: { // Asteroids Mode
                asteroidsMode = true;
                asteroidsOn = true;
                enemiesOn = false;
                yWrapping = true;
                startGame = true;
                break;
            }
            case 2: { // Hangar
                hangar = true;
                break;
            }
            case 3: { // Collections
                collections = true;
                break;
            }
            case 4: { // Run History
                runHistory = true;
                break;
            }
            case 5: { // Settings
                settings = true;
                break;
            }
        }
    }
    
}

void MainMenu::Draw() {

    Color selectionColor = GOLD;
    Color nonSelectionColor = (Color){185, 197, 217, 255};

    Color riftFightColor = (menuSelection == 0) ? selectionColor : nonSelectionColor;
    Color asteroidsColor = (menuSelection == 1) ? selectionColor : nonSelectionColor;
    Color hangarColor = (menuSelection == 2) ? selectionColor : nonSelectionColor;
    Color collectionsColor = (menuSelection == 3) ? selectionColor : nonSelectionColor;
    Color runHistoryColor = (menuSelection == 4) ? selectionColor : nonSelectionColor;
    Color settingsColor = (menuSelection == 5) ? selectionColor : nonSelectionColor;

    const Texture2D title = StyledTitleTexture();
    if (title.id != starRift.id) {
        const float scale = fminf(590.0f / title.width, 194.0f / title.height);
        DrawCenteredSprite(title, {gameWidth * 0.5f, 211.0f}, fmaxf(title.width, title.height) * scale, 0.0f, WHITE);
    } else {
        DrawTexture(title, gameWidth/2 - title.width/2, 120, WHITE);
    }
    DrawCreditsBadge(gameWidth - 180, 12, 18);

    char victoriesLine[64];
    snprintf(victoriesLine, sizeof(victoriesLine), "Rift Victories: %d", riftVictories);
    DrawArcadeText(victoriesLine, gameWidth / 2 - ArcadeWidth(victoriesLine, 16) / 2, 348, 16,
             (Color){ 120, 255, 160, 255 });
    snprintf(victoriesLine, sizeof(victoriesLine), "Asteroids Victories: %d", asteroidsVictories);
    DrawArcadeText(victoriesLine, gameWidth / 2 - ArcadeWidth(victoriesLine, 16) / 2, 366, 16,
             (Color){ 120, 255, 160, 255 });

    DrawArcadeText("RIFT FIGHT", gameWidth/2 - ArcadeWidth("RIFT FIGHT", 24)/2, 390, 24, riftFightColor);
    DrawArcadeText("ASTEROIDS MODE", gameWidth/2 - ArcadeWidth("ASTEROIDS MODE", 24)/2, 415, 24, asteroidsColor);
    DrawArcadeText("HANGAR", gameWidth/2 - ArcadeWidth("HANGAR", 24)/2, 440, 24, hangarColor);
    DrawArcadeText("COLLECTIONS", gameWidth/2 - ArcadeWidth("COLLECTIONS", 24)/2, 465, 24, collectionsColor);
    DrawArcadeText("RUN HISTORY", gameWidth/2 - ArcadeWidth("RUN HISTORY", 24)/2, 490, 24, runHistoryColor);
    DrawArcadeText("SETTINGS", gameWidth/2 - ArcadeWidth("SETTINGS", 24)/2, 515, 24, settingsColor);

    DrawCreditGoalNudge(gameWidth / 2, 548, 14);

    DrawArcadeText(ArcadePad() >= 0 ? "Y: Controls" : "C: Controls", 20, gameHeight - 36, 18, LIGHTGRAY);
    DrawArcadeText("Press ESC to Exit", gameWidth - ArcadeWidth("Press ESC to Exit", 18) - 20, gameHeight - 36, 18, LIGHTGRAY);

    if (showControls) {
        DrawControlsOverlay(ArcadePad() >= 0 ? "Press Y or C to close" : "Press C to close");
    }
}

bool MainMenu::ShouldStartGame() const {
    return startGame;
}
bool MainMenu::ShouldOpenSettings() const {
    return settings;
}
bool MainMenu::ShouldOpenCollections() const {
    return collections;
}
bool MainMenu::ShouldOpenHangar() const {
    return hangar;
}
bool MainMenu::ShouldOpenRunHistory() const {
    return runHistory;
}
