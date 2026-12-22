#include "overlay.hpp"
#include "academy.hpp"
#include "arcadeInput.hpp"
#include "arcadeModels.hpp"
#include "arcadeScrap.hpp"
#include "equipmentCards.hpp"
#include "buildCards.hpp"
#include "raiderHunt.hpp"
#include "raiderWings.hpp"
#include "vexDrones.hpp"
#include "asteroids.hpp"
#include "bombs.hpp"
#include "cardDraft.hpp"
#include "classicRift.hpp"
#include "enemies.hpp"
#include "flightHud.hpp"
#include "globals.hpp"
#include "metaProgression.hpp"
#include "runModifiers.hpp"
#include "textures.hpp"
#include "uiHelpers.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
using flightHud::frost, flightHud::gold, flightHud::hull, flightHud::soft, flightHud::title;
constexpr Color backing{6,13,27,245}, divider{52,78,98,255}, goldTrack{69,58,48,255};
constexpr Color mint{117,249,178,255}, orange{255,148,92,255};
constexpr int margin = 14, centre = uiWidth / 2;

void panel(int x, int y, int w, int h, float roundness = .24f) {
    DrawRectangleRounded({float(x), float(y), float(w), float(h)}, roundness, 8, backing);
}

void centred(const char* s, int x, int y, int size, Color colour) {
    DrawArcadeText(s, x - ArcadeWidth(s, size) / 2, y - size / 2, size, colour);
}

void right(const char* s, int x, int y, int size, Color colour) {
    DrawArcadeText(s, x - ArcadeWidth(s, size), y - size / 2, size, colour);
}

void progress(int x, int y, int width, float fraction, Color colour, Color track) {
    DrawRectangle(x, y, width, 4, track);
    DrawRectangle(x, y, int(std::round(width * std::clamp(fraction, 0.f, 1.f))), 4, colour);
}

void segmentedMeter(int x, int y, int width, float fraction, Color colour, Color track) {
    constexpr int segments = 10, gap = 2;
    const float step = float(width + gap) / segments;
    for (int i = 0; i < segments; ++i) {
        Rectangle cell{x + i * step, float(y - 4), step - gap, 8};
        DrawRectangleRec(cell, track);
        cell.width *= std::clamp(fraction * segments - i, 0.f, 1.f);
        if (cell.width > 0) DrawRectangleRec(cell, colour);
    }
    right(TextFormat("%d%%", int(std::round(fraction * 100))), uiWidth - margin - 13, y, 18, colour);
}

