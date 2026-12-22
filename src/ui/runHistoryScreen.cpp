#include "arcadeInput.hpp"
#include "arcadeButtons.hpp"
#include "audio.hpp"
#include "runHistoryScreen.hpp"
#include "globals.hpp"
#include "shipSelection.hpp"
#include "cardDraft.hpp"
#include "metaProgression.hpp"
#include "uiHelpers.hpp"
#include <algorithm>
#include <cstdio>

namespace {
constexpr int panelWidth = 900, panelHeight = 430, panelX = (uiWidth-panelWidth)/2, panelY = 100;
constexpr int listX = panelX + 16, listY = panelY + 56, rowHeight = 28;
constexpr int visibleRows = (panelHeight - 108) / rowHeight;
constexpr int detailX = panelX + panelWidth / 2 + 8, detailY = listY;
constexpr int detailWidth = panelWidth / 2 - 24;
constexpr Rectangle detailToggle{detailX + detailWidth - 180, detailY - 5, 180, 26};
Rectangle tabBounds(RunHistoryMode mode) {
    constexpr int width = 180, gap = 12;
    return {uiWidth/2.f + (mode == RunHistoryMode::RIFT ? -width-gap/2 : gap/2), panelY+12, width, 32};
}
Rectangle rowBounds(int row) {
    return {listX - 6, float(listY + 26 + row * rowHeight), panelWidth/2 - 20, rowHeight};
}
int firstRow(int selected) { return selected < visibleRows ? 0 : selected - visibleRows + 1; }

void drawBossHistory(const RiftBossHistory& history) {
    int y = detailY + 30;
    auto drawLine = [&](const char* text, Color color) {
        int size = 17;
        while (size > 11 && ArcadeWidth(text, size) > detailWidth) --size;
        DrawArcadeText(text, detailX, y, size, color);
        y += 20;
    };
    const auto& cause = history.causeOfDeath;
    const auto& killer = history.killerBoss;
    constexpr Color fatal{255, 160, 140, 255};
    if (!killer.empty()) {
        // A regular fighter can share the boss's hull name.
        const auto& hit = cause.empty() ? killer : cause;
        drawLine(TextFormat("Fatal boss hit  ·  %s", hit.c_str()), fatal);
    } else if (!cause.empty()) {
        drawLine(TextFormat("Fatal hit  ·  %s", cause.c_str()), fatal);
    }
    if (!history.bossDuringDeath.empty() && history.bossDuringDeath != history.killerBoss)
        drawLine(TextFormat("You were fighting %s", history.bossDuringDeath.c_str()), LIGHTGRAY);

    if (history.bosses.empty()) {
        drawLine(history.causeOfDeath.empty() ? "No boss details recorded." : "No bosses encountered.", LIGHTGRAY);
        return;
    }

    const int fought = detailX + 157, kills = detailX + 239, other = detailX + 328;
    const int lifetime = detailX + detailWidth;
    auto right = [&](const char* text, int end, int size, Color color) {
        DrawArcadeText(text, end - ArcadeWidth(text, size), y, size, color);
    };
    y += 4;
    DrawArcadeText("This run", detailX, y, 15, GOLD);
    right("All runs", lifetime, 15, SKYBLUE);
    y += 17;
    DrawArcadeText("Boss", detailX, y, 14, LIGHTGRAY);
    right("Fought", fought, 14, LIGHTGRAY);
    right("Your kills", kills, 14, LIGHTGRAY);
    right("Other kills", other, 14, LIGHTGRAY);
    right("You vs boss", lifetime, 14, SKYBLUE);
    y += 18;
    DrawLine(detailX, y, detailX + detailWidth, y, Color{70, 70, 90, 255});
    y += 4;
    const int step = std::min(43, (panelY + panelHeight - 10 - y) / int(history.bosses.size()));
    const int size = std::min(17, step - 1);
    for (const auto& boss : history.bosses) {
        int nameSize = size;
        while (nameSize > 11 && ArcadeWidth(boss.name.c_str(), nameSize) > 119) --nameSize;
        DrawArcadeText(boss.name.c_str(), detailX, y, nameSize, WHITE);
        if (step >= 35 && !boss.pilot.empty())
            DrawArcadeText(boss.pilot.c_str(), detailX, y + 17, 14, LIGHTGRAY);
        right(TextFormat("%d", boss.encountered), fought, size, LIGHTGRAY);
        right(TextFormat("%d", boss.defeated), kills, size, boss.defeated ? GREEN : LIGHTGRAY);
        right(TextFormat("%d", boss.destroyedByOther), other, size, boss.destroyedByOther ? ORANGE : LIGHTGRAY);
        const auto* record = GetRiftBossRecord(boss.name);
        const char* score = record ? TextFormat("%d – %d", record->defeated, record->killedPlayer) : "—";
        int scoreSize = size;
        while (scoreSize > 11 && ArcadeWidth(score, scoreSize) > lifetime - other - 8) --scoreSize;
        right(score, lifetime, scoreSize, SKYBLUE);
        y += step;
    }
}
}

