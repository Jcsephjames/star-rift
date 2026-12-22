#include "riftMusic.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>
#include <vector>

// Use the game's Vorbis decoder. Catch silent or duplicated faction mixes,
// clipped samples, broken loop lengths and regressions in the five-wave build.
static double measure(score::Cue cue, std::set<std::vector<short>>& signatures) {
    using namespace score;
    const auto path = trackPath(cue);
    const Wave wave = LoadWave(path.c_str());
    assert(wave.data && wave.channels == 2 && wave.sampleSize == 16 && wave.sampleRate == 44100);
    constexpr double bpm[] = {120, 134.4, 168, 150};
    const double seconds = cue.part == Part::Warning ? (cue.theme == 3 ? 5.0 : 3.5)
                         : (cue.part == Part::Clear ? 4 : 8) * 240 / bpm[cue.theme];
    assert(std::abs(double(wave.frameCount) - seconds * wave.sampleRate) < 2);

    const short* pcm = static_cast<const short*>(wave.data);
    double power = 0, stereo = 0;
    std::vector<short> signature;
    for (unsigned i = 0; i < wave.frameCount; ++i) {
        const double l = pcm[2*i], r = pcm[2*i + 1];
        assert(std::abs(l) < 32767 && std::abs(r) < 32767);
        power += l*l + r*r;
        stereo += (l-r)*(l-r);
        if (i % 2048 == 0) signature.push_back(pcm[2*i]);
    }
    assert(stereo > 0 && power > 0);
    assert(signatures.insert(signature).second);
    UnloadWave(wave);
    return power / (2 * wave.frameCount);
}

static void checkMix() {
    using namespace score;
    SetTraceLogLevel(LOG_WARNING);
    constexpr Voice factions[] = {Voice::Relay, Voice::Foundry, Voice::Outcasts};
    std::set<std::vector<short>> signatures;
    for (unsigned char theme = 0; theme < 4; ++theme) {
        const double warning = measure({theme, Part::Warning}, signatures);
        const double clear = measure({theme, Part::Clear}, signatures);
        for (Voice pilot : factions) {
            double previous = 0, opening = 0;
            for (Part part : {Part::Drift, Part::Pulse, Part::Chase, Part::Approach}) {
                const double power = measure({theme, part, pilot}, signatures);
                if (part == Part::Drift) opening = power;
                assert(power > previous);
                previous = power;
            }
            for (Voice rival : factions) {
                const double boss = measure({theme, Part::Boss, pilot, rival}, signatures);
                assert(boss > previous && boss > warning);
                assert(boss > 2 * opening && clear < opening);
            }
        }
    }
    assert(signatures.size() == 92);
}

int main() {
    using namespace score;
    using Side = ShipAllegiance;
    const Enemy boss{};
    const auto check = [&](int wave, int theme, Part expected, bool hunt = false, bool challenge = false) {
        RiftEncounterStatus status{};
        status.bossIncoming = expected == Part::Warning;
        status.boss = expected == Part::Boss ? &boss : nullptr;
        const auto cue = forWave(wave, hunt, challenge, status, false, Side::REBELLION, Side::EMPIRE);
        assert(cue.theme == theme && cue.part == expected);
        assert(cue.pilot == Voice::Relay && cue.rival == Voice::Foundry);
        const auto drafting = forWave(wave, hunt, challenge, status, true, Side::REBELLION, Side::EMPIRE);
        assert(drafting.theme == theme);
        assert(drafting.part == (expected == Part::Warning ? Part::Approach : expected));
        assert(drafting.warningOffset == 0);
    };

    constexpr Part patrol[] = {Part::Drift, Part::Pulse, Part::Chase, Part::Approach};
    constexpr Part encounter[] = {Part::Warning, Part::Boss, Part::Clear};
    for (int cycle : {0, 20, 40}) {
        for (int theme = 0; theme < 4; ++theme) {
            const int start = cycle + theme * 5;
            for (int i = 0; i < 4; ++i) check(start + i + 1, theme, patrol[i]);
            for (Part part : encounter) check(start + 5, theme, part);
        }
    }
    classicRiftFight = true;
    for (int cycle : {0, 20}) {
        check(cycle + 5, 0, Part::Chase);
        check(cycle + 15, 2, Part::Chase);
        for (Part part : encounter) {
            check(cycle + 10, 1, part);
            check(cycle + 20, 3, part);
        }
    }
    classicRiftFight = false;
    const auto survival = forWave(21, false, false, {}, false, Side::OUTCASTS, Side::REBELLION);
    assert(survival.pilot == Voice::Outcasts && survival.rival == Voice::Relay);
    RiftEncounterStatus active{};
    active.boss = &boss;
    const auto flagship = forWave(40, false, false, active, true, Side::EMPIRE, Side::OUTCASTS);
    assert(flagship.pilot == Voice::Foundry && flagship.rival == Voice::Outcasts);
    assert(flagship.part == Part::Boss);

    for (int wave : {5, 10, 15, 20}) {
        RiftEncounterStatus portal{};
        portal.bossIncoming = true;
        portal.arrivalProgress = .5f;
        portal.warningElapsed = wave == 20 ? 2.25f : 1.5f;
        auto music = [&](bool drafting) {
            return forWave(wave, false, false, portal, drafting, Side::OUTCASTS, Side::EMPIRE);
        };
        assert(music(true).part == Part::Approach && music(true).pilot == Voice::Outcasts);
        assert(music(false).part == Part::Warning && music(false).warningOffset == portal.warningElapsed);
        // A full enemy pool can leave the portal open past the end of the rise.
        portal.arrivalProgress = 1.f;
        assert(music(false).part == Part::Approach);
    }

    check(19, 0, Part::Approach, false, true);
    check(1, 1, Part::Drift, true);
    check(2, 1, Part::Pulse, true);
    check(3, 1, Part::Chase, true);
    check(4, 1, Part::Chase, true);
    check(5, 1, Part::Approach, true);
    for (Part part : encounter) {
        check(5, 0, part, false, true);
        check(6, 1, part, true);
    }
    checkMix();
    std::puts("All 92 Starfighter mixes, faction pairings, crescendos and wave cues passed");
}
