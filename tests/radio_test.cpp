#include "radio.hpp"
#include "audio.hpp"
#include "campaignProfile.hpp"
#include "enemies.hpp"
#include "vexDrones.hpp"
#include <cassert>
#include <cctype>
#include <set>
#include <string>

using Cue = Radio::Cue;
static std::string playing;
static std::set<std::string> checked;
static int starts = 0;

// Exercise the real asset paths and decoder without opening an audio device.
void PlayRadioVoice(const char* path, RadioMix mix) {
    ++starts;
    playing = path;
    const bool wing = playing.find("-wing.wav") != std::string::npos ||
                      playing.find("-taunt.wav") != std::string::npos ||
                      playing.find("-rematch.wav") != std::string::npos ||
                      playing.find("-revenge.wav") != std::string::npos ||
                      playing.find("/Ian-") != std::string::npos || playing.find("/Nell-") != std::string::npos;
    assert(mix == (wing ? RadioMix::WingLeader : RadioMix::Standard));
    if (!checked.insert(playing).second) return;
    Wave wav = LoadWave(path);
    assert(IsWaveValid(wav));
    assert(wav.channels == 1 && wav.sampleSize == 16 && wav.sampleRate == 24000);
    assert(wav.frameCount > wav.sampleRate && wav.frameCount <= 3.5f * wav.sampleRate);
    UnloadWave(wav);
}

void StopRadioVoice() { playing.clear(); }

static void check(const Radio& radio, Cue cue, bool voss, const char* key) {
    assert(radio.Current() == cue);
    assert(playing == std::string("assets/audio/radio/") + (voss ? "Voss-" : "Pip-") + key + ".wav");
}