void shipStatus(float health, float reserve, float capacity, bool stalled) {
    constexpr int width = 260, end = uiWidth - margin, x = end - width;
    constexpr int barX = x + 42, barWidth = 140;
    constexpr int hullY = margin + 23, boostY = margin + 53;
    const bool disabled = IsBoostDisabled();
    const int height = disabled ? 46 : 76;
    panel(x, margin, width, height);
    flightHud::hullIcon({x + 22, hullY});
    segmentedMeter(barX, hullY, barWidth, std::clamp(health, 0.f, 1.f), hull, {72,39,61,255});
    if (!disabled) {
        reserve = stalled ? 0.f : std::clamp(reserve, 0.f, 1.f);
        const Color energy = stalled || reserve < .25f ? gold : flightHud::boost;
        flightHud::boostIcon({x + 22, boostY}, energy);
        segmentedMeter(barX, boostY, barWidth, reserve, energy, {31,61,83,255});
        if (capacity >= flight::Roll::cost) {
            const int tick = barX + int(std::round(barWidth * flight::Roll::cost / capacity));
            DrawRectangle(tick - 1, boostY - 6, 2, 12, gold);
        }
    }

    constexpr int badgeHeight = 31;
    const int badgeY = margin + height + 5;
    int badgeEnd = end;
    // In equipment runs the Bomb Bay slot owns the ammo readout.
    if (!riftGear::rack.enabled && GetBombCapacity() > 0) {
        const int ammo = GetBombAmmo();
        const char* count = TextFormat("%d/%d", ammo, GetBombCapacity());
        const int bombWidth = std::max(86, 50 + ArcadeWidth(count, 18));
        panel(end - bombWidth, badgeY, bombWidth, badgeHeight, 1.f);
        const Vector2 icon{float(end - bombWidth + 23), float(badgeY + badgeHeight / 2)};
        const Texture2D sprite = StyledBombTexture();
        const float extent = shipStyle == ShipStyle::Modern ? 21.f : 29.f;
        if (sprite.id) DrawCenteredSprite(sprite, icon, extent, 0, ammo ? WHITE : Fade(WHITE, .5f));
        else centred("B", int(icon.x), int(icon.y), 17, gold);
        right(count, end - 12, int(icon.y), 18, ammo ? gold : soft);
        badgeEnd -= bombWidth + 5;
    }

    const bool showStall = stalled && !disabled;
    if (showStall) {
        const int stallX = badgeEnd - 140;
        panel(stallX, badgeY, 140, badgeHeight, .8f);
        centred("BOOST STALLED", stallX + 70, badgeY + badgeHeight / 2, 14, gold);
    }
    const auto& gear = player.systems();
    if (runMods.pickupShield > 0 || gear.maxShield) {
        const char* text = TextFormat("SHIELD %.0f", std::ceil(runMods.pickupShield) + gear.shield);
        const int w = ArcadeWidth(text, 15) + 26;
        const int shieldX = (showStall ? end : badgeEnd) - w;
        const int shieldY = badgeY + (showStall ? badgeHeight + 5 : 0);
        panel(shieldX, shieldY, w, badgeHeight, .8f);
        centred(text, shieldX + w / 2, shieldY + badgeHeight / 2, 15, flightHud::boost);
    }
}

void scoreIcon(Vector2 p) {
    if (asteroidsMode) {
        DrawPoly(p, 4, 9, 0, gold);
        DrawPoly(p, 4, 4, 0, flightHud::navy);
        return;
    }
    DrawRing(p, 5.6f, 7.4f, 0, 360, 32, title);
    for (int angle = 0; angle < 360; angle += 90) {
        const Vector2 axis = flight::forward(angle);
        DrawLineEx(Vector2Add(p, Vector2Scale(axis, 4)), Vector2Add(p, Vector2Scale(axis, 10)), 2, title);
    }
    DrawCircleV(p, 1.3f, title);
}

struct BuildHudSelection {
    int indices[MAX_ACQUIRED_UPGRADES]{};
    int visible = 0;
    int hidden = 0;
};

// History keeps every pick, but the flight HUD only shows upgrades still in use.
bool showBuildBadge(int upgrade) {
    using namespace riftGear;
    if (isGear(upgrade)) return false;
    if (!rack.enabled) return true;
    if (const auto* card = perkCard(upgrade)) return !card->item || level(*card->item);
    if (const auto* card = riftBuild::find(upgrade)) return !card->item || level(*card->item);
    return !bombUpgrade(upgrade) || level(Kind::Bomb);
}

BuildHudSelection selectBuildHudCards(const RunModifiers& mods) {
    int legendaryCount = 0, regularCount = 0;
    for (int i = 0; i < mods.acquiredCount; ++i) {
        if (!showBuildBadge(mods.acquired[i].upgradeId)) continue;
        ++regularCount;
        if (mods.acquired[i].rarity == UpgradeRarity::LEGENDARY) ++legendaryCount;
    }
    const int limit = legendaryCount > 4 ? legendaryCount : 4;
    BuildHudSelection result;
    for (int rarity = int(UpgradeRarity::LEGENDARY); rarity >= int(UpgradeRarity::COMMON); --rarity) {
        for (int i = 0; i < mods.acquiredCount && result.visible < limit; ++i) {
            if (int(mods.acquired[i].rarity) == rarity && showBuildBadge(mods.acquired[i].upgradeId))
                result.indices[result.visible++] = i;
        }
    }
    result.hidden = regularCount - result.visible;
    return result;
}