bool RunHistoryScreen::BackClicked() const { return arcadeButtons::clicked(arcadeButtons::back); }

RunHistoryScreen::RunHistoryScreen() : activeTab(RunHistoryMode::RIFT), selectedIndex(0) {}

void RunHistoryScreen::FormatPlayTime(float seconds, char* buffer, size_t bufferSize) {
    int totalSec = (int)seconds;
    int mins = totalSec / 60;
    int secs = totalSec % 60;
    if (mins > 0) {
        snprintf(buffer, bufferSize, "%dm %ds", mins, secs);
    } else {
        snprintf(buffer, bufferSize, "%ds", secs);
    }
}

void RunHistoryScreen::Update() {
    const auto oldTab = activeTab;
    const int oldIndex = selectedIndex;
    if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT)
        || arcadeButtons::clicked(tabBounds(RunHistoryMode::RIFT)))
        activeTab = RunHistoryMode::RIFT;
    else if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)
             || arcadeButtons::clicked(tabBounds(RunHistoryMode::ASTEROIDS)))
        activeTab = RunHistoryMode::ASTEROIDS;

    const int count = GetRunHistoryCount(activeTab);
    if (oldTab != activeTab || count <= 0) selectedIndex = 0;
    else {
        if (selectedIndex >= count) selectedIndex = count - 1;
        if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN))
            selectedIndex = (selectedIndex + 1) % count;
        else if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_UP))
            selectedIndex = (selectedIndex + count - 1) % count;
        else if (arcadeButtons::pointing()) {
            const int start = firstRow(selectedIndex);
            for (int i = 0; i < visibleRows && start + i < count; ++i)
                if (arcadeButtons::hovered(rowBounds(i))) selectedIndex = start + i;
        }
    }
    if (activeTab == RunHistoryMode::RIFT && count > 0 &&
        (ConfirmPressed() || arcadeButtons::clicked(detailToggle))) {
        showBosses = !showBosses;
        PlaySfx(SfxId::MENU_NAVIGATE);
    } else if (oldTab != activeTab || oldIndex != selectedIndex) PlaySfx(SfxId::MENU_NAVIGATE);
}

void RunHistoryScreen::DrawTabs() const {
    auto drawTab = [&](const char* label, RunHistoryMode mode) {
        const bool active = activeTab == mode;
        const Rectangle tab = tabBounds(mode);
        const bool hovered = arcadeButtons::hovered(tab);
        const Color bg = active ? Color{40, 60, 90, 255} : Color{30, 30, 42, 255};
        const Color border = active ? YELLOW : hovered ? LIGHTGRAY : Color{70, 70, 90, 255};
        DrawRectangleRounded(tab, 0.15f, 4, bg);
        DrawRectangleRoundedLines(tab, 0.15f, 4, border);
        DrawText(label, int(tab.x + (tab.width - MeasureText(label, 16)) / 2), int(tab.y) + 8, 16, active ? WHITE : LIGHTGRAY);
    };
    drawTab("RIFT RUNS", RunHistoryMode::RIFT);
    drawTab("ASTEROIDS", RunHistoryMode::ASTEROIDS);
}