static void checkArcadeRadio(ShipAllegiance pilot, ShipAllegiance rival, bool voss) {
    Radio radio;
    radio.Start(pilot, ShipAllegiance::NEUTRAL, true);
    check(radio, Cue::Asteroids, pilot == ShipAllegiance::EMPIRE, "asteroids");
    radio.Start(pilot, rival);
    check(radio, Cue::Launch, voss, "rift-open");
    const bool outcasts = rival == ShipAllegiance::OUTCASTS;
    const bool empire = rival == ShipAllegiance::EMPIRE;
    const auto* wing = outcasts ? &captainMox : empire ? &captainKrail : &ianBell;
    const auto* captain = outcasts ? &captainVex : empire ? &captainRusk : &captainWard;
    const auto* admiral = outcasts ? &captainAsh : empire ? &captainHolt : &captainKeel;
    radio.Update(4, 1, 0);
    assert(radio.Current() == Cue::Silent);
    radio.Update(.1f, .3f, 0);
    check(radio, Cue::Hull, voss, "hull");
    radio.Update(4, .2f, 0);
    assert(radio.Current() == Cue::Silent);
    radio.Update(.1f, .5f, 1);
    radio.Update(.1f, .2f, 2);
    assert(radio.Current() == Cue::Hull);
    // The leader hails us once, yielding to a hull alert already in progress.
    radio.Update(.1f, .2f, RIFT_WING_WAVE, wing);
    assert(radio.Current() == Cue::Hull);
    radio.Update(4, 1, RIFT_WING_WAVE, wing);
    if (outcasts || empire) {
        assert(radio.Current() == (outcasts ? Cue::CaptainMox : Cue::CaptainKrail));
        assert(playing == std::string("assets/audio/radio/") + (outcasts ? "Mox" : "Krail") + "-wing.wav");
    } else {
        assert(radio.Current() == Cue::IanArrival);
        assert(playing == "assets/audio/radio/Ian-arrival.wav");
    }
    const int afterHail = starts;
    radio.Update(4, 1, RIFT_WING_WAVE, wing);
    assert(radio.Current() == Cue::Silent && starts == afterHail);
    radio.Update(.1f, 1, RIFT_BOSS_WAVE, captain);
    radio.Update(3.f, 1, RIFT_BOSS_WAVE, captain);
    check(radio, outcasts ? Cue::OutcastBoss : Cue::Boss, voss, outcasts ? "outcast-boss" : "boss");
    radio.Update(.5f, 1, RIFT_BOSS_WAVE, captain);
    assert(radio.Current() == (outcasts ? Cue::CaptainVex : empire ? Cue::CaptainRusk : Cue::CaptainWard));
    assert(playing == std::string("assets/audio/radio/") + (outcasts ? "Vex" : empire ? "Rusk" : "Ward") + "-arcade.wav");
    const int afterReply = starts;
    radio.Update(4, 1, RIFT_BOSS_WAVE, captain);
    radio.Update(4, 1, RIFT_BOSS_WAVE, captain);
    assert(radio.Current() == Cue::Silent && starts == afterReply);
    radio.Update(.1f, 1, RIFT_ADMIRAL_WAVE, admiral);
    radio.Update(3.f, 1, RIFT_ADMIRAL_WAVE, admiral);
    check(radio, Cue::Admiral, voss, "admiral");
    radio.Update(.5f, 1, RIFT_ADMIRAL_WAVE, admiral);
    assert(radio.Current() == (outcasts ? Cue::CaptainAsh : empire ? Cue::CaptainHolt : Cue::CaptainKeel));
    assert(playing == std::string("assets/audio/radio/") + (outcasts ? "Ash" : empire ? "Holt" : "Keel") + "-admiral.wav");
    const int afterAdmiral = starts;
    radio.Update(4, 1, RIFT_ADMIRAL_WAVE, admiral);
    radio.Update(4, 1, RIFT_ADMIRAL_WAVE, admiral);
    assert(radio.Current() == Cue::Silent && starts == afterAdmiral);
    // A simultaneous hull warning gets the channel before the flagship.
    radio.Update(.1f, .2f, RIFT_FINALE_WAVE);
    radio.Update(.1f, .2f, RIFT_FINALE_WAVE);
    assert(radio.Current() == Cue::Hull);
    radio.Update(4, .2f, RIFT_FINALE_WAVE);
    check(radio, outcasts ? Cue::OutcastFlagship : Cue::Flagship, voss, outcasts ? "outcast-flagship" : "flagship");
    radio.Win();
    check(radio, Cue::Victory, voss, "victory");
    radio.Tick(4);
    assert(radio.Current() == Cue::Silent);

    // A destroyed ship or an urgent hull warning cancels the reply.
    for (int wave : {RIFT_BOSS_WAVE, RIFT_ADMIRAL_WAVE}) {
        const auto* leader = wave == RIFT_BOSS_WAVE ? captain : admiral;
        radio.Start(pilot, rival);
        radio.Update(.1f, 1, wave, leader);
        radio.Update(3.5f, 1, wave);
        assert(radio.Current() == Cue::Silent);
        radio.Start(pilot, rival);
        radio.Update(.1f, 1, wave, leader);
        radio.Update(3.5f, 0, wave, leader);
        assert(radio.Current() == Cue::Silent);
        radio.Start(pilot, rival);
        radio.Update(.1f, 1, wave, leader);
        radio.Update(3.5f, .2f, wave, leader);
        check(radio, Cue::Hull, voss, "hull");
        radio.Update(4, .2f, wave, leader);
        assert(radio.Current() == Cue::Silent);
    }
    // A hull alert can delay the admiral warning until the channel is clear.
    radio.Start(pilot, rival);
    radio.Update(.1f, .2f, RIFT_ADMIRAL_WAVE, admiral);
    check(radio, Cue::Hull, voss, "hull");
    radio.Update(4, .2f, RIFT_ADMIRAL_WAVE, admiral);
    check(radio, Cue::Admiral, voss, "admiral");
}