void equipmentHud() {
    using namespace riftGear;
    if (!rack.count) return;
    // Leave the lower-left radio and the lower-right heading indicator clear.
    constexpr int step = 137, width = 132, height = 58, y = uiHeight - margin - height;
    const bool pad = ArcadePad() >= 0;
    const bool lowHull = player.life < player.maxHealth * .3f;
    for (int i = 0; i < rack.count; ++i) {
        const auto& slot = rack.slots[i];
        const int x = centre - (rack.count*step - 5)/2 + i*step;
        const bool automatic = passive(slot.type);
        const bool bay = slot.type == Kind::Bomb;
        const bool running = !automatic && slot.left > 0;
        const Color color = bay ? (GetBombAmmo() ? gold : soft)
                          : running ? gold : (automatic || slot.recharge <= 0) ? mint : soft;
        panel(x, y, width, height);
        DrawEquipmentSlotIcon(slot, {x+20.f, y+18.f}, 22, color);
        const char* label = slot.type == Kind::Scrap && rack.mods.pickupDrone ? "Pickup" : gear[int(slot.type)].label;
        const char* title = slot.fusion == Fusion::None ? TextFormat("%s Lv%d",label,slot.rank) : name(slot);
        const float spacing = slot.fusion == Fusion::None ? 1.f : 0.f;
        int fontSize = 14;
        while (fontSize > 10 && MeasureTextEx(ArcadeFont(),title,fontSize,spacing).x > width-44) --fontSize;
        DrawTextEx(ArcadeFont(),title,{x+38.f,y+9.f},fontSize,spacing,frost);
        const char* input = pad ? buttonLabel(slot.type) : keyboardLabel(slot.type);
        if (!automatic) centred(input, x+20, y+38, 17, frost);
        if (bay) {
            const int ammo = GetBombAmmo(), capacity = GetBombCapacity();
            right(TextFormat("%d/%d",ammo,capacity), x+width-9, y+37, 14, color);
            progress(x+8, y+height-6, width-16, float(ammo)/std::max(1,capacity), color, divider);
            continue;
        }
        if (automatic && slot.type != Kind::Repair) {
            DrawArcadeText("AUTO", x+9, y+30, 14, color);
            continue;
        }
        // Reconstruction speeds up repairs. Show real seconds while the bar tracks charge.
        const float timeLeft = running ? slot.left : slot.recharge / rechargeRate(slot.type, lowHull);
        const float seconds = std::ceil(timeLeft * 10) / 10;
        if (automatic) {
            DrawArcadeText("AUTO", x+9, y+30, 14, color);
            right(TextFormat("%.1fs",seconds), x+width-9, y+37, 14, frost);
        } else {
            const char* status = running && slot.fusion == Fusion::RailCannon ? "CHARGING"
                               : running ? TextFormat("ON  %.1fs",seconds)
                               : slot.recharge > 0 ? TextFormat("%.1fs",seconds) : "READY";
            DrawArcadeText(status, x+38, y+30, 14, color);
        }
        progress(x+8, y+height-6, width-16,
                 running ? slot.left/slot.span : 1.f - slot.recharge/cooldown(slot.type), color, divider);
    }
}

void activeBuildBonuses(int y, int width) {
    const int momentum = MomentumBonusPercent(), relentless = RelentlessBonusPercent();
    const bool redline = RedlineActive();
    const int rows = (momentum > 0) + (relentless > 0) + int(redline);
    if (!rows) return;

    constexpr int step = 23, pad = 12;
    const int end = margin + width - pad;
    panel(margin, y, width, rows * step + 10);
    int mid = y + 5 + step / 2;
    auto bonus = [&](const char* name, int percent, Color accent) {
        DrawArcadeText(name, margin + pad, mid - 7, 14, frost);
        right(TextFormat("+%d%%", percent), end, mid, 15, accent);
        mid += step;
    };
    if (relentless) bonus("Relentless", relentless, flightHud::boost);
    if (redline) bonus("Redline", 35, hull);
    if (momentum) {
        right(TextFormat("%.1fs", std::ceil(runMods.momentumTime * 10) / 10), end - 56, mid, 14, soft);
        bonus("Momentum", momentum, mint);
    }
}

