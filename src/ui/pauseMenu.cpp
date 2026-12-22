#include "classicRift.hpp"
#include "academy.hpp"
#include "pauseMenu.hpp"
#include "raiderHunt.hpp"
#include "campaign.hpp"
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include "audio.hpp"
#include "globals.hpp"
#include "metaProgression.hpp"
#include "uiHelpers.hpp"

namespace {
enum class Page { Pause, Controls, Score, Leave };
Page page = Page::Pause;
int selected = 0;

constexpr int width = 484, left = (uiWidth - width) / 2;
constexpr int rowHeight = 62, rowStep = 70, margin = 28;
int leaveIndex() { return currentRun.combat.enabled ? 3 : 2; }
int panelTop() { return (uiHeight - 344 - (page == Page::Pause && currentRun.combat.enabled ? rowStep : 0)) / 2; }

int rowCount() { return page == Page::Leave ? 2 : leaveIndex() + 1; }
Rectangle row(int index, int) {
    return {left + margin, float(panelTop() + 110 + index * rowStep), width - margin * 2, rowHeight};
}
}

bool UpdateRunActions(int& selection, int count, Rectangle (*bounds)(int, int)) {
    int step = MenuVerticalStep();
    if (!step) {
        const bool prev = IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
        const bool next = IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
        step = int(next) - int(prev);
    }
    const Vector2 mouse{GetMouseX() / uiScale, GetMouseY() / uiScale};
    const Vector2 delta = GetMouseDelta();
    const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    int hovered = -1;
    for (int i = 0; i < count; ++i) {
        if (CheckCollisionPointRec(mouse, bounds(i, count))) hovered = i;
    }
    const int old = selection;
    if (hovered >= 0 && click) selection = hovered;
    else if (step) selection = (selection + count + step) % count;
    else if (hovered >= 0 && (delta.x || delta.y)) selection = hovered;
    if (selection != old) PlaySfx(SfxId::MENU_NAVIGATE);
    return ConfirmPressed() || (click && hovered >= 0);
}

void InitPauseMenu() {
    game.pauseMenuOpen = false;
}

void OpenPauseMenu() {
    selected = 0;
    page = Page::Pause;
    game.pauseMenuOpen = true;
}

void UpdatePauseMenu() {
    const bool back = PausePressed() || BackPressed();
    const bool controls = IsKeyPressed(KEY_C) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP);
    const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (page == Page::Controls || page == Page::Score) {
        if (controls || back || ConfirmPressed() || click) page = Page::Pause;
        return;
    }
    if (back) {
        if (page == Page::Leave) {
            page = Page::Pause;
            selected = leaveIndex();
        } else game.pauseMenuOpen = false;
        return;
    }
    if (page == Page::Pause && controls) {
        page = Page::Controls;
        return;
    }

    if (!UpdateRunActions(selected, rowCount(), row)) return;
    PlaySfx(SfxId::MENU_CONFIRM);
    if (page == Page::Leave) {
        if (selected == 0) {
            page = Page::Pause;
            selected = leaveIndex();
        } else {
            game.returnToMainMenu = true;
            game.pauseMenuOpen = false;
        }
    } else if (selected == 0) game.pauseMenuOpen = false;
    else if (selected == 1) page = Page::Controls;
    else if (selected != leaveIndex()) page = Page::Score;
    else {
        // The confirm row never overlaps the Leave run row, even on a double-click.
        page = Page::Leave;
        selected = 0;
    }
}

