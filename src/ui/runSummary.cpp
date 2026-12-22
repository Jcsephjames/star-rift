#include "classicRift.hpp"
#include "arcadeText.hpp"
#include "arcadeCosmox.hpp"
#include "arcadeFlyby.hpp"
#include "arcadeInput.hpp"
#include "runSummary.hpp"
#include "pauseMenu.hpp"
#include "globals.hpp"
#include "game.hpp"
#include "gameCanvas.hpp"
#include "enemies.hpp"
#include "cardDraft.hpp"
#include "riftEquipment.hpp"
#include "runModifiers.hpp"
#include "metaProgression.hpp"
#include "shipSelection.hpp"
#include "uiHelpers.hpp"
#include "audio.hpp"
#include "asteroids.hpp"
#include "runHistory.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

extern Game game;

static int snapshotQuickPlay = 0;
static int snapshotRiftScore = 0;
static int snapshotAsteroids = 0;
static int snapshotShipHigh = 0;
static bool newGlobalAsteroidsRecord = false;
static bool newShipBest = false;
static bool newSurvivalRecord = false;
static bool newRiftScoreRecord = false;
static double summaryAnimStart = 0.0;
static bool summaryAnimStarted = false;
static int selectedAction = 0;
static bool viewingScore = false;

static constexpr Color summaryBackground{11, 21, 21, 255}, summaryCard{25, 39, 39, 255},
    summaryLine{58, 77, 74, 255}, summaryInk{244, 242, 229, 255}, summaryMuted{177, 193, 185, 255},
    summaryMint{132, 235, 212, 255}, summaryGold{247, 190, 105, 255}, summaryDamage{255, 135, 119, 255};
static constexpr int gap = 12, actionHeight = 56, bottomPadding = 28;
static constexpr int statsTop = 168, statHeight = 76, recordTop = statsTop + statHeight + 18;
static constexpr int topBorder = 3, headerDivider = 151, shipHalfWidth = 200;
static constexpr int upgradeColumns = 8, upgradeIconStep = 36, sectionPadding = 20;
static constexpr int equipmentHeaderHeight = 28;

static int EquipmentRowHeight(int count, EquipmentLayout layout) {
    // Allow room for earlier equipment without pushing the actions off screen.
    const bool compact = layout == EquipmentLayout::Debrief;
    return std::min(compact ? 58 : 80, (compact ? 288 : 320) / std::max(1, count));
}

static int UpgradeRows() {
    return (runMods.acquiredCount + upgradeColumns - 1) / upgradeColumns;
}

struct SummaryLayout {
    bool isRift = enemiesOn && !asteroidsMode;
    riftGear::PerformanceRows equipment;
    bool hasEquipment = isRift && equipment.count > 0;
    int panelWidth = hasEquipment ? uiWidth - 96 : 1120;
    int panelX = (uiWidth - panelWidth) / 2;
    int contentX = panelX + 32, contentWidth = panelWidth - 64;
    int buildWidth = hasEquipment ? upgradeColumns * upgradeIconStep + 2 * sectionPadding :
                     isRift ? (contentWidth - gap) / 2 : 0;
    int creditsWidth = hasEquipment ? 404 : isRift ? (contentWidth - gap) / 2 : contentWidth;
    int equipmentWidth = hasEquipment ? contentWidth - creditsWidth - buildWidth - 2 * gap : 0;
    int recordCount = int(newSurvivalRecord) + int(newRiftScoreRecord) + int(newGlobalAsteroidsRecord) + int(newShipBest);
    int sectionTop = recordTop + recordCount * 22;
    int equipmentHeight = 2 * sectionPadding + equipmentHeaderHeight +
                          equipment.count * EquipmentRowHeight(equipment.count, EquipmentLayout::Debrief);
    int buildHeight = std::clamp(74 + UpgradeRows() * upgradeIconStep + runMods.acquiredCount * 16, 212, 304);
    int sectionHeight = isRift ? std::max(buildHeight, equipmentHeight) : 152;
    int actionTop = sectionTop + sectionHeight + gap;
    int height = actionTop + actionHeight + bottomPadding;
    int top = (uiHeight - height) / 2;
};

