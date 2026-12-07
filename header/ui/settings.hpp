#pragma once
#ifndef SETTINGS_HPP
#define SETTINGS_HPP

#include "raylib.h"
#include "globals.hpp"
#include "textures.hpp"
#include "saveData.hpp"
#include "arcadeInput.hpp"
#include "arcadeText.hpp"

extern Player player;

class Settings {
    private:
        static constexpr int settingsCount = 12;
        int settingsSelection = 11; // Style

        static bool IsDevSetting(int index) {
            return index == 0 || index == 1 || index == 4 || index == 5 || index == 6;
        }

        static bool IsSettingVisible(int index) {
            if (IsDevSetting(index) && !debugging) return false;
            if (index == 5 && !asteroidsOn) return false;
            return true;
        }

        void EnsureSelectionVisible() {
            if (IsSettingVisible(settingsSelection)) return;
            for (int i = 0; i < settingsCount; i++) {
                if (IsSettingVisible(i)) {
                    settingsSelection = i;
                    return;
                }
            }
        }

        void MoveSelection(int direction) {
            int next = settingsSelection;
            for (int step = 0; step < settingsCount; step++) {
                // Style is the first displayed row, followed by the existing options.
                next = (next + direction + settingsCount) % settingsCount;
                if (IsSettingVisible(next)) {
                    settingsSelection = next;
                    return;
                }
            }
        }

    public:
        Settings() {
            EnsureSelectionVisible();
        }

