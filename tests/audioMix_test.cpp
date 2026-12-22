#include "audio.hpp"
#include "riftMusic.hpp"
#include <raylib.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <list>
#include <string>

// Run the real mixer controls against a silent 60 Hz device. Keep gains at
// the raylib boundary so this test doesn't depend on the score player's state.
float masterVolume = 1, musicVolume = 1, sfxVolume = 1;
bool audioMuted = false;
struct rAudioBuffer {
    std::string path;
    float gain = 1;
    bool playing = false;
    AudioCallback generate = nullptr;
};
static std::list<rAudioBuffer> buffers;
static AudioCallback output;
static float lastClick;
static int missingLookups;
static bool bossLooped, warningLooped;
static int warningSeeks, approachStarts;
static float warningPosition;

void InitAudioDevice() {}
bool IsAudioDeviceReady() { return true; }
void CloseAudioDevice() { assert(!output && buffers.empty()); }
void AttachAudioMixedProcessor(AudioCallback fn) { assert(!output); output = fn; }
void DetachAudioMixedProcessor(AudioCallback fn) { assert(output == fn); output = nullptr; }
float GetFrameTime() { return 1.f / 60; }
int GetRandomValue(int lo, int hi) { return (lo + hi) / 2; }
bool FileExists(const char* path) {
    if (std::string(path).find("relay-3.ogg") == std::string::npos) return true;
    ++missingLookups;
    return false;
}
void* MemAlloc(unsigned size) { return std::malloc(size); }
void UnloadWave(Wave wave) { std::free(wave.data); }

AudioStream LoadAudioStream(unsigned rate, unsigned bits, unsigned channels) {
    return {&buffers.emplace_back(), nullptr, rate, bits, channels};
}
bool IsAudioStreamValid(AudioStream s) { return s.buffer; }
void SetAudioStreamCallback(AudioStream s, AudioCallback fn) {
    assert(s.channels == 1 && s.sampleSize == 16);
    s.buffer->generate = fn;
}
void SetAudioStreamVolume(AudioStream s, float gain) { s.buffer->gain = gain; }
void PlayAudioStream(AudioStream s) { s.buffer->playing = true; }
void StopAudioStream(AudioStream s) { s.buffer->playing = false; }
void UnloadAudioStream(AudioStream s) {
    buffers.remove_if([&](auto& b) { return &b == s.buffer; });
}
Sound LoadSound(const char* path) {
    auto stream = LoadAudioStream(44100, 16, 2);
    stream.buffer->path = path;
    return {stream, 44100};
}
Sound LoadSoundFromWave(Wave) { return LoadSound("procedural"); }
bool IsSoundValid(Sound s) { return s.stream.buffer; }
void SetSoundVolume(Sound s, float gain) { SetAudioStreamVolume(s.stream, gain); }
void SetSoundPitch(Sound, float) {}
void PlaySound(Sound s) {
    PlayAudioStream(s.stream);
    if (s.stream.buffer->path.find("menu_navigate") != std::string::npos)
        lastClick = s.stream.buffer->gain;
}
bool IsSoundPlaying(Sound s) { return s.stream.buffer->playing; }
void StopSound(Sound s) { StopAudioStream(s.stream); }
void PauseSound(Sound s) { StopSound(s); }
void ResumeSound(Sound s) { PlaySound(s); }
void UnloadSound(Sound s) { UnloadAudioStream(s.stream); }

Music LoadMusicStream(const char* path) {
    auto stream = LoadAudioStream(44100, 16, 2);
    stream.buffer->path = path;
    return {stream, 44100 * 30, true, 0, stream.buffer};
}
bool IsMusicValid(Music m) { return m.ctxData; }
bool IsMusicStreamPlaying(Music m) { return m.stream.buffer->playing; }
float GetMusicTimePlayed(Music) { return 7.5f; }
float GetMusicTimeLength(Music) { return 30; }
void SetMusicVolume(Music m, float gain) { SetAudioStreamVolume(m.stream, gain); }
void SeekMusicStream(Music m, float seconds) {
    assert(!m.stream.buffer->playing);
    assert(m.stream.buffer->path.find("warning.ogg") != std::string::npos);
    ++warningSeeks;
    warningPosition = seconds;
}
void PlayMusicStream(Music m) {
    const auto& path = m.stream.buffer->path;
    if (path.find("relay-4.ogg") != std::string::npos) ++approachStarts;
    if (path.find("warning.ogg") != std::string::npos) warningLooped = m.looping;
    if (path.find("relay-vs-foundry.ogg") != std::string::npos) bossLooped = m.looping;
    PlayAudioStream(m.stream);
}
void StopMusicStream(Music m) { StopAudioStream(m.stream); }
void PauseMusicStream(Music m) { StopMusicStream(m); }
void ResumeMusicStream(Music m) { PlayMusicStream(m); }
void UpdateMusicStream(Music) {}
void UnloadMusicStream(Music m) { UnloadAudioStream(m.stream); }

