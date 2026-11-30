#include "arcadeText.hpp"
#include "bombs.hpp"
#include "uiHelpers.hpp"
#include "raylib.h"
#include "overlay.hpp"
#include "globals.hpp"
#include "game.hpp"
#include "ship.hpp"
#include "player.hpp"
#include "enemies.hpp"
#include "asteroids.hpp"
#include "runModifiers.hpp"
#include "cardDraft.hpp"
#include <cstdio>

HealthBar::HealthBar(Vector2 pos, OverlaySize overlaySize)
    : position(pos), size(overlaySize) {
    switch (size) {
        case OverlaySize::SMALL:
            width = 100;
            backWidth = 110;
            height = 10;
            backHeight = 14;
            position = {gameWidth - width - 20 , gameHeight - height - 10}; // Position at bottom right
            break;
        case OverlaySize::MEDIUM:
            width = 200;
            backWidth = 210;
            height = 20;
            backHeight = 24;
            position = {gameWidth - width - 20 , gameHeight - height - 10}; // Position at bottom right
            break;
        case OverlaySize::LARGE:
            width = 300;
            backWidth = 310;
            height = 30;
            backHeight = 34;
            position = {gameWidth - width - 20 , gameHeight - height - 10}; // Position at bottom right
            break;
    }
    cornerRadius = 45;
}

BoostBar::BoostBar(Vector2 pos, OverlaySize overlaySize)
{
    position = pos;
    size = overlaySize;
    switch (size) {
        case OverlaySize::SMALL:
            width = 50;
            backWidth = 60;
            height = 8;
            backHeight = 12;
            position = {gameWidth - width - 20 , gameHeight - height - 10 - 10 - 20};  // Position at bottom right
            break;
        case OverlaySize::MEDIUM:
            width = 100;
            backWidth = 110;
            height = 16;
            backHeight = 20;
            position = {gameWidth - width - 20 , gameHeight - height - 10 - 10 - 20};  // Position at bottom right
            break;
        case OverlaySize::LARGE:
            width = 200;
            backWidth = 210;
            height = 24;
            backHeight = 30;
            position = {gameWidth - width - 20 , gameHeight - height - 10 - 10 - 20}; // Position at bottom right
            break;
    }
    cornerRadius = 45;
}

LaserBar::LaserBar(Vector2 pos, OverlaySize overlaySize)
{
    position = pos;
    size = overlaySize;
    switch (size) {
        case OverlaySize::SMALL:
            width = 50;
            backWidth = 60;
            height = 8;
            backHeight = 12;
            position = {gameWidth - width - 20 , gameHeight - height - 10 - 10 - 5 - 20};  // Position at bottom right
            break;
        case OverlaySize::MEDIUM:
            width = 100;
            backWidth = 110;
            height = 16;
            backHeight = 20;
            position = {gameWidth - width - 20 , gameHeight - height - 10 - 10 - 5 - 40};  // Position at bottom right
            break;
        case OverlaySize::LARGE:
            width = 200;
            backWidth = 210;
            height = 24;
            backHeight = 30;
            position = {gameWidth - width - 20 , gameHeight - height - 10 - 10 - 5 - 20}; // Position at bottom right
            break;
    }
    cornerRadius = 45;
}
DirectionPointer::DirectionPointer(Vector2 pos, OverlaySize overlaySize, Color col)
    : position(pos), size(overlaySize), color(col)
{
    // Initialize your points relative to (0,0) origin — example arrow pointing UP:
    point1 = {0, -32 + 10};   // tip of arrow
    point2 = {-15, 0 + 10};   // bottom left
    point3 = {15, 0 + 10};    // bottom right
    position = {static_cast<float>( gameWidth - 60 ), static_cast<float> (gameHeight - 110)};
    // If you want, adjust points based on overlaySize here (optional)
}

ScoreDisplay::ScoreDisplay(Vector2 pos, OverlaySize overlaySize)
{
    position = pos;
    size = overlaySize;
    switch (size) {
        case OverlaySize::SMALL:
            width = 100;
            height = 20;
            break;
        case OverlaySize::MEDIUM:
            width = 150;
            height = 30;
            break;
        case OverlaySize::LARGE:
            width = 200;
            height = 40;
            break;
    }
    position.x = 10; // Position at top left
    position.y = 10; // Position at top left
}
static void FormatOverlayMinutesSeconds(float seconds, char* buffer, size_t bufferSize) {
    int totalSec = (int)seconds;
    if (totalSec < 0) totalSec = 0;
    snprintf(buffer, bufferSize, "%d:%02d", totalSec / 60, totalSec % 60);
}