void RunHistoryScreen::DrawRunList() const {
    const int count = GetRunHistoryCount(activeTab);
    DrawText("Recent Runs", listX, listY, 16, YELLOW);
    if (activeTab == RunHistoryMode::RIFT && GetBestRiftScore() > 0) {
        char best[24];
        FormatCreditsWithCommas(GetBestRiftScore(), best, sizeof(best));
        const char* label = TextFormat("Rift best  %s pts", best);
        DrawText(label, panelX + panelWidth/2 - 16 - MeasureText(label, 14), listY + 1, 14, GOLD);
    }

    if (count <= 0) {
        DrawText("No runs recorded yet.", listX, listY + 30, 14, GRAY);
        if (activeTab == RunHistoryMode::RIFT) {
            DrawText("Complete a Rift Fight to log history.", listX, listY + 50, 14, DARKGRAY);
        } else {
            DrawText("Complete an Asteroids run to log history.", listX, listY + 50, 14, DARKGRAY);
        }
        return;
    }

    const int scrollOffset = firstRow(selectedIndex);
    for (int i = 0; i < visibleRows; i++) {
        int entryIndex = scrollOffset + i;
        if (entryIndex >= count) break;

        bool selected = (entryIndex == selectedIndex);
        const auto bounds = rowBounds(i);

        if (selected) {
            DrawRectangleRec(bounds, (Color){ 40, 60, 90, 180 });
        }

        char line[96];
        if (activeTab == RunHistoryMode::RIFT) {
            const RiftRunEntry* entry = GetRiftRunHistoryEntry(entryIndex);
            if (!entry) continue;

            const ShipStats* ship = shipSelection.GetShip(entry->shipType);
            const char* shipName = ship ? ship->name.c_str() : "Unknown";
            char result[32];
            if (entry->peakMultiplier) {
                char points[24];
                FormatCreditsWithCommas(entry->score, points, sizeof(points));
                snprintf(result, sizeof(result), "%s pts", points);
            } else {
                snprintf(result, sizeof(result), "%d %s", entry->kills, entry->kills == 1 ? "kill" : "kills");
            }
            const char* stage = entry->wingLeaderChallenge ? "Wing Leader" :
                                TextFormat(entry->classic ? "Classic W%d" : "W%d", entry->wave);
            snprintf(line, sizeof(line), "#%d  %s  %s  %s%s", entryIndex + 1, shipName, stage, result,
                     entry->victory ? "  VICTORY" : "");
        } else {
            const AsteroidsRunEntry* entry = GetAsteroidsRunHistoryEntry(entryIndex);
            if (!entry) continue;

            const ShipStats* ship = shipSelection.GetShip(entry->shipType);
            const char* shipName = ship ? ship->name.c_str() : "Unknown";
            snprintf(line, sizeof(line), "#%d  %s  %d pts%s", entryIndex + 1, shipName, entry->score,
                     entry->victory ? "  SECTOR SECURED" : "");
        }

        int size = 14;
        while (size > 10 && MeasureText(line, size) > bounds.width - 12) --size;
        DrawText(line, listX, int(bounds.y) + (rowHeight - size) / 2, size, selected ? WHITE : LIGHTGRAY);
    }
}

