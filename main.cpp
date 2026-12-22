#include "campaign.hpp"
#include "raiderHunt.hpp"
#include "opening.hpp"
#include "playtestLog.hpp"
#include "tools/hangar/studies/hall/blackBox.hpp"
#include "arcadeInput.hpp"
#include "arcadeFlyby.hpp"
#include "arcadeModels.hpp"
#include "arcadeText.hpp"
#include <raylib.h>
#include <algorithm>
#include <cstring>
#include "globals.hpp"
#include "gameCanvas.hpp"
#include "fpsCounter.hpp"
#ifdef STAR_RIFT_VITA
#include <unistd.h>
#endif
#include "mainMenu.hpp"
#include "arcadeHangar.hpp"
#include "academy.hpp"
#include "classicRift.hpp"
#include "wingMission.hpp"
#include "cosmoXScreen.hpp"
#include "unlocks.hpp"
#include "textures.hpp"
#include "background.hpp"
#include "waveBackground.hpp"
#include "effects.hpp"
#include "shipSelection.hpp"
#include "flightDeck.hpp"
#include "runHistoryScreen.hpp"
#include "saveData.hpp"
#include "metaProgression.hpp"
#include "enemies.hpp"
#include "riftMusic.hpp"
#include "runModifiers.hpp"
#include "audio.hpp"
#include "cardDraft.hpp"
#include "fusionChoice.hpp"
#include "difficulty.hpp"

int main(int argc, char* argv[]) {
    bool devMode = false, openFlightDeck = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--flight-deck") == 0) openFlightDeck = true;
        if (strcmp(argv[i], "--dev") == 0) {
            devMode = true;
        }
    }

    // Initialization
#ifdef STAR_RIFT_VITA
    // Resolve all bundled assets relative to the installed application.
    if (chdir("app0:") != 0) chdir("app0:/");
    InitWindow(960, 544, "Rift Wars");
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(screenWidth * 3 / 4, screenHeight * 3 / 4, "Rift Wars");
    SetExitKey(KEY_NULL); // Escape belongs to the current menu or pause screen.
    SetWindowMinSize(screenWidth / 2, screenHeight / 2);
    ToggleBorderlessWindowed();
