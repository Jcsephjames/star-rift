#pragma once
#ifndef AUDIO_HPP
#define AUDIO_HPP
#include <algorithm>

namespace score { struct Cue; }

enum class SfxId {
    LASER_FIRE,
    ENEMY_LASER_FIRE,
    LASER_IMPACT,
    EXPLOSION_SMALL,
    EXPLOSION_LARGE,
    SHIP_EXPLOSION,
    PLAYER_HIT,
    HEALTH_PICKUP,
    SCRAP_PICKUP,
    WAVE_ANNOUNCE,
    CARD_DRAFT_OPEN,
    UPGRADE_SELECT,
    EMP_PULSE,
    GAME_OVER,
    MENU_NAVIGATE,
    MENU_CONFIRM,
    BOOST_STALL,
    BOSS_CHARGE,
    CARD_DRAFT_MOVE,
    LEGENDARY_DRAFT_OPEN,
    LEGENDARY_DRAFT_MOVE,
    ENEMY_BOMB_TICK,
    CARRIER_LAUNCH,
    COUNT
};

enum class MusicId {
    MENU,
    GAME,
    COUNT
};

inline constexpr const char* MusicTitle(MusicId id) {
    return id==MusicId::MENU ? "Main Menu" : id==MusicId::GAME ? "In Flight" : "";
}

// A view of the current transport. Copy the title if keeping it beyond this
// frame, as it can belong to a pilot's editable jukebox library.
struct MusicPlayback {
    enum State { Stopped, Playing, Paused, Muted };
    const char* title="";
    State state=Stopped;
    float elapsed=0, duration=0;

    float progress() const { return duration>0 ? std::clamp(elapsed/duration,0.f,1.f) : 0; }
    const char* heading() const {
        switch (state) {
            case Playing: return "NOW PLAYING";
            case Paused: return "PAUSED";
            case Muted: return "MUTED";
            default: return "MUSIC OFF";
        }
    }
};

MusicPlayback GetBackgroundMusic();
void InitAudio();
void CloseAudio();
void UpdateAudio();

void PlaySfx(SfxId id);
enum class RadioMix { Standard, WingLeader };
void PlayRadioVoice(const char* path, RadioMix mix = RadioMix::Standard);
void PauseRadioVoice(bool paused);
void StopRadioVoice();
void UpdateLegendaryDraftAudio(bool active);
void UpdateBoostAudio(bool inFlight, bool boosting, bool stalled, float reserve);
void PlayMusic(MusicId id);
void PlayRiftMusic(score::Cue cue, bool held);
void StopMusic();

float GetEffectiveSfxVolume();
float GetEffectiveMusicVolume();

#endif
