#include "score.hpp"
#include <algorithm>
#include <cmath>

namespace score {
namespace {
const char* faction(Voice voice) {
    switch (voice) {
        case Voice::Foundry: return "foundry";
        case Voice::Outcasts: return "outcasts";
        default: return "relay";
    }
}

void release(Music& track) {
    if (!track.stream.buffer) return;
    StopMusicStream(track);
    UnloadMusicStream(track);
    track = {};
}
}

std::string trackPath(Cue cue) {
    const std::string dir = "assets/audio/starfighter/" + std::to_string(1 + 5*cue.theme) + "/";
    switch (cue.part) {
        case Part::Warning: return dir + "warning.ogg";
        case Part::Clear: return dir + "clear.ogg";
        case Part::Boss: return dir + faction(cue.pilot) + "-vs-" + faction(cue.rival) + ".ogg";
        default: return dir + faction(cue.pilot) + "-" + std::to_string(1 + int(cue.part)) + ".ogg";
    }
}

bool Player::play(Cue cue, bool held, float volume) {
    if (cue.theme != selected.theme || cue.part != selected.part ||
        cue.pilot != selected.pilot || cue.rival != selected.rival) {
        selected = cue;
        const std::string file = trackPath(cue);
        Music next = FileExists(file.c_str()) ? LoadMusicStream(file.c_str()) : Music{};
        if (!IsMusicValid(next) || !IsAudioStreamValid(next.stream)) {
            if (next.ctxData || next.stream.buffer) UnloadMusicStream(next);
            release(outgoing);
            release(current);
            return false; // Remember this cue so a missing file isn't retried every frame.
        }
        release(outgoing);
        outgoing = current;
        current = next;
        // The portal has a single buildup. Only the live boss can start
        // the downbeat, and its eight-bar phrase repeats until defeat.
        current.looping = cue.part != Part::Warning;
        if (cue.part == Part::Warning && cue.warningOffset > 0.f) {
            SeekMusicStream(current, cue.warningOffset);
        }
        fade = !outgoing.stream.buffer ? 1.f : cue.part == Part::Boss ? .85f : .04f;
        SetMusicVolume(current, volume * std::sqrt(fade));
        if (outgoing.stream.buffer) SetMusicVolume(outgoing, volume * std::sqrt(1 - fade));
        UpdateMusicStream(current);
        PlayMusicStream(current);
        if (paused) PauseMusicStream(current);
    }
    if (!active()) return false;
    if (paused != held) {
        paused = held;
        const auto change = paused ? PauseMusicStream : ResumeMusicStream;
        change(current);
        if (outgoing.stream.buffer) change(outgoing);
    }
    return true;
}

void Player::update(float seconds, float volume) {
    if (!active()) return;
    // Equal-power crossfade on both sides of the same Music / Master gain.
    if (!paused) fade = std::min(1.f, fade + seconds / .24f);
    if (fade >= 1) release(outgoing);
    if (outgoing.stream.buffer) {
        SetMusicVolume(outgoing, volume * std::sqrt(1 - fade));
        if (!paused) UpdateMusicStream(outgoing);
    }
    SetMusicVolume(current, volume * std::sqrt(fade));
    if (!paused) UpdateMusicStream(current);
}

void Player::stop() {
    release(outgoing);
    release(current);
    *this = {};
}
}
