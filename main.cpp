#include "playtestLog.hpp"
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include <raylib.h>
#include <algorithm>
#include <cstring>
#include "globals.hpp"
#include "mainMenu.hpp"
#include "textures.hpp"
#include "settings.hpp"
#include "shipSelection.hpp"
#include "collections.hpp"
#include "hangar.hpp"
#include "runHistoryScreen.hpp"
#include "saveData.hpp"
#include "metaProgression.hpp"
#include "enemies.hpp"
#include "audio.hpp"
#include "cardDraft.hpp"
#include "difficulty.hpp"

// #include "player.hpp"
// #include "laser.hpp"
// #include "game.hpp"
// #include "background.hpp"
// #include "ship.hpp"
// #include "laserManager.hpp"
// #include "asteroids.hpp"

int main(int argc, char* argv[]) {
    bool devMode = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--dev") == 0) {
            devMode = true;
        }
    }

    // Initialization
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(screenWidth * 3 / 4, screenHeight * 3 / 4, "Star Rift");
    SetWindowMinSize(screenWidth / 2, screenHeight / 2);
    ToggleBorderlessWindowed();
    RenderTexture2D canvas = LoadRenderTexture(screenWidth, screenHeight);
    if (canvas.id == 0) {
        CloseWindow();
        return 1;
    }
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_POINT);
#ifdef __APPLE__
    if (char* mappings = LoadFileText("assets/input/macos-gamepad-mappings.txt")) {
        SetGamepadMappings(mappings);
        UnloadFileText(mappings);
    }