static float SummaryEntrance() {
    return summaryAnimStarted ? fminf(float((GetTime() - summaryAnimStart) / 0.36), 1.0f) : 1.0f;
}

static void DrawSummaryStat(Rectangle rect, const char* label, const char* value) {
    DrawRectangleRec(rect, summaryCard);
    DrawArcadeText(label, int(rect.x) + 16, int(rect.y) + 12, 14, summaryMuted);
    int size = 27;
    while (size > 14 && ArcadeWidth(value, size) > rect.width - 32) --size;
    DrawArcadeText(value, int(rect.x) + 16, int(rect.y) + 33 + (27 - size) / 2, size, summaryInk);
}

static Rectangle SummaryAction(int index, int count) {
    const SummaryLayout layout;
    const float available = float(layout.contentWidth - (count - 1) * gap);
    // Give the longer labels room even on the narrower, no-equipment panel.
    constexpr float fourStops[] = {0, .18f, .44f, .74f, 1};
    const float left = count == 4 ? fourStops[index] : float(index) / count;
    const float right = count == 4 ? fourStops[index+1] : float(index+1) / count;
    return {layout.contentX + index * gap + available * left, float(layout.top + layout.actionTop),
            available * (right - left), actionHeight};
}

struct SummaryActions {
    const char* labels[4]{};
    int count = 0, score = -1, replay = -1;

    SummaryActions() {
        labels[count++] = game.victory ? "Play again" : "Retry run";
        if (currentRun.combat.enabled) {
            score = count;
            labels[count++] = "Score breakdown";
        }
        if (game.finalMoments != Game::FinalMoments::Hidden) {
            replay = count;
            labels[count++] = game.finalMoments == Game::FinalMoments::Unavailable ?
                              "Replay unavailable" : "Watch final moments";
        }
        labels[count++] = "Return to hangar";
    }
};

void InitRunSummarySnapshot() {
    selectedAction = 0;
    viewingScore = false;
    snapshotQuickPlay = highScoreQuickPlay;
    snapshotRiftScore = GetBestRiftScore();
    snapshotAsteroids = highScoreAsteroids;
    int shipIdx = player.starshipType;
    snapshotShipHigh = (shipIdx >= 0 && shipIdx < MAX_SHIPS) ? shipHighScores[shipIdx] : 0;
    newGlobalAsteroidsRecord = false;
    newShipBest = false;
    newSurvivalRecord = false;
    newRiftScoreRecord = false;
    summaryAnimStarted = false;
}

RiftRecords NewRiftRecords() {
    // The live clock and the wave-20 payout both update saved bests mid-run.
    // Compare with the records from launch, including for the final debrief.
    return {currentRun.score > snapshotRiftScore && currentRun.score == GetBestRiftScore(),
            int(currentRun.time) > snapshotQuickPlay};
}

void CaptureRunSummaryRecords() {
    selectedAction = 0;
    summaryAnimStart = GetTime();
    summaryAnimStarted = true;

    if (asteroidsMode) {
        newGlobalAsteroidsRecord = currentRun.score > snapshotAsteroids;
        int shipIdx = player.starshipType;
        if (shipIdx >= 0 && shipIdx < MAX_SHIPS) {
            newShipBest = currentRun.score > snapshotShipHigh;
        }
    } else if (enemiesOn && !wingLeaderChallenge) {
        const auto records = NewRiftRecords();
        newSurvivalRecord = records.time;
        newRiftScoreRecord = records.score;
    }
}