static void sortie(campaign::Faction faction, int mission, bool secondary = false) {
    const bool voss = faction == campaign::Faction::Foundry ||
                      (faction == campaign::Faction::Outcasts && !secondary);
    constexpr Cue objectives[] = {Cue::Rescue, Cue::Harvest, Cue::Patrol, Cue::Mine};
    constexpr const char* keys[] = {"rescue", "harvest", "patrol", "mine"};
    campaign::Flight f;
    campaign::Operation op;
    op.outcasts = secondary;
    f.start(mission, 73, {}, faction, 0, {{{}, 1, 1, 0}, {{}, 2, 2}}, op);
    Radio radio;
    radio.StartCampaign(f);
    check(radio, Cue::Launch, voss, "rift-open");
    for (int i = 0; i < 360 && f.approaching(); ++i) f.update(1.f/60, {});
    assert(!f.approaching());
    radio.UpdateCampaign(.1f, f);
    assert(radio.Current() == Cue::Launch);
    radio.UpdateCampaign(3.5f, f);
    if (f.opponent()==campaign::Faction::Outcasts && f.mineMission()) check(radio, Cue::OutcastMine, voss, "outcast-mine");
    else check(radio, objectives[mission], voss, keys[mission]);

    // An autopilot loss has no escape pod. A pod collected during the
    // briefing must not prompt a late rescue order.
    f.wings[1].ship.hp = 0;
    f.wings[0].ship.hp = 0;
    f.wings[0].pod = true;
    radio.UpdateCampaign(.1f, f);
    f.wings[0].pod = false;
    radio.UpdateCampaign(4, f);
    assert(radio.Current() == Cue::Silent);

    f.wings[0].pod = true;
    radio.UpdateCampaign(.1f, f);
    check(radio, Cue::Pod, voss, "pod");
    radio.UpdateCampaign(4, f);
    assert(radio.Current() == Cue::Silent);
    f.wings[0].pod = false;
    f.wings[0].rescued = true;
    radio.UpdateCampaign(.1f, f);
    check(radio, Cue::Recovered, voss, "recovered");
    f.player.hp = f.player.maxHp * 3 / 10;
    f.progress = f.goal;
    radio.UpdateCampaign(.1f, f);
    check(radio, Cue::Hull, voss, "hull");
    const int before = starts;
    radio.UpdateCampaign(4, f);
    check(radio, Cue::Complete, voss, "complete");
    radio.UpdateCampaign(4, f);
    assert(radio.Current() == Cue::Silent && starts == before + 1);
    radio.Debrief(true);
    check(radio, Cue::Extracted, voss, "extracted");
    radio.Stop();
    assert(radio.Current() == Cue::Silent && playing.empty());

    radio.StartCampaign(f);
    f.failed = true;
    radio.UpdateCampaign(.1f, f);
    assert(playing.empty());
    radio.Debrief(false);
    check(radio, Cue::Failed, voss, "failed");
}

static void checkVex(campaign::Faction faction) {
    Radio radio;
    campaign::Flight flight;
    flight.start(0,73,{},faction,0,{});
    radio.StartCampaign(flight);
    campaign::vex::Salvage salvage;
    radio.Update(4, 1, RAIDER_HUNT_WAVES);
    assert(radio.Current() == Cue::Silent);
    auto expect=[&](Cue cue,const char* key) {
        assert(radio.Current()==cue);
        assert(playing==std::string("assets/audio/radio/Vex-")+key+".wav");
    };
    radio.UpdateVex(.1f,1,salvage);
    expect(Cue::VexArrival,"arrival");
    salvage.repaired=20;
    radio.UpdateVex(1,1,salvage);
    expect(Cue::VexArrival,"arrival");
    radio.UpdateVex(3,1,salvage);
    expect(Cue::VexRepair,"repair");
    salvage.lost=1;
    radio.UpdateVex(.1f,.2f,salvage);
    assert(radio.Current()==Cue::Hull);
    radio.UpdateVex(4,.2f,salvage);
    expect(Cue::VexDroneDown,"drone-down");
    salvage.lost=2;
    salvage.guardsDown=true;
    radio.UpdateVex(4,.6f,salvage);
    expect(Cue::VexLastStand,"last-stand");
    const int before=starts;
    radio.UpdateVex(4,.6f,salvage);
    assert(starts==before && radio.Current()==Cue::Silent);
    radio.EndVex(true);
    expect(Cue::VexDefeat,"defeat");
    radio.EndVex(false);
    expect(Cue::VexWin,"win");
    radio.StartCampaign(flight);
    radio.UpdateVex(.1f,1,{});
    expect(Cue::VexArrival,"arrival");
    radio.Stop();
}

