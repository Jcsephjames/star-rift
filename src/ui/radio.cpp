#include "radio.hpp"
#include "arcadeText.hpp"
#include "audio.hpp"
#include "campaignProfile.hpp"
#include "campaignStyle.hpp"
#include "enemies.hpp"
#include "globals.hpp"
#include "textures.hpp"
#include "vexDrones.hpp"
#include <algorithm>
#include <cmath>
#include <string_view>

namespace {
constexpr float duration = 3.5f;
struct Line { const char *path, *first, *second; };
struct Call {
    Line pip, voss;
    const RiftCaptain* captain = nullptr;
    RadioMix mix = RadioMix::Standard;
};
// The offline renderer reads the same two caption lines for each performance.
constexpr Call calls[] = {
    {},
#define RADIO_CALL(id, key, pace, p1, p2, v1, v2) \
    {{"assets/audio/radio/Pip-" key ".wav", p1, p2}, {"assets/audio/radio/Voss-" key ".wav", v1, v2}},
#include "radioCalls.def"
#undef RADIO_CALL
#define CAPTAIN_CALL(id, key, pace, first, second) \
    {{"assets/audio/radio/" #id "-" key ".wav",first,second},{},&captain##id, \
     std::string_view(key) == "wing" ? RadioMix::WingLeader : RadioMix::Standard},
#include "captainCalls.def"
#undef CAPTAIN_CALL
#define RELAY_CALL(id, captain, key, first, second) \
    {{"assets/audio/radio/" key ".wav",first,second},{},&captain,RadioMix::WingLeader},
#include "relayCalls.def"
#define WING_CALL RELAY_CALL
#include "wingCalls.def"
#undef WING_CALL
#undef RELAY_CALL
#define VEX_CALL(id, key, pace, first, second) {{"assets/audio/radio/Vex-" key ".wav",first,second},{},&captainVex},
#include "vexCalls.def"
#undef VEX_CALL
};
constexpr Radio::Cue arcadeHails[] = {
#define CAPTAIN_CALL(id, ...) Radio::Cue::Captain##id,
#include "captainCalls.def"
#undef CAPTAIN_CALL
};
using Cue = Radio::Cue;
struct WingCalls {
    const RiftCaptain* pilot;
    Cue arrival, rematch, revenge, taunt, maneuver = Cue::Silent;

    Cue greeting(WingRivalry rivalry) const {
        if (rivalry == WingRivalry::KilledPlayer) return rematch;
        if (rivalry == WingRivalry::DefeatedByPlayer) return revenge;
        return arrival;
    }
};
constexpr WingCalls wingCalls[] = {
    {&ianBell,       Cue::IanArrival,    Cue::IanRematch,    Cue::IanRevenge,    Cue::IanTaunt,    Cue::IanReturn},
    {&nellSayer,     Cue::NellArrival,   Cue::NellRematch,   Cue::NellRevenge,   Cue::NellTaunt,   Cue::NellSlide},
    {&captainKrail,  Cue::CaptainKrail,  Cue::KrailRematch,  Cue::KrailRevenge,  Cue::KrailTaunt},
    {&captainHarker, Cue::CaptainHarker, Cue::HarkerRematch, Cue::HarkerRevenge, Cue::HarkerTaunt},
    {&captainMox,    Cue::CaptainMox,    Cue::MoxRematch,    Cue::MoxRevenge,    Cue::MoxTaunt},
    {&captainDace,   Cue::CaptainDace,   Cue::DaceRematch,   Cue::DaceRevenge,   Cue::DaceTaunt},
};
constexpr float tauntAfterSeconds = 8.f;

const Line& Transmission(Radio::Cue cue, bool isVoss) {
    const auto& call = calls[static_cast<int>(cue)];
    return isVoss && !call.captain ? call.voss : call.pip;
}

}

void Radio::Speak(Cue next) {
    cue = next;
    remaining = duration;
    PlayRadioVoice(Transmission(cue, isVoss).path, calls[static_cast<int>(cue)].mix);
}

void Radio::Stop() {
    StopRadioVoice();
    cue = Cue::Silent;
    remaining = 0;
}

void Radio::Start(ShipAllegiance pilot, ShipAllegiance rival, bool asteroids) {
    *this = {};
    outcastRival = rival == ShipAllegiance::OUTCASTS;
    // Outcast pilots listen in on the radio channel tracking their rival.
    if (pilot == ShipAllegiance::OUTCASTS) stationFaction = campaign::Faction::Outcasts;
    isVoss = pilot == ShipAllegiance::EMPIRE ||
             (pilot == ShipAllegiance::OUTCASTS && rival == ShipAllegiance::REBELLION);
    Speak(asteroids ? Cue::Asteroids : Cue::Launch);
}

void Radio::StartCampaign(const campaign::Flight& flight) {
    *this = {};
    campaignMode = true;
    stationFaction = flight.factionId();
    // The salvage fleet picks up the channel calling out its current opponent.
    isVoss = stationFaction == campaign::Faction::Foundry ||
             (stationFaction == campaign::Faction::Outcasts && flight.opponent() == campaign::Faction::Relay);
    Speak(Cue::Launch);
}

void Radio::Tick(float dt) {
    remaining = std::max(0.f, remaining - dt);
    if (remaining == 0) cue = Cue::Silent;
}

bool Radio::WarnHull(float hull) {
    if (hull >= 0.5f) hullArmed = true;
    if (!hullArmed || hull <= 0 || hull > 0.3f) return false;
    hullArmed = false;
    Speak(Cue::Hull);
    return true;
}

void Radio::Update(float dt, float hull, int wave, const RiftCaptain* captain, bool signatureManeuver,
                   WingRadioState wing) {
    const bool announcingBoss = (wave == RIFT_BOSS_WAVE && (cue == Cue::Boss || cue == Cue::OutcastBoss))
                             || (wave == RIFT_ADMIRAL_WAVE && cue == Cue::Admiral);
    Tick(dt);
    const auto* pilot = wave == RIFT_WING_WAVE && hull > 0 ? captain : nullptr;
    if (contact.pilot != pilot) {
        // The portal can close or the pilot can die while waiting for a clear channel.
        if (calls[static_cast<int>(cue)].mix == RadioMix::WingLeader) Stop();
        contact = {pilot};
    }
    if (pilot && wing.inCombat) contact.combatTime += dt;
    if (hull <= 0 || WarnHull(hull) || (cue == Cue::Hull && hull < .5f)) return;
    const bool newWave = wave != lastWave;
    lastWave = wave;
    if (pilot) {
        if (cue != Cue::Silent) return;
        for (const auto& lines : wingCalls) {
            if (lines.pilot != pilot) continue;
            if (!contact.hailed) {
                contact.hailed = true;
                Speak(lines.greeting(wing.rivalry));
            } else if (signatureManeuver && !contact.maneuverCalled && lines.maneuver != Cue::Silent) {
                // This call only makes sense while the maneuver is happening.
                contact.maneuverCalled = true;
                Speak(lines.maneuver);
            } else if (wing.inCombat && !contact.taunted && contact.combatTime >= tauntAfterSeconds) {
                contact.taunted = true;
                Speak(lines.taunt);
            }
            return;
        }
        return;
    }
    // Captains and admirals wait for the crew's warning to finish.
    if (captain && announcingBoss && cue == Cue::Silent) {
        for (auto hail : arcadeHails) {
            if (calls[int(hail)].captain == captain) {
                Speak(hail);
                return;
            }
        }
    }
    if (!newWave) return;
    if (wave == RIFT_BOSS_WAVE) Speak(outcastRival ? Cue::OutcastBoss : Cue::Boss);
    if (wave == RIFT_ADMIRAL_WAVE && captain) Speak(Cue::Admiral);
    if (wave == RIFT_FINALE_WAVE) Speak(outcastRival ? Cue::OutcastFlagship : Cue::Flagship);
}

void Radio::UpdateVex(float dt, float hull, const campaign::vex::Salvage& salvage) {
    Tick(dt);
    if (!vexArrived) {
        vexArrived=true;
        Speak(Cue::VexArrival);
        return;
    }
    // Finish the entrance over the portal warning. After that, urgent calls
    // from the player's own crew can interrupt enemy chatter.
    if (cue==Cue::VexArrival || WarnHull(hull) || cue!=Cue::Silent) return;
    if (salvage.lost && !vexLostDrone) {
        vexLostDrone=true;
        Speak(Cue::VexDroneDown);
    } else if (salvage.repaired>0 && !vexRepaired && salvage.lost<campaign::vex::droneCount) {
        vexRepaired=true;
        Speak(Cue::VexRepair);
    } else if (salvage.guardsDown && !vexAlone) {
        vexAlone=true;
        Speak(Cue::VexLastStand);
    }
}

void Radio::EndVex(bool won) { Speak(won ? Cue::VexDefeat : Cue::VexWin); }

void Radio::UpdateCampaign(float dt, const campaign::Flight& flight) {
    Tick(dt);
    if (flight.failed || flight.extracted) {
        Stop();
        return;
    }
    if (flight.approaching() || flight.crossing()) return;
    if (WarnHull(float(flight.player.hp) / flight.player.maxHp)) return;

    // Wait for a free channel, then check what is still true. A quick crossing
    // cannot cut off launch, and pods collected meanwhile need no rescue order.
    const int pods = std::count_if(flight.wings.begin(), flight.wings.end(),
                                   [](const auto& wing) { return wing.pod; });
    if (cue != Cue::Silent && !(cue == Cue::Pod && pods == 0)) return;
    if (flight.complete() && !objectiveReported) {
        objectiveReported = true;
        Speak(Cue::Complete);
    } else if (pods != reportedPods) {
        Speak(pods > reportedPods ? Cue::Pod : Cue::Recovered);
        reportedPods = pods;
    } else if (!briefed && !flight.complete()) {
        constexpr Cue briefings[] = {Cue::Rescue, Cue::Harvest, Cue::Patrol, Cue::Mine};
        static_assert(std::size(briefings) == campaign::contractCount);
        briefed = true;
        if (flight.operation.finale || flight.operation.retrieval) return;
        Speak(flight.mineMission() && flight.opponent() == campaign::Faction::Outcasts
              ? Cue::OutcastMine : briefings[flight.mission]);
    }
}

void Radio::Debrief(bool extracted) { Speak(extracted ? Cue::Extracted : Cue::Failed); }
void Radio::Win() { Speak(Cue::Victory); }

void Radio::Draw() const {
    if (cue == Cue::Silent) return;
    const Line& line = Transmission(cue, isVoss);
    const float elapsed = duration - remaining;
    const float alpha = std::min({1.f, elapsed / .12f, remaining / .28f});
    const auto* captain = calls[static_cast<int>(cue)].captain;
    const int width = captain ? 458 : 416;
    int x = 20 - int(24 * (1 - alpha)), y = uiHeight - 102;
    Color tint = isVoss ? Color{255,148,82,255} : Color{104,224,218,255};
    const char* station = isVoss ? "IMPERIAL COMMAND" : "REBEL FLIGHT DECK";
    if (campaignMode || stationFaction == campaign::Faction::Outcasts) {
        const auto& style = campaign::styleFor(stationFaction);
        station = style.headquarters;
        tint = style.accent;
    }
    if (captain) tint = captain->accent;
    if (campaignMode) {
        // Below the navigation arrows in flight, above the footer on debrief.
        x = (uiWidth - width) / 2;
        y = cue == Cue::Extracted || cue == Cue::Failed ? 653 : 720;
    } else if (cue == Cue::Victory) {
        x = uiWidth - width - 52;
        y = 40;
    }
    const Color accent = Fade(tint, alpha);
    const Color paper = Fade({244,235,216,255}, alpha);
    DrawRectangle(x, y, width, 82, Fade({9,21,34,255}, alpha * .94f));
    DrawRectangle(x, y, 3, 82, accent);
    DrawRectangle(x + 10, y + 9, 64, 64, Fade({37,55,73,255}, alpha));
    const auto* portrait=captain ? captain->portrait : isVoss ? &vossPortrait : &pipPortrait;
    if (portrait && portrait->id) {
        DrawTextureEx(*portrait,{float(x+10),float(y+9)},0,64.f/portrait->width,Fade(WHITE,alpha));
        if (calls[static_cast<int>(cue)].mix == RadioMix::WingLeader && elapsed < .32f) {
            const int row = int(62.f * elapsed / .32f);
            DrawRectangle(x+10, y+9+row, 64, 2, Fade(tint, .42f * alpha));
        }
        DrawRectangleLines(x+9,y+8,66,66,accent);
    } else {
        const char* name=captain ? captain->callsign : isVoss ? "VOSS" : "PIP";
        DrawArcadeText(name,x+42-ArcadeWidth(name,12)/2,y+35,12,accent);
    }
    const char* speaker = captain ? (campaignMode ? "CAPTAIN VEX  /  THE SCRAP KING"
                                                 : TextFormat("%s  /  ENEMY COMMS",captain->name))
                                  : TextFormat("%s  /  %s", isVoss ? "VOSS" : "PIP", station);
    DrawArcadeText(speaker, x + 86, y + 9, 14, accent);
    int size = 19;
    while (size > 12 && std::max(ArcadeWidth(line.first, size), ArcadeWidth(line.second, size)) > width - 98) --size;
    DrawArcadeText(line.first, x + 86, y + (*line.second ? 30 : 40), size, paper);
    if (*line.second) DrawArcadeText(line.second, x + 86, y + 53, size, paper);
    for (int i = 0; i < 7; ++i) {
        const int h = 3 + int(10 * std::abs(std::sin(elapsed * 12 + i * 2.3f)));
        DrawRectangle(x + width - 40 + i * 4, y + 16 - h / 2, 2, h, accent);
    }
}