static void FormatOverlayScore(int value, char* buffer, size_t bufferSize) {
    char raw[16];
    snprintf(raw, sizeof(raw), "%d", value);

    size_t rawLen = 0;
    while (raw[rawLen] != '\0') rawLen++;

    size_t commaCount = rawLen > 3 ? (rawLen - 1) / 3 : 0;
    size_t outLen = rawLen + commaCount;
    if (outLen + 1 > bufferSize) {
        snprintf(buffer, bufferSize, "%d", value);
        return;
    }

    size_t outIdx = outLen;
    buffer[outIdx] = '\0';
    for (size_t i = 0; i < rawLen; i++) {
        buffer[--outIdx] = raw[rawLen - 1 - i];
        if (i % 3 == 2 && i + 1 < rawLen) {
            buffer[--outIdx] = ',';
        }
    }
}

void ScoreDisplay::Draw(int score) const
{
    Color backboxColor = { 35, 35, 35, 150 };
    DrawRectangle(position.x, position.y, width, height, backboxColor);
    DrawArcadeText(TextFormat("Score: %d", score), position.x + 10, position.y + 5, 20, WHITE);
}

void ScoreDisplay::DrawWithGoals(int score, float timeSeconds, int clears) const
{
    const int mainFontSize = 20;
    const int milestoneFontSize = 14;
    const float milestoneRowHeight = 18.0f;
    Color backboxColor = { 35, 35, 35, 150 };

    char timeCurrent[16];
    char timeGoal[16];
    char scoreCurrent[16];
    char scoreGoal[16];
    FormatOverlayMinutesSeconds(timeSeconds, timeCurrent, sizeof(timeCurrent));
    FormatOverlayMinutesSeconds(ASTEROIDS_VICTORY_TIME_SEC, timeGoal, sizeof(timeGoal));
    FormatOverlayScore(score, scoreCurrent, sizeof(scoreCurrent));
    FormatOverlayScore(ASTEROIDS_VICTORY_SCORE, scoreGoal, sizeof(scoreGoal));

    const char* milestone = TextFormat(
        "%s / %s · %s / %s · %d / %d",
        timeCurrent, timeGoal,
        scoreCurrent, scoreGoal,
        clears, ASTEROIDS_VICTORY_CLEARS
    );

    float boxWidth = (float)ArcadeWidth(milestone, milestoneFontSize) + 20.0f;
    if (boxWidth < width) boxWidth = width;
    float boxHeight = height + milestoneRowHeight;

    DrawRectangle(position.x, position.y, boxWidth, boxHeight, backboxColor);
    DrawArcadeText(TextFormat("Score: %d", score), position.x + 10, position.y + 5, mainFontSize, WHITE);

    int milestoneX = position.x + 10;
    int milestoneY = position.y + (int)height - 2;
    DrawArcadeText(milestone, milestoneX, milestoneY, milestoneFontSize, (Color){ 120, 125, 140, 220 });
}

KillsDisplay::KillsDisplay(Vector2 pos, OverlaySize overlaySize)
{
    position = pos;
    size = overlaySize;
    switch (size) {
        case OverlaySize::SMALL:
            width = 120;
            height = 20;
            break;
        case OverlaySize::MEDIUM:
            width = 170;
            height = 30;
            break;
        case OverlaySize::LARGE:
            width = 220;
            height = 40;
            break;
    }
    position.x = 10;
    position.y = 10;
}

void KillsDisplay::Draw(int kills) const
{
    Color backboxColor = { 35, 35, 35, 150 };
    DrawRectangle(position.x, position.y, width, height, backboxColor);
    DrawArcadeText(TextFormat("Kills: %d", kills), position.x + 10, position.y + 5, 20, WHITE);
}
TimeDisplay::TimeDisplay(Vector2 pos, OverlaySize overlaySize)
{
    position = pos;
    size = overlaySize;
    switch (size) {
        case OverlaySize::SMALL:
            width = 100;
            height = 20;
            break;
        case OverlaySize::MEDIUM:
            width = 150;
            height = 30;
            break;
        case OverlaySize::LARGE:
            width = 200;
            height = 40;
            break;
    }
    position.x = 10;
    position.y = pos.y > 0.0f ? pos.y : height + 20.0f;
}
void TimeDisplay::Draw(float time) const{
    Color backboxColor = { 35, 35, 35, 150 }; // Semi-transparent black background
    char clock[24];
    FormatRunClock(time, clock, sizeof(clock));
    const char* text = TextFormat("Time: %s", clock);
    DrawRectangle(position.x, position.y, fmaxf(width, ArcadeWidth(text, 20) + 20.0f), height, backboxColor);
    DrawArcadeText(text, position.x + 10, position.y + 5, 20, WHITE);
}