        void Update() {
            if (IsKeyPressed(KEY_GRAVE)) {
                debugging = !debugging;
                EnsureSelectionVisible();
                SaveGameData();
            }

            if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN)) {
                MoveSelection(1);
            }
            if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_UP)) {
                MoveSelection(-1);
            }
            const bool left = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)
                || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
            const bool right = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)
                || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
            if (left || right) {
                switch (settingsSelection)
                {
                case 11: {
                    constexpr ShipStyle styles[] = {ShipStyle::Steampunk, ShipStyle::Retro, ShipStyle::Classic};
                    constexpr int count = sizeof(styles) / sizeof(styles[0]);
                    const int index = static_cast<int>(shipStyle);
                    shipStyle = styles[(index + (left ? count - 1 : 1)) % count];
                    SaveGameData();
                    break;
                }
                // Debugging toggle
                case 0:
                    if (left) {
                        debugging = false;
                    } else {
                        debugging = true;
                    }
                    EnsureSelectionVisible();
                    SaveGameData();
                    break;
                // Ship type selection
                case 1:
                    if (left) {
                        player.starshipType--;
                        if (player.starshipType < 0) player.starshipType = MAX_SHIPS - 1;
                        player.SetStarshipType(player.starshipType);
                    } else if (right) {
                        player.starshipType++;
                        if (player.starshipType >= MAX_SHIPS) player.starshipType = 0;
                        player.SetStarshipType(player.starshipType);
                    }
                    SaveGameData();
                    break;
                case 2:
                    if (left) {
                        yWrapping = false;
                    } else if (right) {
                        yWrapping = true;
                    }
                    SaveGameData();
                    break;
                case 3:
                    if (left) {
                        directionPointerOn = false;
                    } else if (right) {
                        directionPointerOn = true;
                    }
                    SaveGameData();
                    break;
                case 4:
                    if (left) {
                        asteroidsOn = !asteroidsOn;
                    } else if (right) {
                        asteroidsOn = !asteroidsOn;
                    }
                    EnsureSelectionVisible();
                    SaveGameData();
                    break;
                case 5:
                    if (asteroidsOn){
                        if (left) {
                            asteroidSpawnInterval -= 0.5f;
                            if (asteroidSpawnInterval < 0.5f) asteroidSpawnInterval = 0.5f;
                        } else if (right) {
                            asteroidSpawnInterval += 0.5f;
                            if (asteroidSpawnInterval > 10.0f) asteroidSpawnInterval = 10.0f;
                        }
                        SaveGameData();
                    }
                    break;
                case 6:
                    if (left) {
                        enemyDebugging = false;
                    } else if (right) {
                        enemyDebugging = true;
                    }
                    SaveGameData();
                    break;
                case 7:
                    if (left) {
                        masterVolume -= 0.1f;
                        if (masterVolume < 0.0f) masterVolume = 0.0f;
                    } else if (right) {
                        masterVolume += 0.1f;
                        if (masterVolume > 1.0f) masterVolume = 1.0f;
                    }
                    SaveGameData();
                    break;
                case 8:
                    if (left) {
                        sfxVolume -= 0.1f;
                        if (sfxVolume < 0.0f) sfxVolume = 0.0f;
                    } else if (right) {
                        sfxVolume += 0.1f;
                        if (sfxVolume > 1.0f) sfxVolume = 1.0f;
                    }
                    SaveGameData();
                    break;
                case 9:
                    if (left) {
                        musicVolume -= 0.1f;
                        if (musicVolume < 0.0f) musicVolume = 0.0f;
                    } else if (right) {
                        musicVolume += 0.1f;
                        if (musicVolume > 1.0f) musicVolume = 1.0f;
                    }
                    SaveGameData();
                    break;
                case 10:
                    if (left) {
                        audioMuted = false;
                    } else if (right) {
                        audioMuted = true;
                    }
                    SaveGameData();
                    break;
                }
            }
        }
        void Draw() {

            Color selectionColor = WHITE;
            Color nonSelectionColor = LIGHTGRAY;

            Color debuggingColor = (settingsSelection == 0) ? selectionColor : nonSelectionColor;
            Color starshipColor = (settingsSelection == 1) ? selectionColor : nonSelectionColor;
            Color yWrappingColor = (settingsSelection == 2) ? selectionColor : nonSelectionColor;
            Color directionPointerColor = (settingsSelection == 3) ? selectionColor : nonSelectionColor;
            Color asteroidsOnColor = (settingsSelection == 4) ? selectionColor : nonSelectionColor;
            Color asteroidSpawnIntervalColor = (settingsSelection == 5) ? selectionColor : nonSelectionColor;
            Color enemyDebuggingColor = (settingsSelection == 6) ? selectionColor : nonSelectionColor;
            Color masterVolumeColor = (settingsSelection == 7) ? selectionColor : nonSelectionColor;
            Color sfxVolumeColor = (settingsSelection == 8) ? selectionColor : nonSelectionColor;
            Color musicVolumeColor = (settingsSelection == 9) ? selectionColor : nonSelectionColor;
            Color audioMutedColor = (settingsSelection == 10) ? selectionColor : nonSelectionColor;

            DrawTexture(settings, gameWidth/2 - settings.width/2, 40, WHITE);

            int y = 150;
            const int lineHeight = 30;

            const char* style = shipStyle == ShipStyle::Steampunk ? "Style: Steampunk" :
                (shipStyle == ShipStyle::Retro ? "Style: Retro" : "Style: Classic");
            DrawArcadeText(style, (gameWidth - ArcadeWidth(style, 23)) / 2, y, 23,
                settingsSelection == 11 ? GOLD : LIGHTGRAY);
            y += lineHeight + 8;

            if (debugging) {
                const char* debuggingText = TextFormat("Debugging: %s", debugging ? "ON" : "OFF");
                DrawText(debuggingText, gameWidth/2 - MeasureText("Debugging: OFF", 20)/2, y, 20, debuggingColor);
                y += lineHeight;

                const char* starshipText = TextFormat("Starship Type: %s", player.GetStarshipName(player.starshipType));
                DrawText(starshipText, gameWidth/2 - MeasureText(starshipText, 20)/2, y, 20, starshipColor);
                y += lineHeight;
            }

            const char* yWrappingText = TextFormat("Y Wrapping: %s", yWrapping ? "ON" : "OFF");
            DrawText(yWrappingText, gameWidth/2 - MeasureText("Y Wrapping: OFF", 20)/2, y, 20, yWrappingColor);
            y += lineHeight;

            const char* directionPointerText = TextFormat("Direction Pointer: %s", directionPointerOn ? "ON" : "OFF");
            DrawText(directionPointerText, gameWidth/2 - MeasureText("Direction Pointer: OFF", 20)/2, y, 20, directionPointerColor);
            y += lineHeight;

            if (debugging) {
                const char* asteroidsText = TextFormat("Asteroids: %s", asteroidsOn ? "ON" : "OFF");
                DrawText(asteroidsText, gameWidth/2 - MeasureText("Asteroids: OFF", 20)/2, y, 20, asteroidsOnColor);
                y += lineHeight;

                if (asteroidsOn) {
                    const char* spawnText = TextFormat("Asteroid Spawn Interval: %.1f seconds", asteroidSpawnInterval);
                    DrawText(spawnText, gameWidth/2 - MeasureText("Asteroid Spawn Interval: 10.0 seconds", 18)/2, y, 18, asteroidSpawnIntervalColor);
                    y += lineHeight;
                }

                const char* enemyDebugText = TextFormat("Enemy Debugging: %s", enemyDebugging ? "ON" : "OFF");
                DrawText(enemyDebugText, gameWidth/2 - MeasureText("Enemy Debugging: OFF", 20)/2, y, 20, enemyDebuggingColor);
                y += lineHeight;
            }

            const char* masterVolumeText = TextFormat("Master Volume: %d%%", (int)(masterVolume * 100.0f));
            DrawText(masterVolumeText, gameWidth/2 - MeasureText("Master Volume: 100%", 20)/2, y, 20, masterVolumeColor);
            y += lineHeight;

            const char* sfxVolumeText = TextFormat("SFX Volume: %d%%", (int)(sfxVolume * 100.0f));
            DrawText(sfxVolumeText, gameWidth/2 - MeasureText("SFX Volume: 100%", 20)/2, y, 20, sfxVolumeColor);
            y += lineHeight;

            const char* musicVolumeText = TextFormat("Music Volume: %d%%", (int)(musicVolume * 100.0f));
            DrawText(musicVolumeText, gameWidth/2 - MeasureText("Music Volume: 100%", 20)/2, y, 20, musicVolumeColor);
            y += lineHeight;

            const char* audioMutedText = TextFormat("Mute Audio: %s", audioMuted ? "ON" : "OFF");
            DrawText(audioMutedText, gameWidth/2 - MeasureText("Mute Audio: OFF", 20)/2, y, 20, audioMutedColor);
        }
};

#endif // SETTINGS_HPP
