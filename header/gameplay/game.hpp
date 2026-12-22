#pragma once
#include "background.hpp"
#include "waveBackground.hpp"
#include "combatScore.hpp"
#include "player.hpp"
#include "laser.hpp"
#include "ship.hpp"
#include "overlay.hpp"
#include "radio.hpp"
#include "riftVictory.hpp"
#include <string>

class Player;
extern Player player;

class Game {
public:
    enum class FinalMoments { Hidden, Ready, Requested, Unavailable };
    FinalMoments finalMoments = FinalMoments::Hidden;
    bool gameOver = false;
    bool victory = false;
    bool endlessMode = false;
    bool returnToMainMenu = false;
    bool cardDraftOpen = false;
    bool pauseMenuOpen = false;
    bool runCreditsFinalized = false;
    char victoryMessage[128] = { 0 };
    std::string deathCause;
    int score = 0;
    int kills = 0;
    int totalScrap = 0; // All credited pickups this run, including bonuses.
    int draftScrap = 0; // Only this balance pays for cards.
    float time = 0;
    arcade::CombatScore combat;
    void InitGame();
    void Update();
    void Draw();
    void RecordDeathCause(std::string cause, Vector2 asteroidNormal);
    bool IsRunSummaryReady() const { return gameOver && !DeathAnimating(); }
    void FinishHuntRadio(bool facingVex);
    void TriggerVictory(const char* message = nullptr);
    void OnRiftFlagshipDefeated(ShipAllegiance fleet, float repair);
    bool InVictorySequence() const { return victoryScene.active(); }
    void UpdateVictorySequence(float dt, bool advance);
    void TimerLogic(float deltaTime);
    Game();
private:
    static constexpr float deathDuration = 1.1f;
    float deathElapsed = deathDuration;
    float deathTurnRate = 0.0f;
    Vector2 deathImpactNormal{};
    bool DeathAnimating() const { return deathElapsed < deathDuration; }
    float DeathBurstTime() const;
    bool BeginArcadeDeath();
    void UpdateDeathAnimation(float deltaTime);
    void UpdateFlight(float deltaTime, bool hunt);

    double launchSignalAt = -10;
    riftVictory::Sequence victoryScene;
    float flagshipRepair = 0, hullBeforeRepair = 0;
    Stars stars;
    waveSky::Sequence backdrop;
    Radio radio;
};