WaveDisplay::WaveDisplay(Vector2 pos, OverlaySize overlaySize)
{
    position = pos;
    size = overlaySize;
    switch (size) {
        case OverlaySize::SMALL:
            width = 100;
            height = 20;
            break;
        case OverlaySize::MEDIUM:
            width = 130;
            height = 30;
            break;
        case OverlaySize::LARGE:
            width = 160;
            height = 40;
            break;
    }
    position.x = 10;
    position.y = 50;
}

void WaveDisplay::Draw(int wave) const
{
    const int x = int(position.x);
    const int y = int(position.y);
    const Color accent = IsAsteroidFieldWave() ? Color{164, 203, 255, 255} : GOLD;
    DrawRectangleRounded({float(x), float(y), 214, 72}, 0.15f, 5, {19, 25, 40, 225});
    const char* label = IsAsteroidFieldWave() ? TextFormat("WAVE %d / FIELD", wave) : TextFormat("WAVE %d", wave);
    DrawArcadeText(label, x + 10, y + 6, 19, accent);
    if (IsBossEncounter()) {
        DrawArcadeText(wave == RIFT_FINALE_WAVE ? "Defeat the Death Star" : "Defeat the boss", x + 10, y + 31, 15, RAYWHITE);
    } else {
        const int next = wave + 1;
        const char* nextType = next == RIFT_BOSS_WAVE ? "Boss" : next == RIFT_FINALE_WAVE ? "Finale" : "Wave";
        const char* timer = TextFormat("%s %d in %ds", nextType, next, int(ceilf(GetWaveTimeRemaining())));
        DrawArcadeText(timer, x + 10, y + 31, 15, RAYWHITE);
    }
    DrawRectangle(x + 10, y + 56, 194, 6, {54, 61, 81, 255});
    DrawRectangle(x + 10, y + 56, int(194 * GetWaveProgress()), 6, accent);
}

ScrapDisplay::ScrapDisplay(Vector2 pos, OverlaySize overlaySize)
{
    position = pos;
    size = overlaySize;
    switch (size) {
        case OverlaySize::SMALL:
            width = 120;
            height = 20;
            break;
        case OverlaySize::MEDIUM:
            width = 150;
            height = 30;
            break;
        case OverlaySize::LARGE:
            width = 180;
            height = 40;
            break;
    }
    position.x = (float)gameWidth - width - 10.0f;
    position.y = 10.0f;
}

void ScrapDisplay::Draw(int scrap) const
{
    Color backboxColor = { 35, 35, 35, 150 };
    const bool hasDraft = enemiesOn && !asteroidsMode;
    const int target = GetNextDraftScrapTarget();
    const char* label = hasDraft
        ? TextFormat("Scrap: %d / %d", scrap, target)
        : TextFormat("Scrap: %d", scrap);
    const float boxWidth = fmaxf(width, ArcadeWidth(label, 20) + 20.0f);
    const float x = gameWidth - boxWidth - 10.0f;
    DrawRectangle(x, position.y, boxWidth, height + (hasDraft ? 7 : 0), backboxColor);
    DrawArcadeText(label, x + 10, position.y + 5, 20, {210, 170, 110, 255});
    if (hasDraft && target > 0) {
        const float fraction = fminf(1.0f, fmaxf(0.0f, float(scrap) / target));
        const int w = int(boxWidth) - 20;
        DrawRectangle(int(x) + 10, int(position.y + height), w, 3, {72, 61, 46, 255});
        DrawRectangle(int(x) + 10, int(position.y + height), int(w * fraction), 3, GOLD);
    }
    DrawBombHud(x, position.y + height + (hasDraft ? 7 : 0) + 5, boxWidth, height);
}

