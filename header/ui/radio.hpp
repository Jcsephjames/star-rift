#pragma once
#include "wingRivalry.hpp"

namespace campaign { enum class Faction; struct Flight; }
namespace campaign::vex { struct Salvage; }
enum class ShipAllegiance;
struct RiftCaptain;

struct WingRadioState {
    bool inCombat = false;
    WingRivalry rivalry = WingRivalry::Neutral;
};

class Radio {
public:
    enum class Cue {
        Silent,
#define RADIO_CALL(id, ...) id,
#include "radioCalls.def"
#undef RADIO_CALL
#define CAPTAIN_CALL(id, ...) Captain##id,
#include "captainCalls.def"
#undef CAPTAIN_CALL
#define RELAY_CALL(id, ...) id,
#include "relayCalls.def"
#undef RELAY_CALL
#define WING_CALL(id, ...) id,
#include "wingCalls.def"
#undef WING_CALL
#define VEX_CALL(id, ...) id,
#include "vexCalls.def"
#undef VEX_CALL
    };

    void Start(ShipAllegiance pilot, ShipAllegiance rival, bool asteroids = false);
    void Update(float dt, float hull, int wave, const RiftCaptain* captain = nullptr,
                bool signatureManeuver = false, WingRadioState wing = {});
    void UpdateVex(float dt, float hull, const campaign::vex::Salvage& salvage);
    void EndVex(bool won);
    void Win();
    void StartCampaign(const campaign::Flight& flight);
    void UpdateCampaign(float dt, const campaign::Flight& flight);
    void Debrief(bool extracted);
    void Stop();
    void Tick(float dt);
    void Draw() const;
    Cue Current() const { return cue; }

private:
    void Speak(Cue next);
    bool WarnHull(float hull);
    bool campaignMode = false, isVoss = false;
    bool outcastRival = false;
    bool vexArrived = false, vexRepaired = false, vexLostDrone = false, vexAlone = false;
    struct WingContact {
        const RiftCaptain* pilot = nullptr;
        float combatTime = 0;
        bool hailed = false, maneuverCalled = false, taunted = false;
    } contact;
    campaign::Faction stationFaction{};
    bool hullArmed = true, briefed = false, objectiveReported = false;
    int lastWave = 0, reportedPods = 0;
    float remaining = 0;
    Cue cue = Cue::Silent;
};
