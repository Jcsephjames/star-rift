#pragma once
#include "campaignProfile.hpp"
#include <array>

namespace campaign {
// A player's arrival starts the sortie. Opposing fleets resolve their action
// on arrival, after a brief clash if another AI fleet holds the destination.
struct FleetMove {
    Target origin;
    Vector2 from{}, bend{}, to{};
    int leaderCraft = 0, wingCount = 0;
    std::array<int,berthCount-1> wingCraft{};
    float flightTime = 0, clashTime = 0, elapsed = 0;
    static constexpr float revealTime = .85f;

    void start(const Profile& profile, const TurnResult& preview);
    bool travelling() const { return elapsed < flightTime + clashTime; }
    bool fighting() const { return travelling() && elapsed >= flightTime; }
    float progress() const;
    float reveal() const;
    bool update(float dt, bool skip);
};

void drawFleetMove(const Profile& profile, const TurnResult& turn, const FleetMove& move);
}