void HealthBar::Draw(float lifebar) const
{
    float filledWidth = width * lifebar;
    DrawRectangleRounded({position.x, position.y, backWidth, backHeight},
                         cornerRadius / width, 0, DARKGRAY); // background
    DrawRectangleRounded({position.x + ((backWidth - width)/2)/2 ,
                         position.y + ((backHeight - height)/2)/2 ,
                         (backWidth - width)/2 + filledWidth,
                         (backHeight - height)/2 + height},
                         cornerRadius / width, 0, MAROON); // health
}
void BoostBar::Draw(float boostbar, bool isStalled) const
{
    float filledBoost = width * boostbar;
    float time = GetTime();
    Color barColor = isStalled ? (fmod(time * 4, 2) < 1 ? RED : MAROON) : GREEN;

    DrawRectangleRounded(
        {position.x, position.y, backWidth, backHeight},
        cornerRadius / width, 0, DARKGRAY); // background

    DrawRectangleRounded(
        {position.x + ((backWidth - width) / 2) / 2,
         position.y + ((backHeight - height) / 2) / 2,
         (backWidth - width) / 2 + filledBoost,
         (backHeight - height) / 2 + height},
        cornerRadius / width, 0, barColor); // boost bar

}
void LaserBar::Draw(float timeSinceLastShot, float shotCooldown) const
{
    float filledWidth = ((timeSinceLastShot / shotCooldown)) * width;
    DrawRectangleRounded({position.x, position.y, backWidth, backHeight},
                         cornerRadius / width, 0, DARKGRAY); // background
    DrawRectangleRounded({position.x + ((backWidth - width) / 2) / 2,
                         position.y + ((backHeight - height) / 2) / 2,
                         (backWidth - width) / 2 + filledWidth,
                         (backHeight - height) / 2 + height},
                         cornerRadius / width, 0, BLUE); // laser bar
}
void DirectionPointer::Draw(float direction) const {
    // Convert direction to radians
    float rad = direction * (PI / 180.0f);

    auto RotatePoint = [rad](Vector2 p) -> Vector2 {
        return Vector2{
            p.x * cosf(rad) - p.y * sinf(rad),
            p.x * sinf(rad) + p.y * cosf(rad)
        };
    };
    // Rotate your stored points around origin
    Vector2 rPoint1 = RotatePoint(point1);
    Vector2 rPoint2 = RotatePoint(point2);
    Vector2 rPoint3 = RotatePoint(point3);

    // Translate rotated points to arrow position
    rPoint1.x += position.x;
    rPoint1.y += position.y;

    rPoint2.x += position.x;
    rPoint2.y += position.y;

    rPoint3.x += position.x;
    rPoint3.y += position.y;

    DrawTriangle(rPoint1, rPoint2, rPoint3, color);
}

// You can move this health bar outside to be used across frames
static DirectionPointer directionPointer({50, 50}, OverlaySize::MEDIUM, RED);
static ScoreDisplay scoreDisplay({10, 10}, OverlaySize::MEDIUM);
static KillsDisplay killsDisplay({10, 10}, OverlaySize::MEDIUM);
static WaveDisplay waveDisplay({10, 50}, OverlaySize::MEDIUM);
static TimeDisplay timeDisplay({10, 128}, OverlaySize::MEDIUM);
static ScrapDisplay scrapDisplay({0, 10}, OverlaySize::MEDIUM);


struct HudMeterMotion {
    float shown = 0.0f;
    float linger = 0.0f;

    void Update(bool active, float dt) {
        linger = active ? 1.4f : fmaxf(0.0f, linger - dt);
        const float step = dt * 4.5f;
        shown = linger > 0.0f ? fminf(1.0f, shown + step) : fmaxf(0.0f, shown - step);
    }
};

static HudMeterMotion boostMotion, hullMotion;
static float previousHull = 1.0f;

void InitGameOverlay() {
    boostMotion = {};
    hullMotion = {};
    previousHull = 1.0f;
}

static void DrawSlidingMeter(Rectangle track, float ratio, Color accent, bool vertical) {
    ratio = fminf(1.0f, fmaxf(0.0f, ratio));
    DrawRectangleRounded(track, 0.45f, 8, {25, 34, 52, 242});
    DrawRectangleRoundedLines(track, 0.45f, 8, {92, 111, 142, 245});
    Rectangle fill = {track.x + 4, track.y + 4, track.width - 8, track.height - 8};
    if (vertical) {
        fill.y += fill.height * (1.0f - ratio);
        fill.height *= ratio;
    } else {
        fill.width *= ratio;
    }
    if (fill.width >= 1 && fill.height >= 1) DrawRectangleRounded(fill, 0.42f, 8, accent);
    if (!vertical) {
        constexpr int size = 20;
        const char* percent = TextFormat("%d%%", int(roundf(ratio * 100)));
        const int x = int(track.x + (track.width - ArcadeWidth(percent, size)) / 2);
        const int y = int(track.y + (track.height - size) / 2);
        DrawArcadeText(percent, x + 1, y + 1, size, {20, 19, 32, 220});
        DrawArcadeText(percent, x, y, size, WHITE);
    }
}

