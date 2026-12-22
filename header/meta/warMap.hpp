#pragma once
#include "operation.hpp"
#include "campaignFaction.hpp"
#include <algorithm>
#include <array>

namespace campaign {
inline constexpr int regionCount = 10, areasPerRegion = 10;
inline constexpr int majority = areasPerRegion / 2 + 1, fortifyCycles = 3;
inline constexpr int maxDifficulty = 5;
inline constexpr const char* regionNames[regionCount] = {
    "The Shallows", "Glasswake", "Morrow", "Ashen Sea", "Cloudfall",
    "The Narrows", "Hollow Sun", "Frostline", "Red Reach", "Iron Crown"
};

// Saved relative to the commander. The historical Outcasts slot is the
// second rival (Foundry when the commander is an Outcast). Use factionFor
// to obtain a faction for display or for a battle.
enum class Side { Neutral, Friendly, Enemy, Outcasts };
struct Region {
    std::array<Side, areasPerRegion> areas{};
    int held = 0;

    int count(Side side) const { return int(std::count(areas.begin(), areas.end(), side)); }
    Side owner() const {
        if (count(Side::Friendly) >= majority) return Side::Friendly;
        if (count(Side::Enemy) >= majority) return Side::Enemy;
        if (count(Side::Outcasts) >= majority) return Side::Outcasts;
        return Side::Neutral;
    }
    int strength(Side side) const {
        // Even a minority can field ships. A full region has the largest patrol.
        return (count(side) + 2) / 3;
    }
};

struct Target {
    int region = -1, area = -1;
    bool matches(int r, int a) const { return region == r && area == a; }
    bool valid() const { return region>=0 && region<regionCount && area>=0 && area<areasPerRegion; }
};

struct TurnResult {
    Side actor = Side::Neutral;
    Target target;
    Side previousSite = Side::Neutral, previousOwner = Side::Neutral;
    int round = 0, attackPower = 0, defencePower = 0;
    bool victory = false;
};

struct WarMap {
    std::array<Region, regionCount> regions{};
    int rounds = 0; // Completed rounds. A forced defence is a sortie, not another round.
    Side phase = Side::Friendly;
    Target pending, lastAction;
    Side destroyed = Side::Neutral; // Defeated mothership, independent of later site ownership.
    WarMap();
    void start(unsigned seed, Faction secondRival = Faction::Outcasts);
    void startLegacy(Faction secondRival = Faction::Outcasts);
    void restoreMotherships(int home = -1);
    int mothership(Side side) const;
    // Restore saved anchors. Fleet actions never move a mothership.
    void setMothership(Side side, int region);
    Target opening(int home = -1) const;
    int count(Side side) const;
    bool conquered() const { return count(Side::Friendly) == regionCount; }
    bool finaleWon() const { return destroyed != Side::Neutral; }
    bool won() const { return finaleWon() || conquered(); }
    bool defending() const { return pending.valid(); }
    bool valid(int actions) const;

    Target rivalMove(Faction rival, Side side = Side::Enemy, Faction otherRival = Faction::Outcasts) const;
    Target outcastMove() const;
    Operation operation(int region, int area, Faction secondRival = Faction::Outcasts) const;
    TurnResult resolve(const Operation& operation, bool success);
    TurnResult attackWarning(Faction rival, Faction secondRival = Faction::Outcasts) const;
    TurnResult previewAI(Faction rival, Faction secondRival = Faction::Outcasts) const;
    TurnResult advanceAI(Faction rival, Faction secondRival = Faction::Outcasts);
private:
    std::array<int, 3> motherships;
    WarMap(int friendly, int enemy, int second) : motherships{friendly, enemy, second} {}
    TurnResult report(Target target) const;
    void occupy(Target target, Side side);
    void ageRegions();
    void nextPhase();
};
}