void buildBadges(int y, int width) {
    const BuildHudSelection build = selectBuildHudCards(runMods);
    constexpr int size = 26, step = 31, perRow = 7;
    const int count = build.visible + (build.hidden > 0 ? 1 : 0);
    for (int i = 0; i < count; ++i) {
        const int x = margin + i % perRow * step;
        const int top = y + i / perRow * step;
        panel(x, top, size, size, .35f);
        if (i == build.visible) {
            centred(TextFormat("+%d", build.hidden), x + size / 2, top + size / 2, 12, soft);
        } else {
            const auto& upgrade = runMods.acquired[build.indices[i]];
            const Color accent = GetUpgradeRarityColor(upgrade.rarity);
            DrawUpgradeIcon(upgrade.upgradeId, {x + size * .5f, top + size * .5f}, 18, accent);
            DrawRectangle(x + 5, top + size - 2, size - 10, 2, Fade(accent, .85f));
        }
    }
    activeBuildBonuses(y + (count + perRow - 1) / perRow * step, width);
}

void runStats(int score, int totalScrap, float time, bool live) {
    const int seconds = std::max(0, int(time));
    const bool hunt = campaign::raiderHuntActive();
    const bool combat = currentRun.combat.enabled;
    char tally[32], clock[32], value[16];
    FormatCreditsWithCommas(score, value, sizeof(value));
    if (asteroidsMode) {
        std::snprintf(tally, sizeof(tally), "%s pts", value);
    } else {
        std::snprintf(tally, sizeof(tally), "%d %s", currentRun.kills, currentRun.kills == 1 ? "kill" : "kills");
    }
    std::snprintf(clock, sizeof(clock), "%d:%02d", seconds / 60, seconds % 60);
    const int draftCost = GetNextDraftScrapTarget();
    char collected[16], target[16], scrapCount[40], draftCount[32];
    FormatCreditsWithCommas(hunt ? campaign::raiderFlight().scrap : totalScrap, collected, sizeof(collected));
    if (combat) {
        const int next = GetNextUpgradeTotal();
        FormatCreditsWithCommas(next, target, sizeof(target));
        std::snprintf(scrapCount, sizeof(scrapCount), "%s / %s", collected, target);
        if (next > totalScrap) std::snprintf(draftCount, sizeof(draftCount), "%d more", next - totalScrap);
        else std::snprintf(draftCount, sizeof(draftCount), "Ready");
    } else {
        std::snprintf(scrapCount, sizeof(scrapCount), "%s", collected);
        std::snprintf(draftCount, sizeof(draftCount), "%d / %d", currentRun.draftScrap, draftCost);
    }
    const int size = asteroidsMode ? 16 : 18;
    // Reserve enough room for normal runs, then widen for long endless runs and big drafts.
    constexpr int pad = 13;
    const int minWidth = asteroidsMode ? 324 : 214;
    const int split = margin + std::max(asteroidsMode ? 166 : 109, 50 + ArcadeWidth(tally, size));
    const int scoreEnd = combat ? margin + 2 * pad + 61 + ArcadeWidth(value, 22) : 0;
    const int end = std::max({margin + minWidth, split + 52 + ArcadeWidth(clock, size),
                              margin + 115 + ArcadeWidth(scrapCount, 17), scoreEnd,
                              combat ? margin + 150 + ArcadeWidth(draftCount, 17) : 0});
    const int top = margin + (combat ? 36 : 0);
    const int rowY = top + 20, scrapY = top + 57;
    const int height = asteroidsMode ? 77 : top - margin + 116;
    panel(margin, margin, end - margin, height);
    const int left = margin + pad, inner = end - pad - left;
    if (combat) {
        DrawArcadeText("SCORE", left, margin + 13, 14, title);
        right(value, end - pad, margin + 20, 22, frost);
        DrawRectangle(left, top, inner, 1, divider);
    }
    scoreIcon({margin + 21, float(rowY)});
    DrawArcadeText(tally, margin + 39, rowY - size / 2, size, frost);
    DrawRectangle(split, rowY - 9, 1, 18, divider);
    const Vector2 dial{float(split + 21), float(rowY)};
    DrawRing(dial, 6.3f, 8.1f, 0, 360, 32, title);
    DrawLineEx({dial.x, dial.y - 4}, dial, 1.8f, title);
    DrawLineEx(dial, {dial.x + 4, dial.y + 2}, 1.8f, title);
    DrawArcadeText(clock, split + 38, rowY - size / 2, size, frost);

    DrawRectangle(left, top + 38, inner, 1, divider);
    const Vector2 icon{left + 11.f, float(scrapY)};
    const bool models = arcade3d::enabled();
    const Texture2D sprite = StyledScrapTexture();
    if (models) {
        const arcade3d::Overhead camera(335);
        arcade3d::drawScrap(icon, 10.f, -12, 0, 1, 20);
    } else if (sprite.id) DrawCenteredSprite(sprite, icon, 22, -12, WHITE);
    DrawTextEx(ArcadeFont(), "SCRAP", {float(left + (models || sprite.id ? 30 : 0)), scrapY - 7.f}, 14, 1.4f, title);
    right(scrapCount, end - pad, scrapY, 17, gold);
    if (!asteroidsMode) {
        DrawArcadeText(hunt ? "DRAFT" : "NEXT UPGRADE", left, scrapY + 18, 14, title);
        right(draftCount, end - pad, scrapY + 25, 17, gold);
        progress(left, margin + height - 16, inner, float(currentRun.draftScrap) / draftCost, gold, goldTrack);
        if (live) buildBadges(margin + height + 6, end - margin);
    }
}