#endif
    SetTargetFPS(60);
    InitAudio();

    LoadAllTextures();
    LoadArcadeFont();
    InitShips();
    LoadGameData();
    if (devMode) {
        debugging = true;
    }
    player.SetStarshipType(starshipType);

    enum GameScreen { MAIN_MENU, SHIP_SELECTION, GAME, ASTEROIDS, COLLECTIONS, HANGAR, RUN_HISTORY, SETTINGS };

    GameScreen currentScreen = MAIN_MENU;
    MainMenu mainMenu;
    Settings settings;
    Collections collections;
    Hangar hangar;
    RunHistoryScreen runHistoryScreen;
    shipSelection.InitShips();

    // Main Game Loop
    while (!WindowShouldClose()) {
        UpdateMenuStick();
        if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
        const int width = std::max(1, GetScreenWidth());
        const int height = std::max(1, GetScreenHeight());
        const float scale = std::min(float(width) / screenWidth, float(height) / screenHeight);
        const int left = int((width - screenWidth * scale) / 2);
        const int top = int((height - screenHeight * scale) / 2);
        SetMouseOffset(-left, -top);
        SetMouseScale(1.0f / scale, 1.0f / scale);
        UpdateAudio();
        Color spaceBlack = (Color){ 15, 15, 20, 255 };
        Color blueTingedBlack = (Color){ 10, 10, 30, 255 };
        Color purpleNebula = (Color){ 20, 10, 25, 255 };
        Color warmDark = (Color){ 18, 12, 10, 255 };

        BeginDrawing();
        // Decorative padding only: all gameplay, warnings and mouse input use the canvas.
        ClearBackground({8, 11, 20, 255});
        if (top > 0 || left > 0) {
            DrawRectangleGradientV(0, 0, width, height, {16, 22, 37, 255}, {8, 11, 20, 255});
            for (int i = 0; i < 260; ++i) {
                const int x = (i * 1493 + 73) % width;
                const int y = (i * 233 + i * i * 17 + 41) % height;
                DrawPixel(x, y, {66, 81, 107, 255});
            }
        }
        BeginTextureMode(canvas);
        ClearBackground(spaceBlack);

        switch (currentScreen) {
            case MAIN_MENU:
            PlayMusic(MusicId::MENU);
            mainMenu.Update();
            mainMenu.Draw();

            if (mainMenu.ShouldStartGame()) {
                shipSelection.SetInitialShip(starshipType);
                currentScreen = SHIP_SELECTION;
                mainMenu.startGame = false;
            }
            if (mainMenu.ShouldOpenCollections()) {
                currentScreen = COLLECTIONS;
                mainMenu.collections = false;
            }
            if (mainMenu.ShouldOpenHangar()) {
                currentScreen = HANGAR;
                mainMenu.hangar = false;
            }
            if (mainMenu.ShouldOpenRunHistory()) {
                currentScreen = RUN_HISTORY;
                mainMenu.runHistory = false;
            }
            if (mainMenu.ShouldOpenSettings()) {
                currentScreen = SETTINGS;
                mainMenu.settings = false;
            }
            break;
            case SHIP_SELECTION:
            PlayMusic(MusicId::MENU);
            shipSelection.Update();
            shipSelection.Draw();
        
            if (ConfirmPressed() && shipSelection.IsCurrentShipUnlocked()) {
                player.SetStarshipType(shipSelection.GetSelectedShip());
                runDifficulty = shipSelection.GetDifficulty();
                ApplyDifficultySpawnSettings();
                game.InitGame();
                currentScreen = asteroidsMode ? ASTEROIDS : GAME;
                SaveGameData();
            }
        
            if (BackPressed()) {
                mainMenu.startGame = false;
                asteroidsMode = false;
                currentScreen = MAIN_MENU;
            }
            
            break;
        
            case GAME:
                PlayMusic(MusicId::GAME);
                game.Update();
                game.Draw();
                if (IsKeyPressed(KEY_BACKSPACE) || game.returnToMainMenu) {
                    FinalizeRunCredits();
                    UpdateHighScores();
                    SaveGameData();
                    mainMenu.startGame = false;
                    FinishPlaytestLog(game.victory ? "victory" : "abandoned");
                    game.returnToMainMenu = false;
                    currentScreen = MAIN_MENU;
                }
                break;
            case ASTEROIDS:
                PlayMusic(MusicId::GAME);
                game.Update();
                game.Draw();
                if (IsKeyPressed(KEY_BACKSPACE) || game.returnToMainMenu) {
                    FinalizeRunCredits();
                    UpdateHighScores();
                    SaveGameData();
                    mainMenu.startGame = false;
                    asteroidsMode = false;
                    FinishPlaytestLog(game.victory ? "victory" : "abandoned");
                    game.returnToMainMenu = false;
                    currentScreen = MAIN_MENU;
                }
                break;
            case COLLECTIONS:
            PlayMusic(MusicId::MENU);
                collections.Update();
                collections.Draw();
                if (BackPressed()) {
                    mainMenu.collections = false;
                    currentScreen = MAIN_MENU;
                }
                break;
            case HANGAR:
            PlayMusic(MusicId::MENU);
                hangar.Update();
                hangar.Draw();
                if (BackPressed()) {
                    SaveGameData();
                    mainMenu.hangar = false;
                    currentScreen = MAIN_MENU;
                }
                break;
            case RUN_HISTORY:
            PlayMusic(MusicId::MENU);
                runHistoryScreen.Update();
                runHistoryScreen.Draw();
                if (BackPressed()) {
                    mainMenu.runHistory = false;
                    currentScreen = MAIN_MENU;
                }
                break;
            case SETTINGS:
            PlayMusic(MusicId::MENU);
                settings.Update();
                settings.Draw();
                if (BackPressed()) {
                    SaveGameData();
                    mainMenu.settings = false;
                    currentScreen = MAIN_MENU;
                }
                break;
        }

        const bool inFlight = (currentScreen == GAME || currentScreen == ASTEROIDS)
            && !game.pauseMenuOpen && !game.cardDraftOpen && !game.gameOver;
        UpdateLegendaryDraftAudio(currentScreen == GAME && game.cardDraftOpen && IsLegendaryDraftOpen());
        UpdateBoostAudio(inFlight, player.isBoosting, player.ship.boostStaller,
            player.ship.maxBoost > 0.0f ? player.ship.boostTimer / player.ship.maxBoost : 0.0f);
        EndTextureMode();
        DrawTexturePro(canvas.texture,
            {0.0f, 0.0f, float(screenWidth), -float(screenHeight)},
            {float(left), float(top), screenWidth * scale, screenHeight * scale},
            {0.0f, 0.0f}, 0.0f, WHITE);
        if ((currentScreen == GAME || currentScreen == ASTEROIDS) && game.cardDraftOpen) {
            // Draw after the point-filtered gameplay canvas so card text isn't enlarged twice.
            BeginScissorMode(left, top, int(screenWidth * scale), int(screenHeight * scale));
            BeginMode2D({{float(left), float(top)}, {0.0f, 0.0f}, 0.0f, scale});
            DrawCardDraft();
            EndMode2D();
            EndScissorMode();
        }
        EndDrawing();
    }
    SaveGameData();
    CloseAudio();
    UnloadArcadeFont();
    UnloadAllTextures();
    UnloadRenderTexture(canvas);
    FinishPlaytestLog(game.victory ? "victory" : "exit");
    CloseWindow();
    return 0;
}