static void relayHails(const RiftCaptain& pilot, Cue arrival, Cue maneuver, const char* stem,
                       const char* action) {
    Radio radio;
    radio.Start(ShipAllegiance::REBELLION, ShipAllegiance::REBELLION);
    radio.Update(.5f, 1, RIFT_WING_WAVE, &pilot);
    check(radio, Cue::Launch, false, "rift-open");
    radio.Update(3.f, 1, RIFT_WING_WAVE, &pilot);
    assert(radio.Current() == arrival && playing == std::string("assets/audio/radio/")+stem+"-arrival.wav");
    radio.Update(4.f, .25f, RIFT_WING_WAVE, &pilot, true);
    check(radio, Cue::Hull, false, "hull");
    radio.Update(4.f, 1, RIFT_WING_WAVE, &pilot);
    assert(radio.Current() == Cue::Silent);
    radio.Update(.1f, 1, RIFT_WING_WAVE, &pilot, true);
    assert(radio.Current() == maneuver && playing == std::string("assets/audio/radio/")+stem+"-"+action+".wav");
    radio.Update(4.f, 1, RIFT_WING_WAVE, &pilot, true);
    assert(radio.Current() == Cue::Silent);
}

static void checkWingCalls() {
    using Side = ShipAllegiance;
    struct Leader {
        const RiftCaptain* pilot;
        Side faction;
        const char* voice;
        const Texture2D* portrait;
        Cue arrival, rematch, revenge, taunt;
    };
    const Leader leaders[] = {
        {&ianBell, Side::REBELLION, "Ian", &wingIanPortrait,
         Cue::IanArrival, Cue::IanRematch, Cue::IanRevenge, Cue::IanTaunt},
        {&nellSayer, Side::REBELLION, "Nell", &wingNellPortrait,
         Cue::NellArrival, Cue::NellRematch, Cue::NellRevenge, Cue::NellTaunt},
        {&captainKrail, Side::EMPIRE, "Krail", &wingKrailPortrait,
         Cue::CaptainKrail, Cue::KrailRematch, Cue::KrailRevenge, Cue::KrailTaunt},
        {&captainHarker, Side::EMPIRE, "Harker", &wingHarkerPortrait,
         Cue::CaptainHarker, Cue::HarkerRematch, Cue::HarkerRevenge, Cue::HarkerTaunt},
        {&captainMox, Side::OUTCASTS, "Mox", &wingMoxPortrait,
         Cue::CaptainMox, Cue::MoxRematch, Cue::MoxRevenge, Cue::MoxTaunt},
        {&captainDace, Side::OUTCASTS, "Dace", &wingDacePortrait,
         Cue::CaptainDace, Cue::DaceRematch, Cue::DaceRevenge, Cue::DaceTaunt},
    };
    Radio radio;
    for (const auto& leader : leaders) {
        assert(leader.pilot->portrait == leader.portrait);
        const bool relay = leader.faction == Side::REBELLION;
        const auto prefix = std::string("assets/audio/radio/") + leader.voice;
        struct Greeting { WingRivalry rivalry; Cue cue; const char* suffix; };
        const Greeting greetings[] = {
            {WingRivalry::KilledPlayer, leader.rematch, "-rematch.wav"},
            {WingRivalry::DefeatedByPlayer, leader.revenge, "-revenge.wav"},
            {WingRivalry::Neutral, leader.arrival, relay ? "-arrival.wav" : "-wing.wav"},
        };
        for (const auto& greeting : greetings) {
            radio.Start(relay ? Side::EMPIRE : Side::REBELLION, leader.faction);
            const int before = starts;
            auto update = [&](float dt, bool active) {
                radio.Update(dt, 1, RIFT_WING_WAVE, leader.pilot, false, {active, greeting.rivalry});
            };
            update(4, false);
            assert(radio.Current() == greeting.cue && playing == prefix + greeting.suffix);
            // The portal and time spent coming on screen don't count towards the taunt.
            update(20, false);
            update(7.5f, true);
            assert(radio.Current() == Cue::Silent && starts == before + 1);
            update(.5f, true);
            assert(radio.Current() == leader.taunt && playing == prefix + "-taunt.wav");
            for (int i = 0; i < 60; ++i) update(1, true);
            assert(radio.Current() == Cue::Silent && starts == before + 2);
        }
    }
}