void RunHistoryScreen::DrawRiftDetails() const {
    int count = GetRunHistoryCount(RunHistoryMode::RIFT);

    DrawText(showBosses && count ? TextFormat("Bosses  ·  Run #%d", selectedIndex + 1) : "Run Details",
             detailX, detailY, 16, YELLOW);

    if (count <= 0 || selectedIndex < 0 || selectedIndex >= count) {
        return;
    }

    const RiftRunEntry* entry = GetRiftRunHistoryEntry(selectedIndex);
    if (!entry) return;

    arcadeButtons::draw(detailToggle, TextFormat("%s   %s", ArcadePad() >= 0 ? PAD_SOUTH_TEXT : "Enter",
                        showBosses ? "Run Details" : "Bosses"), GOLD, 15);
    if (showBosses) {
        drawBossHistory(entry->bossHistory);
        return;
    }

    const ShipStats* ship = shipSelection.GetShip(entry->shipType);
    const char* shipName = ship ? ship->name.c_str() : "Unknown";

    char timeStr[32];
    FormatPlayTime(entry->timeSeconds, timeStr, sizeof(timeStr));

    int y = detailY + 28;
    const int lineHeight = 22;
    char line[128];

    snprintf(line, sizeof(line), "Run #%d  (%s)", selectedIndex + 1, selectedIndex == 0 ? "Latest" : "Older");
    DrawText(line, detailX, y, 14, GOLD);
    if (entry->peakMultiplier) {
        char points[24];
        FormatCreditsWithCommas(entry->score, points, sizeof(points));
        snprintf(line, sizeof(line), "%s pts   |   Peak ×%d", points, entry->peakMultiplier);
        DrawText(line, detailX + detailWidth - MeasureText(line, 14), y, 14, GOLD);
    }
    y += lineHeight + 4;

    snprintf(line, sizeof(line), entry->classic ? "Classic Rift Fight   |   %s" : "Ship: %s", shipName);
    DrawText(line, detailX, y, 14, WHITE);
    y += lineHeight;

    if (entry->wingLeaderChallenge) {
        snprintf(line, sizeof(line), "%s   |   Kills: %d   |   Scrap: %d",
                 entry->wave == 2 ? "Ace stage" : "Squadron stage", entry->kills, entry->scrap);
    } else {
        snprintf(line, sizeof(line), "Wave: %d   |   Kills: %d   |   Scrap: %d", entry->wave, entry->kills, entry->scrap);
    }
    DrawText(line, detailX, y, 14, WHITE);
    y += lineHeight;

    if (entry->victory) {
        DrawText(entry->wingLeaderChallenge ? "Result: VICTORY — Wing Leader defeated" :
                 "Result: VICTORY — Flagship destroyed", detailX, y, 14, (Color){ 120, 255, 160, 255 });
        y += lineHeight;
    }

    snprintf(line, sizeof(line), "Time: %s   |   Credits: +%d", timeStr, entry->creditsEarned);
    DrawText(line, detailX, y, 14, WHITE);
    y += lineHeight + 8;

    DrawLine(detailX, y, detailX + detailWidth, y, (Color){ 70, 70, 90, 255 });
    y += 10;

    DrawText("Upgrades:", detailX, y, 14, LIGHTGRAY);
    y += 22;

    if (entry->upgradeCount <= 0) {
        DrawText("None acquired", detailX, y, 14, DARKGRAY);
        return;
    }

    const int iconSize = 24;
    const int iconGap = 6;
    const int iconsPerRow = detailWidth / (iconSize + iconGap);
    float iconStartX = (float)detailX;
    float iconY = (float)y;

    for (int i = 0; i < entry->upgradeCount; i++) {
        int col = i % iconsPerRow;
        int row = i / iconsPerRow;
        float cx = iconStartX + col * (iconSize + iconGap) + iconSize / 2.0f;
        float cy = iconY + row * (iconSize + iconGap) + iconSize / 2.0f;

        Color rarityColor = GetUpgradeRarityColor(entry->upgrades[i].rarity);
        Rectangle badge = { cx - iconSize / 2.0f, cy - iconSize / 2.0f, (float)iconSize, (float)iconSize };
        DrawRectangleRounded(badge, 0.2f, 4, (Color){ 20, 22, 32, 200 });
        DrawRectangleRoundedLines(badge, 0.2f, 4, rarityColor);
        DrawUpgradeIcon(entry->upgrades[i].upgradeId, { cx, cy }, iconSize * 0.7f, rarityColor);
    }

    int upgradeTextY = y + ((entry->upgradeCount + iconsPerRow - 1) / iconsPerRow) * (iconSize + iconGap) + 8;
    int maxUpgradeLines = ((panelY + panelHeight) - upgradeTextY - 36) / 16;
    if (maxUpgradeLines < 1) maxUpgradeLines = 1;

    for (int i = 0; i < entry->upgradeCount && i < maxUpgradeLines; i++) {
        const char* title = GetUpgradeTitle(entry->upgrades[i].upgradeId);
        const char* rarityName = GetUpgradeRarityName(entry->upgrades[i].rarity);
        Color rarityColor = GetUpgradeRarityColor(entry->upgrades[i].rarity);
        snprintf(line, sizeof(line), "- %s (%s)", title, rarityName);
        DrawText(line, detailX, upgradeTextY + i * 16, 13, rarityColor);
    }

    if (entry->upgradeCount > maxUpgradeLines) {
        snprintf(line, sizeof(line), "... +%d more", entry->upgradeCount - maxUpgradeLines);
        DrawText(line, detailX, upgradeTextY + maxUpgradeLines * 16, 13, DARKGRAY);
    }
}