void UpdateRunSummary() {
    if (!game.IsRunSummaryReady()) return;
    if (viewingScore) {
        if (BackPressed() || ConfirmPressed() || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) viewingScore = false;
        return;
    }
    if (BackPressed() || IsKeyPressed(KEY_M)) {
        game.returnToMainMenu = true;
        return;
    }
    if (SummaryEntrance() < 1) return;

    const SummaryActions actions;
    int action = UpdateRunActions(selectedAction, actions.count, SummaryAction) ? selectedAction : -1;
    if (IsKeyPressed(KEY_R) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) action = 0;

    if (action < 0 || (action == actions.replay && game.finalMoments != Game::FinalMoments::Ready)) return;
    PlaySfx(SfxId::MENU_CONFIRM);
    if (action == 0) game.InitGame();
    else if (action == actions.score) viewingScore = true;
    else if (action == actions.replay) game.finalMoments = Game::FinalMoments::Requested;
    else game.returnToMainMenu = true;
}

void DrawEquipmentBreakdown(const riftGear::PerformanceRows& rows, int x, int top, int width, EquipmentLayout layout) {
    using namespace riftGear;
    const bool compact = layout == EquipmentLayout::Debrief;
    const int end = x + width;
    const int killsEdge = end - (compact ? 116 : 141);
    const int usesEdge = killsEdge - (compact ? 64 : 80);
    const int titleX = x + (compact ? 42 : 55);
    const int rowHeight = EquipmentRowHeight(rows.count, layout);
    const int rowsTop = top + (compact ? equipmentHeaderHeight : 36);
    const bool tight = rowHeight < 48;
    const int numberSize = tight ? 17 : compact ? 19 : 23;
    const Color rule = compact ? summaryLine : Color{68, 98, 106, 255};
    auto right = [](const char* text, int edge, int y, int size, Color colour) {
        DrawArcadeText(text, edge - ArcadeWidth(text, size), y, size, colour);
    };
    DrawArcadeText(compact ? "Equipment" : "EQUIPMENT", x, top, compact ? 19 : 16,
                   compact ? summaryGold : summaryMuted);
    const int labelY = top + (compact ? 4 : 0), labelSize = compact ? 13 : 15;
    right("USES", usesEdge, labelY, labelSize, summaryMuted);
    right("KILLS", killsEdge, labelY, labelSize, summaryMuted);
    right("HP RESTORED", end, labelY, labelSize, summaryMuted);
    for (int i = 0; i < rows.count; ++i) {
        const auto slot = rows.slot(i);
        const auto stats = performance(slot, rows.equipment);
        const int y = rowsTop + i * rowHeight;
        const bool fusion = validFusion(slot.fusion);
        const Color accent = !slot.rank ? summaryMuted : fusion ? summaryGold : summaryMint;
        DrawRectangle(x, y, width, 1, rule);
        DrawEquipmentSlotIcon(slot, {x + (compact ? 15.f : 22.f), y + rowHeight * .5f}, tight ? 23 : compact ? 27 : 34, accent);
        auto title = [&](const char* text, int offset, int size, Color colour) {
            while (size > 11 && ArcadeWidth(text, size) > usesEdge - titleX - (compact ? 52 : 76)) --size;
            DrawArcadeText(text, titleX, y + offset, size, colour);
        };
        const int mid = rowHeight / 2;
        title(name(slot), mid - (tight ? 14 : compact ? 20 : 23), tight ? 15 : compact ? 17 : 21, summaryInk);
        const char* level = !slot.rank ? "Earlier in run" :
                            fusion ? TextFormat("Fusion  ·  Lv %d + %d", slot.rank, slot.partner.rank) :
                                     TextFormat("Level %d", slot.rank);
        if (stats.scrap) level = TextFormat("%s  ·  +%d scrap", level, stats.scrap);
        title(level, mid + (tight ? 2 : compact ? 3 : 5), tight ? 12 : compact ? 14 : 16, accent);
        const int numberY = y + (rowHeight - numberSize) / 2;
        auto value = [&](int n, int edge) {
            right(n ? TextFormat("%d", n) : "—", edge, numberY, numberSize, n ? summaryInk : rule);
        };
        value(stats.uses, usesEdge);
        value(stats.kills, killsEdge);
        const char* hp = stats.restored <= 0 ? "—" : stats.restored < .5f ? "<1" : TextFormat("%.0f", stats.restored);
        right(hp, end, numberY, numberSize, stats.restored > 0 ? summaryMint : rule);
    }
}