void objective(const char* text, float fraction, Color colour, Color track, int width = 184) {
    centred(text, centre, 58, 25, frost);
    progress(centre - width / 2, 79, width, fraction, colour, track);
}

void captainHeader(int wave, const RiftEncounterStatus& status) {
    const auto& captain = *status.captain;
    const auto face = captain.portrait ? *captain.portrait : Texture2D{};
    const Color accent = captain.accent;
    constexpr int left = centre - 144, end = centre + 222;
    if (face.id) DrawTextureEx(face,{left-78.f,18},0,64.f/face.width,WHITE);
    if (face.id) DrawRectangleLines(left-79,17,66,66,accent);
    DrawArcadeText(wingLeaderChallenge ? "WING LEADER CHALLENGE" : TextFormat("WAVE %d  /  %s", wave, status.opponent),
                   left,19,15,accent);
    right(GetRiftBossName(wave),end,27,16,title);
    DrawArcadeText(captain.name,left,43,23,frost);
    const auto* boss = status.boss;
    const char* state = boss ? TextFormat("%d / %d HP",int(std::ceil(boss->health)),int(boss->maxHealth))
                             : "INCOMING";
    right(state,end,56,17,boss ? accent : gold);
    progress(left,78,end-left,boss ? boss->health / boss->maxHealth : status.arrivalProgress,
             accent,divider);
}