#define expect(actual, wanted) assert(std::abs((actual) - (wanted)) < .0001f)
static float level(const char* path) {
    float sum = 0;
    for (auto& b : buffers)
        if (b.playing && b.path.find(path) != std::string::npos) sum += b.gain;
    return sum;
}
static void advanceMusic(int frames = 1, bool held = false, score::Part part = score::Part::Drift) {
    const score::Cue cue{0, part, score::Voice::Relay, score::Voice::Foundry};
    while (frames--) {
        UpdateAudio();
        PlayRiftMusic(cue, held);
    }
}

static void checkSustainedEffect(bool draft) {
    auto update = [draft] {
        UpdateAudio();
        UpdateLegendaryDraftAudio(draft);
        UpdateBoostAudio(!draft, !draft, false, .5f);
    };
    update();
    // Run both mono oscillators past their fades to identify the active one.
    const rAudioBuffer* active = nullptr;
    for (auto& b : buffers) {
        if (!b.playing || !b.generate) continue;
        short mono[2048]{};
        for (int i = 0; i < 8; ++i) b.generate(mono, 2048);
        if (std::any_of(mono, mono + 2048, [](short v) { return v != 0; })) {
            assert(!active);
            active = &b;
        }
    }
    assert(active && active->gain > 0);
    const float full = active->gain;
    masterVolume = .5f;
    sfxVolume = .4f;
    update();
    expect(active->gain, .2f * full);
    audioMuted = true;
    update();
    expect(active->gain, 0);
    audioMuted = false;
    masterVolume = sfxVolume = 1;
    update();
    expect(active->gain, full);
}