static void DrawUpgradeRecap(int x, int startY, int width, int maxHeight) {
    DrawArcadeText("Build recap", x, startY, 19, summaryGold);
    int y = startY + 24;

    if (runMods.acquiredCount <= 0) {
        DrawArcadeText("No upgrades acquired", x, y, 14, summaryMuted);
        return;
    }

    constexpr int iconSize = 28;

    for (int i = 0; i < runMods.acquiredCount; i++) {
        int col = i % upgradeColumns;
        int row = i / upgradeColumns;
        float cx = x + col * upgradeIconStep + iconSize / 2.0f;
        float cy = y + row * upgradeIconStep + iconSize / 2.0f;

        Color rarityColor = GetUpgradeRarityColor(runMods.acquired[i].rarity);
        Rectangle badge = { cx - iconSize / 2.0f, cy - iconSize / 2.0f, (float)iconSize, (float)iconSize };
        DrawRectangleRounded(badge, 0.2f, 4, (Color){ 20, 22, 32, 200 });
        DrawRectangleRoundedLines(badge, 0.2f, 4, rarityColor);
        DrawUpgradeIcon(runMods.acquired[i].upgradeId, { cx, cy }, iconSize * 0.7f, rarityColor);
    }

    const int textY = y + UpgradeRows() * upgradeIconStep + 6;
    const int availableLines = (maxHeight - (textY - startY)) / 16;
    const int shown = runMods.acquiredCount <= availableLines ? runMods.acquiredCount : availableLines - 1;

    char line[128];
    for (int i = 0; i < shown; i++) {
        const char* title = GetUpgradeTitle(runMods.acquired[i].upgradeId);
        const char* rarityName = GetUpgradeRarityName(runMods.acquired[i].rarity);
        Color rarityColor = GetUpgradeRarityColor(runMods.acquired[i].rarity);
        snprintf(line, sizeof(line), "- %s (%s)", title, rarityName);
        int size = 13;
        while (size > 10 && ArcadeWidth(line, size) > width) --size;
        DrawArcadeText(line, x, textY + i * 16, size, rarityColor);
    }

    if (runMods.acquiredCount > shown) {
        snprintf(line, sizeof(line), "... +%d more", runMods.acquiredCount - shown);
        DrawArcadeText(line, x, textY + shown * 16, 13, summaryMuted);
    }
}

static void DrawCreditBreakdown(int x, int y, int width, bool isRift) {
    const auto& paid = lastRunCredits;
    if (!paid.total()) {
        DrawArcadeText("Run too short for credits", x, y, 14, summaryMuted);
        return;
    }

    auto amount = [&](int credits, int size, Color colour) {
        char value[16];
        FormatCreditsWithCommas(credits, value, sizeof(value));
        const char* text = TextFormat("+%s", value);
        DrawArcadeText(text, x + width - ArcadeWidth(text, size), y, size, colour);
    };
    auto row = [&](const char* label, const char* rate, int credits) {
        DrawArcadeText(label, x, y, 14, summaryInk);
        DrawArcadeText(rate, x + std::min(168, width * 2 / 5), y, 14, summaryMuted);
        amount(credits, 14, summaryInk);
        y += 20;
    };
    if (isRift) {
        row("Kills", TextFormat("%d per kill", RunCredits::perKill), paid.kills);
        char points[16];
        FormatCreditsWithCommas(RunCredits::pointsPerCredit, points, sizeof(points));
        row("Combat score", TextFormat("1 per %s points", points), paid.score);
    }
    const int scrapRate = isRift ? RunCredits::scrapPerCredit : RunCredits::asteroidScrapPerCredit;
    row("Total scrap", TextFormat("1 per %d scrap", scrapRate), paid.scrap);
    row("Time", TextFormat("1 per %d seconds", RunCredits::secondsPerCredit), paid.time);
    if (isRift) {
        const char* stage = wingLeaderChallenge ? "stage" : "wave";
        row(wingLeaderChallenge ? "Stage" : "Wave", TextFormat("%d per %s", RunCredits::perWave, stage), paid.wave);
    }
    if (paid.bonus) row(isRift ? "Victory bonus" : "100-clear bonus", "", paid.bonus);
    if (paid.topUp) row("Minimum payout", TextFormat("%d credits", RunCredits::minimum), paid.topUp);

    DrawLine(x, y + 1, x + width, y + 1, summaryLine);
    y += 9;
    DrawArcadeText("Total credits", x, y, 16, summaryMint);
    amount(paid.total(), 16, summaryMint);
}