void encounterHeader(bool live) {
    // A single slot for the countdown, incoming warning and boss HP keeps announcements clear.
    constexpr Color shade{15,15,20,204}, top{15,15,20,248}, clear{15,15,20,0};
    DrawRectangleGradientV(centre - 255, 0, 510, 84, top, shade);
    DrawRectangleGradientV(centre - 255, 84, 510, 34, shade, clear);
    // A passing planet should dim under the countdown without a vertical seam.
    if (!asteroidsMode && !wingLeaderChallenge && !campaign::raiderHuntActive()) {
        constexpr float left=centre-335, rightEdge=centre+255;
        DrawRectangleGradientEx({left,0,80,84},clear,clear,shade,top);
        DrawRectangleGradientEx({left,84,80,34},clear,clear,clear,shade);
        DrawRectangleGradientEx({rightEdge,0,80,84},top,shade,clear,clear);
        DrawRectangleGradientEx({rightEdge,84,80,34},shade,clear,clear,clear);
    }
    if (asteroidsMode) {
        const int clears = GetAsteroidsCleared();
        flightHud::heading(TextFormat("ASTEROIDS   /   TIER %d", GetAsteroidPressureTier()), centre, 23, 16, 2.55f);
        if (const int sprintTime = GetAsteroids100TimeMs(); sprintTime > 0) {
            char time[24];
            FormatSprintTime(sprintTime, time, sizeof(time));
            centred(TextFormat("%d cleared   ·   First 100 in %s", clears, time), centre, 58, 21, mint);
        } else {
            objective(TextFormat("%d / %d cleared", clears, ASTEROIDS_SPRINT_CLEARS),
                      float(clears) / ASTEROIDS_SPRINT_CLEARS, mint, {33,63,63,255}, 210);
        }
        return;
    }

    const int wave = GetEnemyWave();
    const auto status = GetRiftEncounterStatus();
    if (status.captain) {
        captainHeader(wave, status);
        return;
    }
    if (wingLeaderChallenge) {
        flightHud::heading("WING LEADER CHALLENGE", centre, 23, 16, 2.55f);
        objective(TextFormat("Ace arrives in %ds", int(std::ceil(GetWaveTimeRemaining()))),
                  GetWaveProgress(), gold, goldTrack, 210);
        return;
    }
    const bool hunt = campaign::raiderHuntActive();
    if (hunt && game.gameOver) {
        flightHud::heading("RAIDER HUNT",centre,23,16,2.55f);
        centred(game.victory ? "Captain defeated" : "Squadron recalled",centre,58,25,game.victory ? mint : hull);
        return;
    }
    if (status.bossIncoming || status.boss) {
        if (hunt) {
            const auto& salvage=campaign::vex::status();
            const int liveDrones=campaign::vex::droneCount-salvage.lost;
            const bool loaded=std::any_of(salvage.drones.begin(),salvage.drones.end(),
                                         [](const auto& drone){return drone.cargo>0;});
            const bool focused=campaign::raiderWingCount() && campaign::raiderFocusActive();
            const char* hint=status.bossIncoming ? "Shoot his drones to stop repairs" :
                focused ? "Squadron focusing fire" :
                loaded ? "Shoot the drone carrying scrap" :
                campaign::raiderWingCount() ? "Hold aim on Vex for squadron fire" :
                liveDrones ? "Collect scrap before his drones" : "Salvage drones destroyed";
            panel(centre-249,91,498,29);
            centred(TextFormat("DRONES  %d/%d",liveDrones,campaign::vex::droneCount),centre-181,105,15,liveDrones ? orange : soft);
            DrawRectangle(centre-113,97,1,17,divider);
            centred(hint,centre+68,105,16,focused || loaded ? gold : mint);
        }
        const bool finale = !hunt && GetRiftCycleWave(wave) == RIFT_FINALE_WAVE;
        const Color accent = finale ? hull : orange;
        const char* label = hunt ? (status.bossIncoming ? "THE SCRAP KING   /   INCOMING" : "RAIDER HUNT   /   THE SCRAP KING")
                                 : TextFormat("WAVE %d   /   %s%s", wave, finale ? "FINALE" : "BOSS",
                                       status.bossIncoming ? " INCOMING" : "");
        flightHud::heading(label, centre, 23, 16, 2.55f, status.bossIncoming ? gold : title);
        constexpr Color track{73,47,46,255};
        if (status.bossIncoming) {
            objective(GetRiftBossName(wave), status.arrivalProgress, accent, track, 270);
        } else {
            const auto& boss = *status.boss;
            // Hold the bar and name still as the remaining HP loses digits.
            const int maxHP = int(boss.maxHealth);
            const int hpWidth = ArcadeWidth(TextFormat("%d / %d HP", maxHP, maxHP), 17);
            const int width = ArcadeWidth(boss.ship.name.c_str(), 24) + 18 + hpWidth;
            const char* hp = TextFormat("%d / %d HP", int(std::ceil(boss.health)), maxHP);
            DrawArcadeText(boss.ship.name.c_str(), centre - width / 2, 45, 24, frost);
            right(hp, centre + width / 2, 58, 17, accent);
            progress(centre - width / 2, 79, width, boss.health / boss.maxHealth, accent, track);
        }
        return;
    }

    const auto event = GetWaveEvent();
    const char* eventName = nullptr;
    Color accent = gold;
    switch (event) {
        case WaveEvent::AsteroidField: eventName = "Asteroid Field"; accent = {164,203,255,255}; break;
        case WaveEvent::MeteorStorm: eventName = "Meteor Storm"; accent = orange; break;
        case WaveEvent::SalvageRush: eventName = "Salvage Rush"; break;
        case WaveEvent::AcePatrol: eventName = "Ace Patrol"; accent = hull; break;
        case WaveEvent::Graveyard: eventName = "Graveyard"; accent = {157,227,217,255}; break;
        case WaveEvent::None: break;
    }
    const float flash = live ? std::min(1.f, status.announcementTime / .55f) : 0.f;
    const char* label = hunt ? TextFormat("RAIDER HUNT   /   WAVE %d OF %d",wave,RAIDER_HUNT_WAVES)
                             : game.endlessMode
                                 ? TextFormat("SURVIVAL   /   WAVE %d   /   %s   /   DAMAGE ×%.0f", wave, status.opponent,
                                              GetRiftEnemyDamageMultiplier())
                             : classicRiftFight ? TextFormat("CLASSIC   /   WAVE %d   /   %s", wave, status.opponent)
                                                 : TextFormat("WAVE %d   /   %s", wave, status.opponent);
    flightHud::heading(label, centre, 23, 16, 2.55f, ColorLerp(title, accent, flash));
    const int next = wave + 1, remaining = int(std::ceil(GetWaveTimeRemaining()));
    const char* countdown = hunt && wave == RAIDER_HUNT_WAVES ? TextFormat("Captain in %ds",remaining)
                          : !hunt && !classicRiftFight && GetRiftCycleWave(next) == RIFT_ADMIRAL_WAVE ? TextFormat("Admiral in %ds", remaining)
                          : !hunt && HasRiftCommander(next) ? TextFormat("Boss in %ds", remaining)
                          : !hunt && GetRiftCycleWave(next) == RIFT_FINALE_WAVE ? TextFormat("Finale in %ds", remaining)
                          : game.endlessMode ? TextFormat("%ds remaining", remaining)
                          : TextFormat("Wave %d in %ds", next, remaining);
    const char* description = eventName ? TextFormat("%s  ·  %s", eventName, countdown) : countdown;
    objective(description, GetWaveProgress(), accent, eventName ? Color{31,50,68,255} : goldTrack);
}

