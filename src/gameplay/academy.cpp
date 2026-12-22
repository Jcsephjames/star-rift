#include "academy.hpp"
#include "arcadeInput.hpp"
#include "arcadeText.hpp"
#include "audio.hpp"
#include "cardDraft.hpp"
#include "classicRift.hpp"
#include "difficulty.hpp"
#include "enemies.hpp"
#include "globals.hpp"
#include "pauseMenu.hpp"
#include "pickups.hpp"
#include "riftEquipment.hpp"
#include "runModifiers.hpp"
#include "scrap.hpp"
#include <algorithm>
#include <cmath>

namespace academy {
namespace {
struct Assignment {
    int hull;
    RiftDifficulty difficulty;
    bool asteroids, enemies, asteroidFlight, challenge, classic;
};
Assignment home{};

struct LessonState {
    int step = 0;
    float progress = 0;
    float elapsed = 0;
    bool passed = false;
    int selection = 0;
};
LessonState state{};
constexpr int steps[count] = {4, 4, 1, 3, 3, 1};
constexpr float turnGoal = 60.f, thrustGoal = .65f;
constexpr Vector2 repairPoint{1120, 295};
constexpr Vector2 scrapPoints[] = {{1330, 590}, {860, 725}};
constexpr auto shield = riftGear::Kind::Shield;
constexpr Color paper{236, 242, 229, 255}, ink{10, 22, 26, 247}, mint{112, 233, 211, 255};
constexpr Color gold{248, 195, 111, 255}, muted{178, 203, 206, 255};

void finish(bool passed) {
    state.passed = passed;
    state.elapsed = 0;
    game.gameOver = true;
    if (passed) completedLessons |= 1u << lesson;
    PlaySfx(passed ? SfxId::UPGRADE_SELECT : SfxId::GAME_OVER);
}

void advance() {
    ++state.step;
    state.progress = state.elapsed = 0;
    PlaySfx(SfxId::MENU_CONFIRM);
}

void supplyPickup() {
    // Replace expired pickups in the same place so a missed pass is recoverable.
    if (!state.step) {
        if (!NearestRepairPickup(player.position, gameWidth))
            SpawnHealthPickup(repairPoint, 30, {});
    } else if (currentRun.draftScrap < SCRAP_PER_DRAFT && !NearestScrapPickup(player.position, gameWidth)) {
        const int amount = SCRAP_PER_DRAFT / 2;
        SpawnScrapPickup(scrapPoints[currentRun.draftScrap >= amount], amount, {}, "academy", "Training crate");
    }
}

bool hasNext() { return state.passed && lesson < Final; }
int actions() { return hasNext() ? 3 : 2; }
Rectangle actionBounds(int index, int rows) {
    return {uiWidth*.5f - 254, uiHeight*.5f + 88 - rows*32.f + index*64.f, 508, 56};
}
} // namespace

void start(int index) {
    if (index < 0 || index >= count) return;
    // Retries and "Next lesson" must retain the original hangar assignment.
    if (!active()) home = {player.starshipType, runDifficulty, asteroidsOn, enemiesOn,
                           asteroidsMode, wingLeaderChallenge, classicRiftFight};
    lesson = Lesson(index);
    state = {};
    wrapped = leaderDefeated = upgradeChosen = false;
    evasion = tailHits = 0;
    runDifficulty = RiftDifficulty::RIFT;
    asteroidsMode = wingLeaderChallenge = classicRiftFight = asteroidsOn = false;
    enemiesOn = true;
    player.SetStarshipType(0);
    game.InitGame();
    if (lesson == Salvage) {
        player.life = player.maxHealth - 30;
        supplyPickup();
    }
    if (lesson == Engineering) riftGear::equip(shield, 1);
}

void leave() {
    if (!active()) return;
    lesson = count;
    InitCardDraft();
    InitRunModifiers();
    riftGear::reset(false);
    game.returnToMainMenu = game.gameOver = game.pauseMenuOpen = game.cardDraftOpen = false;
    asteroidsMode = home.asteroidFlight;
    wingLeaderChallenge = home.challenge;
    classicRiftFight = home.classic;
    asteroidsOn = home.asteroids;
    enemiesOn = home.enemies;
    runDifficulty = home.difficulty;
    player.SetStarshipType(home.hull);
}

void fail() {
    player.life = 0;
    finish(false);
}

void update(float dt) {
    if (game.cardDraftOpen) return;
    state.elapsed += dt;
    switch (lesson) {
        case FirstFlight:
            if (state.step == 0) {
                state.progress += std::abs(player.rotationRate)*dt/turnGoal;
                if (state.progress >= 1) advance();
            } else if (state.step < 3) {
                if (state.step == 1 ? player.isBoosting : player.isBraking) state.progress += dt/thrustGoal;
                if (state.progress >= 1) {
                    advance();
                    wrapped = false;
                }
            } else if (wrapped) {
                // Give the pilot time to see the ship emerge on the far side.
                state.progress += dt/.65f;
                if (state.progress >= 1) finish(true);
            }
            break;
        case Evasive: {
            const float charge = player.ship.boostTimer/GetEffectiveBoostCapacity();
            if (state.step < 2) {
                if (evasion == (state.step == 0 ? -1 : 1)) advance();
                evasion = 0;
            } else if (state.step == 2) {
                state.progress = (1.f - charge)/.65f;
                if (player.isBoosting && charge <= .35f) advance();
            } else {
                state.progress = charge;
                if (!player.ship.boostStaller && charge >= .999f) finish(true);
            }
            break;
        }
        case Target:
            if (tailHits) finish(true);
            break;
        case Salvage:
            if (!state.step && player.life >= player.maxHealth) advance();
            if (state.step == 1) {
                state.progress = float(currentRun.totalScrap)/SCRAP_PER_DRAFT;
                if (upgradeChosen) advance();
            }
            if (state.step < 2) supplyPickup();
            else if (state.elapsed >= 1.25f) finish(true);
            break;
        case Engineering:
            if (state.step == 0) {
                if (riftGear::active(shield)) advance();
            } else if (state.step == 1) {
                if (riftGear::fused(riftGear::Fusion::Juggernaut)) {
                    // The first shield has expired. Waive its cooldown for the demonstration.
                    riftGear::component(shield)->recharge = 0;
                    advance();
                } else if (!riftGear::active(shield)) OpenAcademyFusionDraft();
            } else {
                if (riftGear::active(shield)) state.progress += dt/1.35f;
                if (state.progress >= 1) finish(true);
            }
            break;
        case Final:
            if (leaderDefeated) finish(true);
            break;
        case count: break;
    }
}

void updateResult(float dt) {
    state.elapsed += dt;
    if (state.elapsed < .25f) return;
    if (BackPressed()) {
        game.returnToMainMenu = true;
        return;
    }
    if (!UpdateRunActions(state.selection, actions(), actionBounds)) return;
    PlaySfx(SfxId::MENU_CONFIRM);
    if (state.selection == actions()-1) game.returnToMainMenu = true;
    else start(lesson + int(hasNext() && state.selection == 0));
}

void drawMarkers() {
    if (game.gameOver || game.cardDraftOpen) return;
    if (lesson == Salvage && state.step < 2) {
        const auto point = !state.step ? repairPoint : scrapPoints[currentRun.draftScrap >= SCRAP_PER_DRAFT/2];
        const Color colour = state.step ? gold : mint;
        const float radius = 43 + 4*std::sin(4*currentRun.time);
        for (int i = 0; i < 360; i += 90)
            DrawRing(point, radius-3, radius, i+14, i+76, 16, colour);
    }
    if (lesson == Target) {
        // Mark a firing lane behind the drone, including the part across the seam.
        for (const auto& target : enemies) {
            if (!target.active) continue;
            for (int i = 0; i < 10; ++i) {
                float x = target.position.x - 115 - i*30;
                if (x < 0) x += gameWidth;
                for (int side : {-1, 1}) {
                    const float y = target.position.y + side*36;
                    DrawLineEx({x-14, y}, {x, y}, 2, Fade(SKYBLUE, .8f - .055f*i));
                }
            }
        }
    }
}

namespace {
struct Briefing {
    const char* objective;
    const char* hint;
};

Briefing briefing(bool pad) {
    const int step = state.step;
    switch (lesson) {
        case FirstFlight:
            if (step == 0) return {"Turn through 60 degrees", pad
                ? "Steer with the left stick. Your ship flies forward automatically."
                : "Steer with A / D or the arrow keys. You fly forward automatically."};
            if (step == 1) return {"Accelerate", pad
                ? "Hold " PAD_L_TEXT " to boost. Watch the blue gauge at the top right."
                : "Hold Left Shift to boost. Watch the blue gauge at the top right."};
            if (step == 2) return {"Brake to slow down", pad
                ? "Hold " PAD_R_TEXT " to brake. Braking also drains boost."
                : "Hold S or Down to brake. Braking also drains boost."};
            return wrapped ? Briefing{"You crossed the boundary", "Your heading stays the same on the other side."}
                           : Briefing{"Fly through any edge", "You will reappear on the opposite side of the arena."};
        case Evasive:
            if (step == 0) return {"Dodge left", pad
                ? "Flick the right stick left, then let it centre."
                : "Tap Z to roll left. Each roll costs 100 boost."};
            if (step == 1) return {pad ? "Dodge right" : "Roll right", pad
                ? "After recovery, flick the right stick right. Each dodge costs 100 boost."
                : "Let the first roll finish, then tap X to roll right."};
            if (step == 2) return {"Boost down to 35%", pad
                ? "Hold " PAD_L_TEXT " until the bar below fills. Emptying the gauge stalls boost."
                : "Hold Left Shift until the bar fills. An empty gauge stalls boost."};
            return {"Recharge to full", "Release boost and brake. Leave enough charge for your next dodge."};
        case Target:
            return {"Land a tailshot", "Fly into the blue lane and face right. Your guns fire automatically."};
        case Salvage:
            if (!step) return {"Repair your hull", "Fly through the marked repair kit to restore 30 hull."};
            if (step == 1) return {TextFormat("Collect scrap    %d / %d", currentRun.totalScrap, SCRAP_PER_DRAFT),
                "Collect both marked crates to open your first upgrade draft."};
            return {"Upgrade fitted", "Your next draft will cost more scrap. Watch the target in Arcade."};
        case Engineering:
            if (step == 1) return {"Impact Shield online", "Fit Orbital Blades next and combine them with your shield."};
            if (state.progress > 0) return {"Juggernaut online", "Your shield now carries spinning blades into contact."};
            return {step ? "Activate Juggernaut" : "Activate Impact Shield",
                    TextFormat("Press %s to use slot one. %s", pad ? riftGear::buttonLabel(shield) : riftGear::keyboardLabel(shield),
                               step ? "Try the fused equipment." : "Your shield protects you on impact.")};
        case Final: {
            const auto status = GetRiftEncounterStatus();
            if (!status.boss || status.boss->enteringScreen)
                return {"Wing leader incoming", "Defeat Lt. Elias Krail in a solo dogfight. Watch the portal."};
            return {TextFormat("Defeat Lt. Elias Krail    %d / %d", int(std::ceil(status.boss->health)), int(status.boss->maxHealth)),
                    "Get behind him for tailshots. Save boost to dodge his volleys."};
        }
        case count: return {};
    }
    return {};
}

void result() {
    constexpr int x = uiWidth/2 - 280;
    const int rows = actions();
    const int top = int(actionBounds(0, rows).y) - 158;
    const Color accent = state.passed ? mint : gold;
    DrawRectangle(0, 0, uiWidth, uiHeight, {3, 9, 13, 164});
    DrawRectangle(x, top, 560, rows*64 + 178, ink);
    DrawRectangle(x, top, 560, 4, accent);
    const bool graduated = state.passed && completedLessons == (1u<<count)-1;
    DrawArcadeText(!state.passed ? "FLIGHT ACADEMY    /    TRY AGAIN" :
                   graduated ? "FLIGHT ACADEMY    /    ALL SIX COMPLETE" : "FLIGHT ACADEMY    /    LESSON PASSED",
                   x+26, top+24, 17, accent);
    DrawArcadeText(titles[lesson], x+26, top+56, 34, paper);
    constexpr const char* takeaway[count] = {
        "Cross an edge to escape or line up another pass.",
        "Keep 100 boost in reserve for a dodge.",
        "Attack from behind for extra damage.",
        "Each scrap milestone earns an upgrade choice.",
        "Impact Shield + Orbital Blades = Juggernaut",
        "Wing leader defeated. Fly again in Rift Fight."
    };
    DrawArcadeText(state.passed ? takeaway[lesson] : "Dodge his volleys and turn in behind him.", x+26, top+106, 18, muted);
    for (int i = 0; i < rows; ++i) {
        const auto bounds = actionBounds(i, rows);
        const bool selected = i == state.selection;
        const char* label = i == rows-1 ? "Return to Academy" :
            hasNext() && i == 0 ? TextFormat("Next   /   %s", titles[lesson+1]) : "Retry lesson";
        DrawRectangleRec(bounds, selected ? gold : Color{26, 45, 49, 255});
        DrawArcadeText(label, int(bounds.x)+18, int(bounds.y)+15, 22, selected ? ink : paper);
        if (selected) DrawArcadeText("→", int(bounds.x+bounds.width)-42, int(bounds.y)+15, 22, ink);
    }
}
} // namespace

void drawHud() {
    if (game.cardDraftOpen) return;
    if (game.gameOver) {
        result();
        return;
    }
    const bool pad = ArcadePad() >= 0;
    constexpr int x = 16, width = 630, height = 118;
    // Keep the instruction clear of the pilot while crossing the top left corner.
    const int y = player.position.x < 950 && player.position.y < 230 ? uiHeight - height - 92 : 16;
    DrawRectangle(x, y, width, height, ink);
    DrawRectangle(x, y, 4, height, mint);
    const auto label = TextFormat("ACADEMY   /   0%d   %s", lesson+1, titles[lesson]);
    DrawArcadeText(label, x+18, y+12, 16, mint);
    const auto pause = pad ? "Start   Pause" : "Esc   Pause";
    DrawArcadeText(pause, x+width-18-ArcadeWidth(pause, 15), y+13, 15, muted);
    const auto text = briefing(pad);
    DrawArcadeText(text.objective, x+18, y+36, 26, paper);
    const int font = ArcadeWidth(text.hint, 18) <= width-36 ? 18 : 16;
    DrawArcadeText(text.hint, x+18, y+70, font, muted);
    float progress = state.progress;
    if (lesson == Final) {
        const auto target = GetRiftEncounterStatus().boss;
        progress = target && target->maxHealth > 0 ? target->health/target->maxHealth : 0;
    }
    const int n = steps[lesson], w = (width-36-6*(n-1))/n;
    for (int i=0; i<n; ++i) {
        const int left = x+18+i*(w+6);
        DrawRectangle(left, y+100, w, 5, i < state.step ? mint : Color{53, 77, 83, 255});
        if (i == state.step) DrawRectangle(left, y+100, int(w*std::clamp(progress, 0.f, 1.f)), 5, gold);
    }
}
} // namespace academy
