#pragma once
#include "campaignProfile.hpp"

namespace campaign {
void drawTerritoryChart(const Profile& profile, int selected, int area,
                        const TurnResult* reveal=nullptr, float progress=1.f, bool compact=false);
Vector2 chartPoint(Target site);
Vector2 mothershipPoint(const Profile& p, Side side);
int regionAt(Vector2 mouse);
int chartAreaAt(Vector2 mouse, int region);
void unloadTerritoryChart();
}
