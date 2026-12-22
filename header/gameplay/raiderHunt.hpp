#pragma once
#include "campaignFlight.hpp"

namespace campaign {
struct HuntResult;
struct Profile;

// Only the Arcade combat loop runs during a hunt. The campaign flight supplies
// the launched crew, resolved fits and a separate cargo hold for collected scrap.
bool raiderHuntActive();
Flight& raiderFlight();
void startRaiderHunt(const Profile& profile);
HuntResult endRaiderHunt(bool aborted);
bool updateRaiderOutcome(float dt);
}