#endif
    RenderTexture2D canvas = LoadRenderTexture(gameCanvas::width, gameCanvas::height);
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
    LoadStarTexture();
    waveSky::load();
    LoadEffectTextures();
    LoadArcadeFont();
    InitShips();
    LoadGameData();
    if (devMode) {
        debugging = true;
    }
    player.SetStarshipType(starshipType);

    enum GameScreen { INTRO, CAMPAIGN, MAIN_MENU, OPEN_DECK, COSMOX, SHIP_SELECTION, ARCADE_LAUNCH, GAME, ASTEROIDS, FLIGHT_DECK, RUN_HISTORY, FINAL_MOMENTS };

    Opening opening;
    campaign::Command command;
    command.load();
    bool arcadeEntered = false;
    MainMenu mainMenu;
    const bool firstLaunch = mainMenu.Load(command);
    GameScreen currentScreen = !devMode && firstLaunch ? INTRO : MAIN_MENU;
    FlightDeck flightDeck;
    ArcadeHangar hangar;
    CosmoXScreen workshop;
    bool inShipyard = false;
    float launchElapsed = 0;
    RunHistoryScreen runHistoryScreen;
    passage::BlackBox replay;
    FpsCounter fps;
    shipSelection.InitShips();
    if (openFlightDeck) {
        flightDeck.Open(starshipType);
        currentScreen = FLIGHT_DECK;
        arcadeEntered = true;
    }

    auto openDeck = [&](bool landing = false) {
        classicRiftFight = false;
        wingMission::latch(nullptr);
        // A challenge can lend a hull that the pilot hasn't bought.
        const bool owned = IsShipUnlocked(player.starshipType);
        const bool won = landing && game.victory && player.life > 0;
        if (!owned) player.SetStarshipType(hangar.SelectedShip());
        hangar.Open(player.starshipType, landing, won);
        currentScreen = OPEN_DECK;
        arcadeEntered = true;
    };
    // Main Game Loop
    while (!WindowShouldClose()) {
        UpdateMenuStick();
#ifndef STAR_RIFT_VITA
        if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
#ifndef STAR_RIFT_KODI_BUILD
        if (PadPressed(GAMEPAD_BUTTON_MIDDLE_LEFT)) ToggleBorderlessWindowed();
#endif
#endif
        const int width = std::max(1, GetScreenWidth());
        const int height = std::max(1, GetScreenHeight());
        const float scale = std::min(float(width) / screenWidth, float(height) / screenHeight);
        const int left = int((width - screenWidth * scale) / 2);
        const int top = int((height - screenHeight * scale) / 2);
        // Draw once at native resolution, above the canvas and any draft or pause UI.
        auto present = [&] {
            if (showFps) {
                const float hudScale = scale * uiScale;
                // Leave the right-hand instruments clear in flight, and the
                // resource balances clear on the campaign management screens.
                const bool management = currentScreen == CAMPAIGN && !command.flying();
                const int right = currentScreen == MAIN_MENU ? width - 10 : left + int(1152*hudScale);
                const int y = top + int((management ? 92 : 14)*hudScale);
                fps.draw(right, y, hudScale);
            } else fps.reset();
            EndDrawing();
        };
        UpdateAudio();
        if (currentScreen == FINAL_MOMENTS) {
            SetMouseOffset(0, 0);
            SetMouseScale(1, 1);
            BeginDrawing();
            const bool leave = replay.viewer(GetFrameTime());
            EndDrawing();
            if (leave) {
                replay.unload();
                currentScreen = asteroidsMode ? ASTEROIDS : GAME;
            }
            continue;
        }
        if (currentScreen == OPEN_DECK || currentScreen == COSMOX) {
            SetMouseOffset(0, 0);
            SetMouseScale(1, 1);
            if (currentScreen == COSMOX || !hangar.UsingJukebox()) PlayMusic(MusicId::MENU);
            UpdateLegendaryDraftAudio(false);
            UpdateBoostAudio(false, false, false, 0);
            BeginDrawing();
            if (currentScreen == COSMOX) {
                const bool leave = workshop.Frame(width, height);
                present();
                if (leave) openDeck();
                continue;
            }
            using Action = ArcadeHangar::Action;
            const auto action = hangar.Frame(flightDeck, workshop, width, height);
            present();
            const int hull = hangar.SelectedShip();
            switch (action) {
                case Action::Back:
                    SaveGameData();
                    currentScreen = MAIN_MENU;
                    break;
                case Action::Shipyard:
                    inShipyard = true;
                    flightDeck.OpenShipyard(hull);
                    currentScreen = FLIGHT_DECK;
                    break;
                case Action::Workshop:
                    if (workshop.Open(hull)) currentScreen = COSMOX;
                    else TraceLog(LOG_WARNING,"Could not open CosmoX for ship %d",hull);
                    break;
                case Action::History: currentScreen = RUN_HISTORY; break;
                case Action::Train:
                    wingMission::latch(nullptr);
                    arcade3d::prepare(flightDeck);
                    academy::start(hangar.SelectedLesson());
                    currentScreen = GAME;
                    break;
                case Action::CompareShips:
                case Action::Launch:
                    asteroidsMode = hangar.SelectedFlight() == ArcadeHangar::Flight::Asteroids;
                    wingLeaderChallenge = hangar.SelectedFlight() == ArcadeHangar::Flight::WingLeader;
                    classicRiftFight = hangar.SelectedFlight() == ArcadeHangar::Flight::Classic;
                    if (action == Action::CompareShips) {
                        shipSelection.SetInitialShip(hull, runDifficulty, wingLeaderChallenge ? hangar.WingMission() : nullptr);
                        currentScreen = SHIP_SELECTION;
                        break;
                    }
                    // The hangar has finished its departure. Follow the actual
                    // pilot ship into orbit, including a Wing Leader loaner.
                    wingMission::latch(wingLeaderChallenge ? hangar.WingMission() : nullptr);
                    asteroidsOn = true;
                    enemiesOn = !asteroidsMode;
                    ApplyDifficultySpawnSettings();
                    arcadeFlyby::select(flightDeck, player.starshipType);
                    arcade3d::prepare(flightDeck);
                    launchElapsed = 0;
                    currentScreen = ARCADE_LAUNCH;
                    break;
                case Action::None: break;
            }
            continue;
        }
        if (currentScreen == MAIN_MENU) {
            // This layout fills the window, including the space outside the playfield.
            SetMouseOffset(0, 0);
            SetMouseScale(1, 1);
            PlayMusic(MusicId::MENU);
            UpdateLegendaryDraftAudio(false);
            UpdateBoostAudio(false, false, false, 0);
            using Action = MainMenu::Action;
            const Action action = mainMenu.Update(command, width, height);
            if (action == Action::Quit) break;
            BeginDrawing();
            mainMenu.Draw(command, flightDeck, canvas, width, height);
            present();
            switch (action) {
                case Action::Intro:
                    opening = {};
                    currentScreen = INTRO;
                    break;
                case Action::Campaign: currentScreen = CAMPAIGN; break;
                case Action::Arcade: openDeck(); break;
                default: break;
            }
            continue;
        }
        SetMouseOffset(-left, -top);
        SetMouseScale(1.0f / scale, 1.0f / scale);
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
        bool leaveFlightDeck = false;
        if (currentScreen == FLIGHT_DECK) {
            leaveFlightDeck = flightDeck.Update();
            flightDeck.RenderPreviews();
        }
        auto selectionAction = ShipSelection::Action::None;
        if (currentScreen == SHIP_SELECTION) {
            selectionAction = shipSelection.Update();
            shipSelection.RenderPreviews(flightDeck);
        }
        gameCanvas::begin(canvas);
        ClearBackground({15, 15, 20, 255});

        const bool menuScreen = currentScreen != GAME && currentScreen != ASTEROIDS && currentScreen != FLIGHT_DECK
            && currentScreen != CAMPAIGN && currentScreen != ARCADE_LAUNCH;
        if (menuScreen) BeginMode2D({{}, {}, 0.0f, uiScale});
        switch (currentScreen) {
            case INTRO:
                PlayMusic(MusicId::MENU);
                if (opening.DrawFrame(GetFrameTime())) {
                    mainMenu.IntroFinished();
                    currentScreen = MAIN_MENU;
                }
                break;
            case CAMPAIGN: {
                PlayMusic(command.flying() ? MusicId::GAME : MusicId::MENU);
                const bool setup = command.inSetup();
                if (command.update(flightDeck)) {
                    mainMenu.ReturnFromCampaign(command);
                    currentScreen = MAIN_MENU;
                } else if (setup && !command.inSetup()) {
                    mainMenu.RememberSlot(command.slotIndex());
                }
                if (auto* profile = command.takeRaiderLaunch()) {
                    campaign::startRaiderHunt(*profile);
                    currentScreen = GAME;
                    game.Draw();
                } else command.draw(flightDeck);
                break;
            }
            case SHIP_SELECTION:
                PlayMusic(MusicId::MENU);
                shipSelection.Draw();
                if (selectionAction == ShipSelection::Action::Back) {
                    asteroidsMode = false;
                    wingLeaderChallenge = false;
                    openDeck();
                } else if (selectionAction == ShipSelection::Action::Launch) {
                    runDifficulty = shipSelection.GetDifficulty();
                    hangar.LaunchFromSelection(shipSelection.GetSelectedShip(), shipSelection.GetWingMission());
                    currentScreen = OPEN_DECK;
                }
                break;
            case ARCADE_LAUNCH:
                PlayMusic(MusicId::MENU);
                launchElapsed += std::min(.1f, GetFrameTime());
                arcadeFlyby::drawLaunch(launchElapsed);
                // Start the flight clock, radio and log only after the flyby.
                if (launchElapsed >= arcadeFlyby::duration || SkipLaunchPressed(launchElapsed)) {
                    game.InitGame();
                    currentScreen = asteroidsMode ? ASTEROIDS : GAME;
                    SaveGameData();
                }
                break;
            case GAME:
            case ASTEROIDS:
                game.Update();
                if (enemiesOn && !asteroidsMode && !academy::active()) {
                    auto cue = score::forWave(GetEnemyWave(), campaign::raiderHuntActive(), wingLeaderChallenge,
                                              GetRiftEncounterStatus(), game.cardDraftOpen,
                                              player.ship.allegiance, GetRiftRival());
                    if (game.gameOver) cue.part = score::Part::Clear;
                    PlayRiftMusic(cue, !game.gameOver && game.pauseMenuOpen);
                } else PlayMusic(MusicId::GAME);
                if (campaign::raiderHuntActive()) {
                    const bool done = campaign::updateRaiderOutcome(GetFrameTime());
                    game.Draw();
                    if (done) {
                        command.finishRaiderHunt(campaign::endRaiderHunt(game.returnToMainMenu));
                        currentScreen = CAMPAIGN;
                    }
                    break;
                }
                if (game.finalMoments == Game::FinalMoments::Requested) {
                    // The debrief stays live underneath the replay. Never substitute
                    // another recording if this flight was moved or removed.
                    if (replay.openDeath(PlaytestLogPath())) {
                        currentScreen = FINAL_MOMENTS;
                        game.finalMoments = Game::FinalMoments::Ready;
                    } else {
                        game.finalMoments = Game::FinalMoments::Unavailable;
                    }
                }
                if (!game.returnToMainMenu) game.Draw();
                else if (academy::active()) {
                    const int lesson = academy::lesson;
                    academy::leave();
                    hangar.OpenAcademy(player.starshipType, lesson);
                    currentScreen = OPEN_DECK;
                    SaveGameData();
                }
                else {
                    FinalizeRunCredits();
                    UpdateHighScores();
                    asteroidsMode = false;
                    wingLeaderChallenge = false;
                    FinishPlaytestLog(game.victory ? "victory" : "abandoned");
                    StopRadioVoice();
                    game.returnToMainMenu = false;
                    openDeck(true);
                    SaveGameData();
                }
                break;
            case FLIGHT_DECK:
                PlayMusic(MusicId::MENU);
                flightDeck.Draw();
                if (leaveFlightDeck) {
                    if (inShipyard) {
                        const int picked = flightDeck.PickedShip();
                        if (IsShipUnlocked(picked)) {
                            player.SetStarshipType(picked);
                            SaveGameData();
                        }
                        inShipyard = false;
                        openDeck();
                    } else currentScreen = MAIN_MENU;
                }
                break;
            case RUN_HISTORY:
                PlayMusic(MusicId::MENU);
                runHistoryScreen.Update();
                runHistoryScreen.Draw();
                if (BackPressed() || runHistoryScreen.BackClicked()) openDeck();
                break;
            case OPEN_DECK:
            case FINAL_MOMENTS:
            case COSMOX:
            case MAIN_MENU: break; // Drawn at the native window size above.
        }
        if (menuScreen) EndMode2D();

        const bool inFlight = (currentScreen == GAME || currentScreen == ASTEROIDS)
            && !game.pauseMenuOpen && !game.cardDraftOpen && !game.gameOver && !game.InVictorySequence();
        const bool showDraft = (currentScreen == GAME || currentScreen == ASTEROIDS)
            && game.cardDraftOpen && !game.pauseMenuOpen && !game.gameOver && !game.InVictorySequence();
        UpdateLegendaryDraftAudio(showDraft && IsLegendaryDraftOpen());
        if (currentScreen == GAME || currentScreen == ASTEROIDS)
            PauseRadioVoice(game.pauseMenuOpen || (game.cardDraftOpen && !game.InVictorySequence()));
        if (currentScreen == CAMPAIGN) command.updateAudio();
        else UpdateBoostAudio(inFlight, player.isBoosting, player.ship.boostStaller,
            player.ship.maxBoost > 0.0f ? player.ship.boostTimer / GetEffectiveBoostCapacity() : 0.0f);
        EndTextureMode();
        DrawTexturePro(canvas.texture,
            {0.0f, 0.0f, float(canvas.texture.width), -float(canvas.texture.height)},
            {float(left), float(top), screenWidth * scale, screenHeight * scale},
            {0.0f, 0.0f}, 0.0f, WHITE);
        if (showDraft) {
            // Draw after the point-filtered gameplay canvas so card text isn't enlarged twice.
            BeginScissorMode(left, top, int(screenWidth * scale), int(screenHeight * scale));
            const Camera2D ui{{float(left), float(top)}, {}, 0.0f, scale * uiScale};
            if (riftGear::choice.open()) {
                riftGear::drawFusionChoice(flightDeck, ui);
            } else {
                BeginMode2D(ui);
                DrawCardDraft();
                EndMode2D();
            }
            EndScissorMode();
        }
        present();
    }
    if (campaign::raiderHuntActive()) {
        // A closed window during the explosion is still a completed contract.
        if (game.gameOver) command.finishRaiderHunt(campaign::endRaiderHunt(false));
        else campaign::endRaiderHunt(true);
    }
    if (academy::active()) academy::leave();
    if (arcadeEntered) SaveGameData();
    workshop.Unload();
    hangar.Unload();
    CloseAudio();
    shipSelection.UnloadPreviews();
    mainMenu.Unload();
    command.unload();
    arcadeFlyby::unload();
    arcade3d::unload();
    flightDeck.Unload();
    UnloadArcadeFont();
    UnloadStarTexture();
    waveSky::unload();
    UnloadEffectTextures();
    UnloadAllTextures();
    UnloadRenderTexture(canvas);
    FinishPlaytestLog(currentScreen != CAMPAIGN && game.victory ? "victory" : "exit");
    CloseWindow();
    return 0;
}