int main() {
    InitAudio();
    assert(output);
    float stereo[] = {.2f, -.4f, 1.4f, -.9f, -2.1f, .3f};
    output(stereo, 3);
    expect(stereo[0], .2f);
    expect(stereo[1], -.4f);
    for (float v : stereo) assert(std::abs(v) < 1.f);
    // The limiter must leave the stereo image intact even at high levels.
    assert(stereo[2] > 0 && stereo[4] < 0);
    expect(stereo[2] / 1.4f, stereo[3] / -.9f);
    expect(stereo[4] / -2.1f, stereo[5] / .3f);

    checkSustainedEffect(true);
    checkSustainedEffect(false);
    UpdateBoostAudio(false, false, false, 0);

    assert(GetBackgroundMusic().state==MusicPlayback::Stopped);
    PlayMusic(MusicId::MENU);
    UpdateAudio();
    const auto now=GetBackgroundMusic();
    assert(now.state==MusicPlayback::Playing && std::string(now.title)=="Main Menu");
    expect(now.progress(),.25f);
    musicVolume=0;
    assert(GetBackgroundMusic().state==MusicPlayback::Muted);
    musicVolume=1;
    const float menu = level("menu_music");
    PlaySfx(SfxId::MENU_NAVIGATE);
    const float tick = lastClick;
    assert(menu > 0 && tick > 0);
    // Options changes the setting and plays the tick before the next frame.
    sfxVolume = .3f;
    PlaySfx(SfxId::MENU_NAVIGATE);
    expect(lastClick, tick * .3f);
    UpdateAudio();
    expect(level("menu_music"), menu);
    sfxVolume = 1;
    advanceMusic(60);
    const float score = level("starfighter/");
    assert(score > 0);
    assert(GetBackgroundMusic().state==MusicPlayback::Stopped);
    expect(level("menu_music"), 0);
    // Change Master while both sides of a crossfade are on hold.
    advanceMusic(2, false, score::Part::Pulse);
    advanceMusic(1, true, score::Part::Pulse);
    expect(level("starfighter/"), 0);
    masterVolume = 0;
    advanceMusic(1, false, score::Part::Pulse);
    expect(level("starfighter/"), 0);
    expect(level("menu_navigate"), 0);
    masterVolume = 1;
    advanceMusic(30);
    expect(level("starfighter/"), score);
    masterVolume = .5f;
    advanceMusic();
    expect(level("starfighter/"), .5f * score);
    expect(level("menu_navigate"), .5f * tick);
    musicVolume = .4f;
    sfxVolume = .3f;
    masterVolume = .1f;
    advanceMusic();
    expect(GetEffectiveMusicVolume(), .04f);
    expect(GetEffectiveSfxVolume(), .03f);
    expect(level("starfighter/"), .04f * score);
    expect(level("menu_navigate"), .03f * tick);
    sfxVolume = 0;
    advanceMusic();
    expect(level("starfighter/"), .04f * score);
    expect(level("menu_navigate"), 0);

    masterVolume = musicVolume = sfxVolume = 1;
    PlayRadioVoice("assets/audio/radio/Pip-rift-open.wav");
    advanceMusic(15);
    const float voice = level("Pip-rift-open");
    assert(voice > 0);
    assert(level("starfighter/") > 0 && level("starfighter/") < score);
    assert(level("menu_navigate") > 0 && level("menu_navigate") < tick);
    musicVolume = 0;
    advanceMusic();
    expect(level("starfighter/"), 0);
    expect(level("Pip-rift-open"), voice);
    sfxVolume = .5f;
    advanceMusic();
    expect(level("Pip-rift-open"), .5f * voice);
    musicVolume = 1;
    sfxVolume = 1;
    audioMuted = true;
    advanceMusic();
    expect(GetEffectiveMusicVolume(), 0);
    expect(GetEffectiveSfxVolume(), 0);
    expect(level("starfighter/"), 0);
    expect(level("Pip-rift-open"), 0);
    expect(level("menu_navigate"), 0);
    StopRadioVoice();
    audioMuted = false;
    advanceMusic(30);
    expect(level("starfighter/"), score);
    PlayRadioVoice("assets/audio/radio/Mox-wing.wav", RadioMix::WingLeader);
    advanceMusic(15);
    expect(level("Mox-wing"), .65f);
    expect(level("starfighter/"), .34f * score);
    expect(level("menu_navigate"), .39f * tick);
    PauseRadioVoice(true);
    advanceMusic(30);
    expect(level("starfighter/"), score);
    sfxVolume = .5f;
    PauseRadioVoice(false);
    expect(level("Mox-wing"), .325f);
    sfxVolume = 1;
    PlayRadioVoice("assets/audio/radio/Pip-rift-open.wav");
    advanceMusic(15);
    expect(level("Pip-rift-open"), voice);
    expect(level("starfighter/"), .52f * score);
    expect(level("menu_navigate"), .60f * tick);
    StopRadioVoice();
    advanceMusic(30);
    PlaySfx(SfxId::CARD_DRAFT_OPEN);
    advanceMusic();
    assert(level("starfighter/") > 0 && level("starfighter/") < score);
    advanceMusic(60);
    expect(level("starfighter/"), score);

    // A missing patrol falls back once. The next wave restores the score.
    advanceMusic(120, false, score::Part::Chase);
    assert(missingLookups == 1 && level("game_music") > 0);
    expect(level("starfighter/"), 0);
    advanceMusic(30, false, score::Part::Approach);
    expect(level("game_music"), 0);
    expect(level("relay-4.ogg"), score);
    // Spend a minute choosing an upgrade halfway through the three-second
    // portal countdown. Only the game clock determines where the rise resumes.
    advanceMusic(90, false, score::Part::Warning);
    assert(!warningLooped);
    expect(level("warning.ogg"), score);
    assert(warningSeeks == 0);
    auto portal = [](bool drafting, float elapsed) {
        RiftEncounterStatus status{};
        status.bossIncoming = true;
        status.arrivalProgress = elapsed / 3.f;
        status.warningElapsed = elapsed;
        UpdateAudio();
        PlayRiftMusic(score::forWave(5, false, false, status, drafting,
                      ShipAllegiance::REBELLION, ShipAllegiance::EMPIRE), false);
        assert(level("starfighter/") > 0 && level("relay-vs-foundry.ogg") == 0);
    };
    PlaySfx(SfxId::LEGENDARY_DRAFT_OPEN);
    for (int i = 0; i < 3600; ++i) portal(true, 1.5f);
    assert(approachStarts == 2 && warningSeeks == 0);
    expect(level("relay-4.ogg"), score);
    expect(level("warning.ogg"), 0);
    for (int i = 0; i < 90; ++i) portal(false, 1.5f + i / 60.f);
    assert(warningSeeks == 1);
    expect(warningPosition, 1.5f);
    expect(level("warning.ogg"), score);
    advanceMusic(1, false, score::Part::Boss);
    assert(bossLooped && level("relay-vs-foundry.ogg") > .9f * score);
    advanceMusic(3600, false, score::Part::Boss);
    expect(level("warning.ogg"), 0);
    expect(level("relay-vs-foundry.ogg"), score);
    advanceMusic(30, false, score::Part::Clear);
    expect(level("clear.ogg"), score);

    PlayMusic(MusicId::GAME);
    UpdateAudio();
    assert(std::string(GetBackgroundMusic().title)=="In Flight");
    expect(level("starfighter/"), 0);
    const float game = level("game_music");
    assert(game > 0);
    musicVolume = .5f;
    UpdateAudio();
    expect(level("game_music"), game * .5f);
    PlayMusic(MusicId::MENU);
    expect(level("game_music"), 0);
    expect(level("menu_music"), .5f * menu);
    CloseAudio();
    assert(GetBackgroundMusic().state==MusicPlayback::Stopped);
    std::puts("Audio routing, live gain, boost, draft, radio ducking, mute and output peaks passed");
}