void guidance(const Player& pilot) {
    if (pilot.bellowY && !yWrapping) {
        const char* warning = "Return to the rift!";
        const int width = ArcadeWidth(warning, 24) + 28;
        const float pulse = .75f + .25f * std::sin(float(GetTime()) * 5.f);
        panel(centre - width / 2, 92, width, 38);
        centred(warning, centre, 111, 24, ColorLerp(orange, hull, pulse));
    } else if (!pilot.bellowY && directionPointerOn) {
        const Vector2 p{uiWidth - 44, uiHeight - 44};
        auto point = [&](float angle, float distance) {
            return Vector2Add(p, Vector2Scale(flight::forward(pilot.direction + angle), distance));
        };
        const Vector2 tip = point(0, 14), tail = point(180, 3);
        DrawTriangle(tip, point(-140, 12), tail, title);
        DrawTriangle(tip, tail, point(140, 12), title);
    }
}
} // namespace

void DrawGameOverlay(const Player& player, float life, float boost, bool isStalled,
                     int score, int totalScrap, float time) {
    const bool live = !game.pauseMenuOpen && !game.cardDraftOpen && !game.gameOver;
    if (!academy::active() && (asteroidsMode || enemiesOn)) {
        runStats(score, totalScrap, time, live);
        encounterHeader(live);
    }
    shipStatus(life, boost, GetEffectiveBoostCapacity(), isStalled);
    if (live) equipmentHud();
    guidance(player);
    if (debugging) {
        debugTimer += GetFrameTime();
        if (debugTimer >= 10.f) {
            std::printf("Player direction: %.2f\n", player.direction);
            debugTimer = 0.f;
        }
    }
}