void RunHistoryScreen::DrawAsteroidsDetails() const {
    int count = GetRunHistoryCount(RunHistoryMode::ASTEROIDS);

    DrawText("Run Details", detailX, detailY, 16, YELLOW);

    const int recordsY = panelY + panelHeight - 76;
    DrawText("Best 100-clear times", detailX, recordsY, 14, YELLOW);
    for (int i = 0; i < RIFT_DIFFICULTY_COUNT; ++i) {
        const auto difficulty = static_cast<RiftDifficulty>(i);
        char best[24];
        FormatSprintTime(GetAsteroids100Best(difficulty), best, sizeof(best));
        DrawArcadeText(TextFormat("%s  %s", GetDifficultyName(difficulty), best),
                       detailX + i * 142, recordsY + 23, 14, LIGHTGRAY);
    }

    if (count <= 0 || selectedIndex < 0 || selectedIndex >= count) {
        return;
    }

    const AsteroidsRunEntry* entry = GetAsteroidsRunHistoryEntry(selectedIndex);
    if (!entry) return;

    const ShipStats* ship = shipSelection.GetShip(entry->shipType);
    const char* shipName = ship ? ship->name.c_str() : "Unknown";

    char timeStr[32];
    FormatPlayTime(entry->timeSeconds, timeStr, sizeof(timeStr));

    int y = detailY + 28;
    const int lineHeight = 22;
    char line[128];

    snprintf(line, sizeof(line), "Run #%d  (%s)", selectedIndex + 1, selectedIndex == 0 ? "Latest" : "Older");
    DrawText(line, detailX, y, 14, GOLD);
    y += lineHeight + 4;

    snprintf(line, sizeof(line), "Ship: %s", shipName);
    DrawText(line, detailX, y, 14, WHITE);
    y += lineHeight;

    snprintf(line, sizeof(line), "Score: %d   |   Scrap: %d", entry->score, entry->scrap);
    DrawText(line, detailX, y, 14, WHITE);
    y += lineHeight;

    if (entry->sprintTimeMs > 0) {
        char sprint[24];
        FormatSprintTime(entry->sprintTimeMs, sprint, sizeof(sprint));
        DrawText(TextFormat("First 100 clears: %s", sprint), detailX, y, 14, (Color){120, 255, 160, 255});
        y += lineHeight;
    } else if (entry->victory) {
        DrawText("Result: SECTOR SECURED", detailX, y, 14, (Color){ 120, 255, 160, 255 });
        y += lineHeight;
    }

    snprintf(line, sizeof(line), "Time: %s   |   Credits: +%d", timeStr, entry->creditsEarned);
    DrawText(line, detailX, y, 14, WHITE);
    y += lineHeight + 8;

    DrawLine(detailX, y, detailX + detailWidth, y, (Color){ 70, 70, 90, 255 });
    y += 14;

    DrawText("Classic survival mode — no draft upgrades.", detailX, y, 14, DARKGRAY);
}

void RunHistoryScreen::Draw() const {
    const char* title = "RUN HISTORY";
    const int titleSize = 32;
    DrawText(title, uiWidth / 2 - MeasureText(title, titleSize) / 2, 40, titleSize, (Color){ 210, 170, 110, 255 });

    DrawCreditsBadge(uiWidth - 180, 12, 18);

    arcadeButtons::drawBack(GOLD);
    constexpr Rectangle panel{panelX, panelY, panelWidth, panelHeight};

    DrawRectangleRounded(panel, 0.05f, 8, (Color){ 25, 25, 35, 240 });
    DrawRectangleRoundedLines(panel, 0.05f, 8, WHITE);

    DrawTabs();

    DrawLine(panelX + panelWidth / 2.0f, panelY + 52.0f, panelX + panelWidth / 2.0f, panelY + panelHeight - 12.0f,
             (Color){ 70, 70, 90, 255 });

    DrawRunList();

    if (activeTab == RunHistoryMode::RIFT) {
        DrawRiftDetails();
    } else {
        DrawAsteroidsDetails();
    }
}