static void DrawRecordCallouts(int y, int contentWidth) {
    bool hasCallout = newSurvivalRecord || newRiftScoreRecord || newGlobalAsteroidsRecord || newShipBest;
    if (!hasCallout) return;

    float pulse = 0.75f + 0.25f * sinf((float)GetTime() * 4.0f);
    Color calloutColor = {
        (unsigned char)(255 * pulse),
        (unsigned char)(210 * pulse),
        (unsigned char)(80 * pulse),
        255
    };

    const int cx = uiWidth / 2;
    char msg[80];

    if (newRiftScoreRecord) {
        const char* text = "NEW RIFT HIGH SCORE!";
        DrawArcadeText(text, cx - ArcadeWidth(text, 16) / 2, y, 16, calloutColor);
        y += 22;
    }
    if (newSurvivalRecord) {
        snprintf(msg, sizeof(msg), "NEW SURVIVAL RECORD!");
        DrawArcadeText(msg, cx - ArcadeWidth(msg, 16) / 2, y, 16, calloutColor);
        y += 22;
    }
    if (newGlobalAsteroidsRecord) {
        snprintf(msg, sizeof(msg), "NEW ASTEROIDS HIGH SCORE!");
        DrawArcadeText(msg, cx - ArcadeWidth(msg, 16) / 2, y, 16, calloutColor);
        y += 22;
    }
    if (newShipBest) {
        const ShipStats* ship = shipSelection.GetShip(player.starshipType);
        const char* shipName = ship ? ship->name.c_str() : "this ship";
        snprintf(msg, sizeof(msg), "NEW PERSONAL BEST ON %s!", shipName);
        int fontSize = ArcadeWidth(msg, 16) > contentWidth ? 14 : 16;
        DrawArcadeText(msg, cx - ArcadeWidth(msg, fontSize) / 2, y, fontSize, calloutColor);
    }
}

// Short challenges go straight to the debrief. Frame the winning hull and its
// CosmoX effect together between the title and the pilot's ship name.
static void DrawWinningShip(int panelY, float progress) {
    const Vector2 centre{uiWidth * .5f, panelY + (topBorder + headerDivider) * .5f};
    const float elapsed = float(GetTime() - summaryAnimStart);
    constexpr float pixels = uiScale / gameCanvas::divisor;
    BeginScissorMode(int((centre.x - shipHalfWidth) * pixels), int((panelY + topBorder) * pixels),
                     int(2 * shipHalfWidth * pixels), int((headerDivider - topBorder) * pixels));
    arcadeFlyby::drawCelebration(centre, .19f * progress, elapsed);
    EndMode2D();
    arcadeFlyby::drawShip(centre, 136.f, elapsed, true);
    BeginMode2D({{}, {}, 0, uiScale});
    EndScissorMode();
}