void DrawCombatBreakdown() {
    const auto& combat = currentRun.combat;
    constexpr Color ink{11,21,21,255}, card{25,39,39,255}, paper{244,242,229,255},
                    muted{177,193,185,255}, mint{132,235,212,255}, gold{247,190,105,255};
    constexpr int w = 1140, h = 608, x = (uiWidth-w)/2, y = (uiHeight-h)/2;
    constexpr int start = x + 32, end = x + w - 32, how = start + 172;
    constexpr int base = end - 242, count = end - 144;
    auto right = [](const char* text, int edge, int top, int size, Color colour) {
        DrawArcadeText(text, edge - ArcadeWidth(text,size), top, size, colour);
    };
    DrawRectangle(0,0,uiWidth,uiHeight,{4,10,12,206});
    DrawRectangle(x,y,w,h,ink);
    DrawRectangle(x,y,w,3,gold);
    DrawArcadeText("COMBAT SCORE",start,y+25,16,gold);
    char points[24];
    FormatCreditsWithCommas(currentRun.score,points,sizeof(points));
    DrawArcadeText(points,start,y+49,36,paper);
    right(TextFormat("Multiplier ×%d     ·     Peak ×%d",combat.multiplier,combat.peak),end,y+47,23,mint);
    DrawArcadeText("Each bonus raises your multiplier before it pays out, up to ×5. A hull hit costs one level.",
                   start,y+99,17,muted);
    DrawArcadeText("AWARD",start,y+148,14,gold);
    DrawArcadeText("HOW TO EARN IT",how,y+148,14,gold);
    right("BASE",base,y+148,14,gold);
    right("COUNT",count,y+148,14,gold);
    right("POINTS",end,y+148,14,gold);
    for (int i=0; i<arcade::CombatScore::Count; ++i) {
        const auto& rule = combat.rules[i];
        const auto& earned = combat.totals[i];
        const int top = y + 175 + i*45;
        if (!(i%2)) DrawRectangle(start-12,top,w-40,44,card);
        DrawArcadeText(rule.label,start,top+13,16,earned.count ? mint : paper);
        DrawArcadeText(rule.condition,how,top+13,16,paper);
        right(TextFormat("%d",rule.base),base,top+13,16,muted);
        right(TextFormat("%d",earned.count),count,top+13,16,paper);
        FormatCreditsWithCommas(earned.points,points,sizeof(points));
        right(points,end,top+13,16,earned.count ? mint : muted);
    }
    DrawRectangle(start,y+h-63,end-start,1,{58,77,74,255});
    DrawArcadeText("Shields protect your multiplier. Repairs cannot restore a lost wave bonus.",start,y+h-42,16,muted);
    right(ArcadePad() >= 0 ? PAD_SOUTH_TEXT "  Back" : "Enter  /  Esc  ·  Back",end,y+h-42,16,gold);
}

void DrawPauseMenu() {
    if (!game.pauseMenuOpen) return;
    if (page == Page::Score) {
        DrawCombatBreakdown();
        return;
    }
    if (page == Page::Controls) {
        if (campaign::raiderHuntActive()) campaign::drawCampaignControls(campaign::raiderFlight().factionId(),true);
        else DrawControlsOverlay("");
        return;
    }

    constexpr Color ink{11, 21, 21, 255}, paper{236, 237, 216, 255}, gold{247, 190, 105, 255};
    const bool leave = page == Page::Leave;
    const int top = panelTop();
    DrawRectangle(0, 0, uiWidth, uiHeight, {4, 10, 12, 176});
    DrawRectangle(left, top, width, 134 + rowCount() * rowStep, ink);
    const bool hunt = campaign::raiderHuntActive();
    DrawArcadeText(academy::active() ? "FLIGHT ACADEMY" : hunt ? "RAIDER HUNT" : asteroidsMode ? "ASTEROIDS" : wingLeaderChallenge ? "WING LEADER CHALLENGE" :
                   classicRiftFight ? "CLASSIC RIFT FIGHT" : "RIFT FIGHT", left + margin, top + 23, 16, gold);
    DrawArcadeText(leave ? (academy::active() ? "Leave this lesson?" : "Leave this run?") : "Paused", left + margin, top + 50, 34, paper);

    const char* options[] = {"Resume", "Controls", academy::active() ? "Leave lesson" : currentRun.combat.enabled ? "Score breakdown" : "Leave run", "Leave run"};
    const char* confirm[] = {"Cancel", academy::active() ? "Return to Academy" : hunt ? "Leave without rewards" : "Return to Arcade"};
    for (int i = 0; i < rowCount(); ++i) {
        const Rectangle rect = row(i, rowCount());
        const bool active = i == selected;
        DrawRectangleRec(rect, active ? gold : Color{25, 39, 39, 255});
        DrawArcadeText(leave ? confirm[i] : options[i], int(rect.x) + 20, int(rect.y) + 18, 24, active ? ink : paper);
        if (active) DrawArcadeText("→", int(rect.x + rect.width) - 45, int(rect.y) + 18, 24, ink);
    }
}
