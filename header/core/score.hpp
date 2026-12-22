#pragma once
#include <raylib.h>
#include <string>

namespace score {
enum class Part : unsigned char { Drift, Pulse, Chase, Approach, Warning, Boss, Clear };
enum class Voice : unsigned char { Relay, Foundry, Outcasts };
struct Cue {
    unsigned char theme;
    Part part;
    Voice pilot, rival;
    float warningOffset = 0; // Seconds into the rise on entry, never a reason to restart it.
};

std::string trackPath(Cue cue);

// The game thread owns both streams. Only the outgoing and incoming cues
// overlap, regardless of the length of a fight or the number of factions.
class Player {
public:
    bool play(Cue cue, bool held, float volume);
    void update(float seconds, float volume);
    void stop();
    bool active() const { return current.stream.buffer != nullptr; }

private:
    Cue selected{255, Part::Clear, Voice::Relay, Voice::Relay};
    Music current{}, outgoing{};
    float fade = 1;
    bool paused = false;
};
}
