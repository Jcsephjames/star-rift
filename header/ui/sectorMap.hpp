#pragma once
#include "territoryChart.hpp"
#include "fleetMove.hpp"

namespace campaign {
enum class MissionView { Brief, List, Details };
inline constexpr Rectangle missionResearchButton{795,7,264,60};
inline bool showMissionResearch(const Profile& p) {
    return p.firstResearchDismissed || p.sorties || validTech(p.project) || validTech(p.completedProject);
}
inline constexpr Rectangle missionListButton{883,99,265,51};
inline constexpr Rectangle missionDetailsButton{1160,99,251,51};
inline constexpr Rectangle chartResearchButton{888,568,516,64};
inline constexpr Rectangle strategyButton{811,755,210,44};
inline constexpr Rectangle assaultButton{882,625,531,85};
constexpr Rectangle defenceAction(int i) { return {882,516.f+69*i,531,61}; }
void drawStrategy(const Profile& profile);
const char* signalName(int region, int area);
void drawSectorMap(const Profile& profile, int region, int area, MissionView view=MissionView::Brief);
void drawFactionTurn(const Profile& profile, const TurnResult& turn, const FleetMove& move, int response=0);
int areaAt(Vector2 mouse);
}