static void checkWingPriority() {
    Radio radio;
    radio.Start(ShipAllegiance::EMPIRE, ShipAllegiance::REBELLION);
    constexpr WingRadioState approaching{false, WingRivalry::KilledPlayer}, live{true, WingRivalry::KilledPlayer};
    radio.Update(4, .25f, RIFT_WING_WAVE, &ianBell, false, approaching);
    check(radio, Cue::Hull, true, "hull");
    radio.Update(4, 1, RIFT_WING_WAVE, &ianBell, false, approaching);
    assert(radio.Current() == Cue::IanRematch);
    radio.Update(8, 1, RIFT_WING_WAVE, &ianBell, true, live);
    assert(radio.Current() == Cue::IanReturn);
    radio.Update(4, 1, RIFT_WING_WAVE, &ianBell, false, live);
    assert(radio.Current() == Cue::IanTaunt);
    radio.Update(.1f, 1, RIFT_WING_WAVE);
    assert(radio.Current() == Cue::Silent && playing.empty());

    // A warning owns the channel at the taunt threshold. A dead pilot
    // must never play the deferred taunt when the channel clears.
    radio.Start(ShipAllegiance::REBELLION, ShipAllegiance::OUTCASTS);
    radio.Update(4, 1, RIFT_WING_WAVE, &captainDace);
    radio.Update(7.5f, 1, RIFT_WING_WAVE, &captainDace, false, {true});
    radio.Update(.5f, .2f, RIFT_WING_WAVE, &captainDace, false, {true});
    check(radio, Cue::Hull, false, "hull");
    const int before = starts;
    radio.Update(4, 1, RIFT_WING_WAVE);
    radio.Update(20, 1, RIFT_WING_WAVE + 1);
    assert(radio.Current() == Cue::Silent && starts == before);

    // A lethal hit on the same frame as the taunt must not start another call.
    radio.Start(ShipAllegiance::REBELLION, ShipAllegiance::EMPIRE);
    radio.Update(4, 1, RIFT_WING_WAVE, &captainKrail);
    const int afterArrival = starts;
    radio.Update(8, 0, RIFT_WING_WAVE, &captainKrail, false, {true});
    assert(radio.Current() == Cue::Silent && starts == afterArrival);
}

int main() {
    SetTraceLogLevel(LOG_WARNING);
    using Side = ShipAllegiance;
    checkArcadeRadio(Side::REBELLION, Side::EMPIRE, false);
    checkArcadeRadio(Side::REBELLION, Side::OUTCASTS, false);
    checkArcadeRadio(Side::EMPIRE, Side::REBELLION, true);
    checkArcadeRadio(Side::EMPIRE, Side::OUTCASTS, true);
    checkArcadeRadio(Side::OUTCASTS, Side::REBELLION, true);
    checkArcadeRadio(Side::OUTCASTS, Side::EMPIRE, false);
    for (bool voss : {false, true}) {
        const auto faction = voss ? campaign::Faction::Foundry : campaign::Faction::Relay;
        for (int mission = 0; mission < campaign::contractCount; ++mission) {
            sortie(faction, mission);
            sortie(faction, mission, true);
        }
    }
    for (int mission = 0; mission < campaign::contractCount; ++mission) {
        sortie(campaign::Faction::Outcasts, mission);
        sortie(campaign::Faction::Outcasts, mission, true);
    }
    assert(checked.size() == 47);
    relayHails(ianBell,Cue::IanArrival,Cue::IanReturn,"Ian","return");
    relayHails(nellSayer,Cue::NellArrival,Cue::NellSlide,"Nell","slide");
    for (int i=0;i<campaign::playableFactionCount;++i) checkVex(campaign::Faction(i));
    checkWingCalls();
    checkWingPriority();
    assert(checked.size()==76);
}