void DrawGameOverlay(const Player& player, float life, float boost, bool isStalled, int score, int scrap, float time)
{
    constexpr int margin = 14;
    const bool live = !game.pauseMenuOpen && !game.cardDraftOpen && !game.gameOver;
    const float dt = live ? GetFrameTime() : 0.0f;
    if (live) {
        boostMotion.Update(!IsBoostDisabled() && (player.isBoosting || isStalled || boost < 0.999f), dt);
        hullMotion.Update(fabsf(life - previousHull) > 0.0001f || life <= 0.35f, dt);
        previousHull = life;
    }
    if (boostMotion.shown > 0.0f) {
        constexpr int width = 38, height = 248;
        const float t = boostMotion.shown;
        const float x = gameWidth - (width + margin) * t * t * (3.0f - 2.0f * t);
        DrawSlidingMeter({x, (gameHeight - height) / 2.0f, width, height}, boost,
            isStalled || boost < 0.25f ? Color{255, 167, 75, 255} : Color{100, 231, 255, 255}, true);
    }
    {
        constexpr int fullWidth = 300;
        constexpr float height = 46.0f * 0.75f;
        const float t = hullMotion.shown;
        const float eased = t * t * (3.0f - 2.0f * t);
        const float compactWidth = ArcadeWidth(TextFormat("%d%%", int(roundf(fminf(1.0f, fmaxf(0.0f, life)) * 100))), 20) + 20.0f;
        const float width = compactWidth + (fullWidth - compactWidth) * eased;
        const float y = gameHeight - height - margin;
        DrawSlidingMeter({(gameWidth - width) / 2.0f, y, width, height}, life, {229, 74, 105, 255}, false);
    }

    if (runMods.pickupShield > 0.0f) {
        const char* shield = TextFormat("SHIELD %.0f", ceilf(runMods.pickupShield));
        DrawArcadeText(shield, (gameWidth - ArcadeWidth(shield, 16)) / 2, gameHeight - 72, 16, SKYBLUE);
    }

    if (asteroidsMode) {
        scoreDisplay.DrawWithGoals(score, time, GetAsteroidsCleared());
        scrapDisplay.Draw(scrap);
        timeDisplay.Draw(time);
    } else if (enemiesOn) {
        killsDisplay.Draw(score);
        waveDisplay.Draw(GetEnemyWave());
        DrawRiftEncounterHud(!game.cardDraftOpen && !game.pauseMenuOpen && !game.gameOver);
        scrapDisplay.Draw(scrap);
        timeDisplay.Draw(time);
        if (game.endlessMode) {
            const char* endlessLabel = "ENDLESS";
            int labelWidth = ArcadeWidth(endlessLabel, 12);
            DrawArcadeText(endlessLabel, gameWidth - labelWidth - 14, 88, 12, (Color){ 255, 210, 80, 255 });
        }
    }
    if ((!player.bellowY) && (directionPointerOn)) {
        directionPointer.Draw(player.direction);
    }
    if (player.bellowY && !yWrapping) {
        const char* warning = "Return to the rift!";
        const int fontSize = 24;
        const int textWidth = ArcadeWidth(warning, fontSize);
        const int x = gameWidth / 2 - textWidth / 2;
        const int y = 94;

        float pulse = 0.75f + 0.25f * sinf((float)GetTime() * 5.0f);
        Color warnColor = {
            (unsigned char)(255 * pulse),
            (unsigned char)(60 * pulse),
            (unsigned char)(60 * pulse),
            255
        };

        DrawRectangle(x - 14, y - 8, textWidth + 28, fontSize + 16, (Color){ 25, 0, 0, 190 });
        DrawArcadeText(warning, x, y, fontSize, warnColor);
    }
    if (debugging){

        if (debugTimer >= 10.0f) {
            printf("Player direction: %.2f\n", player.direction);
            debugTimer = 0.0f; // Reset timer
        } else {
            debugTimer += GetFrameTime();
        }
    }
}