void DrawRunSummary() {
    if (!game.IsRunSummaryReady()) return;
    if (viewingScore) {
        DrawCombatBreakdown();
        return;
    }

    const float progress = SummaryEntrance();
    const float remaining = 1.0f - progress;
    const int slideOffset = int(24 * remaining * remaining);
    DrawRectangle(0, 0, uiWidth, uiHeight, Fade(Color{4, 10, 12, 222}, progress));

    const SummaryLayout layout;
    const bool isRift = layout.isRift;
    const int panelX = layout.panelX, panelWidth = layout.panelWidth;
    const int contentX = layout.contentX, contentWidth = layout.contentWidth;
    const bool completed = game.victory && !game.endlessMode && player.life > 0;
    const Color outcome = game.endlessMode ? summaryGold : completed ? summaryMint : summaryDamage;
    const int panelY = layout.top + slideOffset;
    const int kills = isRift ? currentRun.kills : 0;
    const int wave = wingLeaderChallenge ? (GetEnemyWave() == RIFT_WING_WAVE ? 2 : 1) : isRift ? GetEnemyWave() : 0;
    const int sprintTimeMs = asteroidsMode ? GetAsteroids100TimeMs() : 0;

    DrawRectangle(panelX, panelY, panelWidth, layout.height, summaryBackground);
    DrawRectangle(panelX, panelY, panelWidth, topBorder, outcome);
    const bool showShip = completed && !runMods.campaignHull;
    if (showShip) DrawWinningShip(panelY, progress);
    const ShipStats* ship = shipSelection.GetShip(player.starshipType);
    const char* mode = wingLeaderChallenge ? "WING LEADER CHALLENGE" : classicRiftFight ? "CLASSIC RIFT FIGHT" :
                       isRift ? "RIFT FIGHT" : "ASTEROIDS";
    DrawArcadeText(mode, contentX, panelY + 28, 16, summaryGold);
    DrawArcadeText(game.endlessMode ? "Survival ended" : completed ? "Victory" : "Run failed",
                   contentX, panelY + 54, 48, outcome);
    const char* detail = completed ? game.victoryMessage : game.deathCause.empty() ? "Ship lost" :
                         TextFormat("Cause of death  ·  %s", game.deathCause.c_str());
    DrawArcadeText(detail, contentX, panelY + 116, 19, summaryInk);
    const auto& nickname=arcadeCosmox::nickname(player.starshipType);
    const char* shipName = !runMods.campaignHull && !nickname.empty() ? nickname.c_str() :
                           ship ? ship->name.c_str() : "Unknown ship";
    int nameSize = 19;
    while (showShip && nameSize > 12 && ArcadeWidth(shipName, nameSize) > contentWidth / 2 - shipHalfWidth) --nameSize;
    // The victory radio call occupies the upper right on tall debriefs.
    const int nameY = showShip ? std::max(panelY + 66, 130) : panelY + 28;
    DrawArcadeText(shipName, contentX + contentWidth - ArcadeWidth(shipName, nameSize), nameY, nameSize, summaryMuted);
    const char* milestone = game.endlessMode ? "Flagship defeated · Survival reached" :
                            sprintTimeMs > 0 ? "Sector secured · 100 asteroids cleared" : nullptr;
    if (milestone) {
        DrawArcadeText(milestone, contentX + contentWidth - ArcadeWidth(milestone, 17),
                       panelY + 118, 17, summaryMint);
    }

    DrawRectangle(contentX, panelY + headerDivider, contentWidth, 1, summaryLine);
    int y = panelY + statsTop;

    char clock[24], scrap[16], points[16];
    FormatRunClock(currentRun.time, clock, sizeof(clock));
    FormatCreditsWithCommas(currentRun.totalScrap, scrap, sizeof(scrap));
    FormatCreditsWithCommas(currentRun.score, points, sizeof(points));
    const int statCount = isRift ? 6 : 5;
    const float cardWidth = float(contentWidth - (statCount - 1) * gap) / statCount;
    int stat = 0;
    auto drawStat = [&](const char* label, const char* value) {
        DrawSummaryStat({contentX + stat * (cardWidth + gap), float(y), cardWidth, statHeight}, label, value);
        ++stat;
    };
    if (isRift) {
        drawStat("SCORE", points);
        drawStat("PEAK MULTIPLIER", TextFormat("×%d", currentRun.combat.peak));
        drawStat("TIME", clock);
        drawStat(wingLeaderChallenge ? "STAGE" : "WAVE",
                 wingLeaderChallenge ? (wave == 2 ? "Ace" : "Squadrons") : TextFormat("%d", wave));
        drawStat("KILLS", TextFormat("%d", kills));
        drawStat("TOTAL SCRAP", scrap);
    } else {
        drawStat("SCORE", points);
        drawStat("TOTAL SCRAP", scrap);
        drawStat("TIME", clock);
        char sprint[24], best[24];
        FormatSprintTime(sprintTimeMs, sprint, sizeof(sprint));
        FormatSprintTime(GetAsteroids100Best(runDifficulty), best, sizeof(best));
        drawStat("FIRST 100", sprintTimeMs > 0 ? sprint : TextFormat("%d / %d", GetAsteroidsCleared(), ASTEROIDS_SPRINT_CLEARS));
        drawStat(TextFormat("BEST 100 · %s", GetDifficultyName(runDifficulty)), best);
    }

    DrawRecordCallouts(panelY + recordTop, contentWidth);
    y = panelY + layout.sectionTop;
    const int sectionHeight = layout.sectionHeight;
    const int buildX = contentX + contentWidth - layout.buildWidth;
    const int equipmentX = contentX + layout.creditsWidth + gap;
    DrawRectangle(contentX, y, layout.creditsWidth, sectionHeight, summaryCard);
    if (layout.hasEquipment) DrawRectangle(equipmentX, y, layout.equipmentWidth, sectionHeight, summaryCard);
    if (isRift) DrawRectangle(buildX, y, layout.buildWidth, sectionHeight, summaryCard);
    y += sectionPadding;
    const int leftCol = contentX + sectionPadding;
    DrawArcadeText(game.endlessMode ? "Credits earned at wave 20" : "Credits earned",
                   leftCol, y, 19, summaryGold);
    const int creditTableWidth = isRift ? layout.creditsWidth : (contentWidth - gap) / 2;
    DrawCreditBreakdown(leftCol, y + 28, creditTableWidth - 2 * sectionPadding, isRift);

    if (layout.hasEquipment) {
        DrawEquipmentBreakdown(layout.equipment, equipmentX + sectionPadding, y, layout.equipmentWidth - 2 * sectionPadding,
                               EquipmentLayout::Debrief);
    }
    if (isRift) {
        DrawUpgradeRecap(buildX + sectionPadding, y, layout.buildWidth - 2 * sectionPadding, sectionHeight - 2 * sectionPadding);
    }

    const SummaryActions actions;
    for (int i = 0; i < actions.count; ++i) {
        Rectangle button = SummaryAction(i, actions.count);
        button.y += slideOffset;
        const bool active = i == selectedAction;
        const bool disabled = i == actions.replay && game.finalMoments == Game::FinalMoments::Unavailable;
        const Color accent = disabled ? summaryMuted : summaryGold;
        DrawRectangleRec(button, active ? accent : summaryCard);
        int size = 24;
        while (size > 14 && ArcadeWidth(actions.labels[i], size) > button.width - 64) --size;
        DrawArcadeText(actions.labels[i], int(button.x) + 18, int(button.y) + (actionHeight - size) / 2, size,
                       active ? summaryBackground : disabled ? summaryMuted : summaryInk);
        if (active && !disabled) DrawArcadeText("→", int(button.x + button.width) - 40, int(button.y) + 16, 24, summaryBackground);
    }
}
